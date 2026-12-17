; tscm-ovl-mod.inc - module system overlay module.
; ===============================================================
; Gauche-style module surface for TSCM, with a discardable
; registry (the part neither Gauche nor R7RS offers):
;
;   (define-module name [(export sym ...)] body ...)
;   (use name ...)          import exports; load on demand
;   (discard-module 'name)  drop the module and its imports
;   (list-modules)          registered names, newest first
;
; A module environment is a sentinel-headed env list: the
; head cell holds (define-module . #f) and define inserts
; new bindings right after that cell (bind_global, patched
; in by tools/mktscm), so closures capturing the env see
; later sibling definitions, mutual recursion included.
; Lookup falls through the module env to genv, so primitive
; and global bindings stay visible inside a module, while
; module definitions never pollute genv.
;
; The registry (mod_reg, a core global in the GC
; conservative-scan block) is an alist
;   ((name . (exports . env)) ...)
; where exports is a symbol list, or #f for "all defined
; names".  discard-module splices the registry entry out
; and removes genv bindings whose value is still identical
; (eq?) to the exported value, so a name the user has
; redefined since the use survives.  Once nothing else
; references the module env it is ordinary garbage for
; (gc); interned symbols themselves are never reclaimed.
;
; (use name) with no registered module searches for
; NAME.SCM (the module name upper-cased; a "/" in the name
; stays a path separator) in the current directory, then
; in each LIBPATH entry, and evaluates the file in the
; global env.  The file text is rooted in mod_root while
; it runs, so a module file may itself (use ...) another
; not-yet-loaded module (unlike nested (load ...)).
;
; Handler state lives on the stack or in the mod_* core
; globals, never in this module's seat: the seat image is
; reloaded on every module switch, so seat BSS (mod_buf)
; only holds the candidate path being built right now.
; ===============================================================

; f_module: entry for the four special forms; (cur_op)
; says which.  Returns the form's value in hl (the
; resident f_modform trampoline jp's ev_ret).
f_module:
        ld      hl, (cur_op)
        ld      de, (sym_defmod)
        or      a
        sbc     hl, de
        jp      z, mod_define
        ld      hl, (cur_op)
        ld      de, (sym_use)
        or      a
        sbc     hl, de
        jp      z, mod_use
        ld      hl, (cur_op)
        ld      de, (sym_discard)
        or      a
        sbc     hl, de
        jp      z, mod_discard
        jp      mod_list

; mod_find: hl = name symbol -> hl = registry entry pair
; (name . module), or 0 when not registered.
mod_find:
        ld      (lk_sym), hl
        ld      hl, (mod_reg)
mf_l:
        ld      a, h
        or      l
        ret     z                       ; hl = 0
        push    hl                      ; cell
        call    car_hl                  ; entry
        push    hl                      ; entry
        call    car_hl                  ; entry name
        ld      de, (lk_sym)
        or      a
        sbc     hl, de
        jr      z, mf_hit
        pop     hl                      ; entry
        pop     hl                      ; cell
        call    cdr_hl
        jr      mf_l
mf_hit:
        pop     hl                      ; entry
        pop     de                      ; drop cell
        ret

; mod_unreg: hl = name -> hl = entry, spliced out of the
; registry, or 0 when not registered.
mod_unreg:
        ld      (lk_sym), hl
        ld      bc, 0                   ; prev cell
        ld      hl, (mod_reg)
mu_l:
        ld      a, h
        or      l
        ret     z                       ; hl = 0
        push    hl                      ; cell
        push    bc                      ; prev
        call    car_hl                  ; entry
        push    hl                      ; entry
        call    car_hl                  ; entry name
        ld      de, (lk_sym)
        or      a
        sbc     hl, de
        jr      z, mu_hit
        pop     hl                      ; entry
        pop     bc                      ; prev
        pop     hl                      ; cell
        ld      b, h
        ld      c, l                    ; prev = cell
        call    cdr_hl
        jr      mu_l
mu_hit:
        pop     hl                      ; entry
        pop     bc                      ; prev
        pop     de                      ; cell
        push    hl                      ; [entry]
        ex      de, hl
        call    cdr_hl                  ; next cell
        ld      a, b
        or      c
        jr      z, mu_head
        ld      d, h
        ld      e, l
        ld      h, b
        ld      l, c
        call    set_cdr_of              ; prev.cdr = next
        jr      mu_done
mu_head:
        ld      (mod_reg), hl
mu_done:
        pop     hl                      ; entry
        ret

; (define-module name [(export sym ...)] body ...)
; Registers the module before evaluating the body (so the
; body may (use ...) itself or a sibling defined earlier),
; evaluates the body in the module env, returns name.
; Redefinition replaces the registry entry; the old env
; survives only through closures that captured it, and
; bindings imported from it stay until discard/use again.
mod_define:
        ld      hl, (cur_expr)
        call    cadr_hl                 ; name
        call    need_sym
        ld      (mod_a), hl             ; name
        ld      hl, (cur_expr)
        call    cddr_hl                 ; body
        ld      (mod_b), hl
        ld      hl, 2                   ; exports = #f (all)
        ld      (mod_c), hl
        ld      hl, (mod_b)
        ld      a, h
        or      l
        jr      z, md_env
        call    car_hl                  ; first body form
        ld      (mod_d), hl
        call    val_type
        cp      3
        jr      nz, md_env              ; not a pair
        ld      hl, (mod_d)
        call    car_hl                  ; its operator
        push    hl
        ld      hl, md_export_s
        ld      de, 6
        call    intern                  ; 'export
        pop     de
        or      a
        sbc     hl, de
        jr      nz, md_env
        ld      hl, (mod_d)
        call    cdr_hl                  ; exported names
        ld      (mod_c), hl
        ld      hl, (mod_b)
        call    cdr_hl                  ; body without export
        ld      (mod_b), hl
md_env:
        ld      hl, (sym_defmod)
        ld      de, 2
        call    mk_cons                 ; sentinel pair
        ld      de, 0
        call    mk_cons                 ; env (sentinel cell)
        ld      (mod_d), hl             ; env
        ld      hl, (mod_c)
        ld      de, (mod_d)
        call    mk_cons                 ; module (exports . env)
        push    hl                      ; [module]
        ld      hl, (mod_a)
        call    mod_find
        ld      a, h
        or      l
        jr      z, md_reg_new
        pop     de                      ; module
        call    set_cdr_of              ; entry.cdr = module
        jr      md_body
md_reg_new:
        pop     de                      ; module
        ld      hl, (mod_a)
        call    mk_cons                 ; entry (name . module)
        ld      de, (mod_reg)
        call    mk_cons
        ld      (mod_reg), hl
md_body:
        ld      hl, (mod_a)
        push    hl                      ; [name] (mod_* are
        ld      hl, (mod_b)             ; clobbered by any
        ld      de, (mod_d)             ; nested module form)
        call    ev_seq
        pop     hl                      ; name
        ret
md_export_s:    db      "export"

; (use name ...): import each module's exports into the
; current context -- the enclosing module env when written
; directly in a define-module body, genv otherwise
; (bind_global decides from the target env's head pair).
; Returns #t.
mod_use:
        ld      hl, (cur_env)
        ld      (mod_d), hl             ; target env
        ld      hl, (cur_expr)
        call    cdr_hl                  ; names
        push    hl                      ; [names]
muu_l:
        pop     hl
        ld      a, h
        or      l
        jp      z, ret_true
        push    hl                      ; [names]
        call    car_hl
        call    need_sym
        call    mod_use_one
        pop     hl                      ; names
        call    cdr_hl
        push    hl
        jr      muu_l

; mod_use_one: hl = name.  Loads the module file first
; when the name is not registered yet.
mod_use_one:
        push    hl                      ; [name]
        call    mod_find
        ld      a, h
        or      l
        jr      nz, muo_import
        pop     hl                      ; name
        ld      (mod_c), hl
        push    hl                      ; [name]
        ld      hl, (mod_d)
        push    hl                      ; [name, target] (the
        ld      hl, (mod_c)             ; load may re-enter
        call    mod_load                ; the handler)
        pop     hl
        ld      (mod_d), hl             ; restore target
        pop     hl                      ; name
        push    hl                      ; [name]
        call    mod_find
        ld      a, h
        or      l
        jr      nz, muo_import
        pop     hl                      ; name
        ld      (lk_sym), hl
        jp      throw_unbound           ; file defined no
                                        ; such module
muo_import:
        ; hl = entry, [name]
        call    cdr_hl                  ; module
        ld      (mod_a), hl
        pop     hl                      ; drop name
        ld      hl, (mod_a)
        call    car_hl                  ; exports
        ld      (mod_b), hl
        ld      a, h
        or      a
        jr      nz, muo_list
        ld      a, l
        cp      2
        jr      z, muo_all              ; #f: export all
        ret                             ; () : export none
muo_list:
        ld      hl, (mod_b)
        ld      a, h
        or      l
        ret     z
        push    hl                      ; [exports]
        call    car_hl                  ; sym
        ld      (mod_c), hl
        ld      (lk_sym), hl
        ld      hl, (mod_a)
        call    cdr_hl                  ; env
        call    cdr_hl                  ; bindings
        ld      (lk_cur), hl
        call    lk_scan
        jr      z, muo_unb
        call    cdr_hl                  ; value
        ld      (bg_val), hl
        ld      hl, (mod_c)
        ld      de, (mod_d)             ; target env
        call    bind_global
        pop     hl                      ; exports
        call    cdr_hl
        ld      (mod_b), hl
        jr      muo_list
muo_unb:
        pop     hl
        ld      hl, (mod_c)
        ld      (lk_sym), hl
        jp      throw_unbound           ; exported but not
                                        ; defined
muo_all:
        ld      hl, (mod_a)
        call    cdr_hl                  ; env
        call    cdr_hl                  ; bindings
        ld      (mod_b), hl
mua_l:
        ld      hl, (mod_b)
        ld      a, h
        or      l
        ret     z
        push    hl                      ; [bindings]
        call    car_hl                  ; pair
        push    hl                      ; [bindings, pair]
        call    car_hl                  ; sym
        ld      (mod_c), hl
        pop     hl                      ; pair
        call    cdr_hl                  ; value
        ld      (bg_val), hl
        ld      hl, (mod_c)
        ld      de, (mod_d)
        call    bind_global
        pop     hl                      ; bindings
        call    cdr_hl
        ld      (mod_b), hl
        jr      mua_l

; mod_load: hl = name.  Find NAME.SCM in the current
; directory, then in each LIBPATH entry (';'-separated),
; and evaluate it in the global env.  No candidate file:
; E_TAPE.  The text string is rooted in mod_root and the
; reader state is saved, so module files may (use ...)
; further unloaded modules.
mod_load:
        ld      (mod_c), hl             ; name
        ; LIBPATH via the ENV service directly, not
        ; p_envget: env_fn copies the name into
        ; SCRBUF+128, which is where a running script's
        ; text lives.  a = 2 is env-get LIBPATH (the
        ; p_envget/env_fn convention); hl = value text.
        ld      a, 2
        call    svc_wrap
        db      05fh                    ; ENV
        jr      c, ml_nolib
        push    hl
        call    strlen                  ; de = length
        pop     hl
        call    make_string
        jr      ml_libok
ml_nolib:
        ld      hl, 2                   ; #f
ml_libok:
        ld      (mod_a), hl             ; LIBPATH value
        ld      hl, 0ffffh
        ld      (mod_b), hl             ; state: bare first
ml_l:
        call    ml_build                ; de = path length,
        jp      c, ml_notfound          ; carry: no more
        ; A path candidate (LIBPATH entry or a "/" in
        ; the module name) cannot go through the file
        ; primitives, which only see root names; resolve
        ; it through the FS2 path layer instead.
        push    de                      ; [length]
        ld      hl, mod_buf
        ld      b, e
ml_scan:
        ld      a, (hl)
        cp      '/'
        jr      z, ml_path
        cp      ':'
        jr      z, ml_path
        inc     hl
        djnz    ml_scan
        pop     de                      ; length
        ld      hl, mod_buf
        call    make_string             ; path string
        push    hl                      ; [path]
        ld      de, 0
        call    mk_cons                 ; args
        push    hl                      ; [path, args]
        call    p_fileexists
        call    truthy
        jp      z, ml_next
        pop     hl                      ; args
        pop     de                      ; drop path
        call    p_fileread              ; file text string
        jr      ml_run
ml_path:
        pop     bc                      ; length in c
        ld      hl, mod_buf
        ld      de, tokbuf              ; resident scratch:
        ld      b, 0                    ; the seat (mod_buf)
        ldir                            ; is reloaded by the
        xor     a                       ; fs2_resolve call
        ld      (de), a                 ; NUL-terminate
        ld      hl, tokbuf
        call    fs2_resolve             ; FS2_PATH + FIND
        jp      c, ml_l                 ; absent: next
        ld      a, (FSMPB + 1)
        and     2
        jp      nz, ml_l                ; a directory
        ld      hl, (FSMPB + 28)        ; size high half
        ld      a, h
        or      l
        jp      nz, ml_l                ; too big to load
        ld      hl, (FSMPB + 22)        ; start block
        ld      (tscm_fstart), hl
        ld      hl, (FSMPB + 26)        ; size
        ld      (tscm_filelen), hl
        ld      a, (FSMPB)              ; drive
        ld      (fs_drv), a
        ld      hl, tscm_loadbuf
        ld      (tscm_fdest), hl
        ld      hl, 512
        ld      (tscm_fcap), hl
        call    file_read_sectors
        jp      c, ml_l                 ; unreadable: next
        ld      hl, tscm_loadbuf
        ld      de, (tscm_filelen)
        call    make_string             ; file text string
ml_run:
        ; root the text, save reader + handler state
        ld      de, (mod_root)
        push    de
        ld      (mod_root), hl
        ld      hl, (rd_ptr)
        push    hl
        ld      hl, (rd_end)
        push    hl
        ld      hl, (mod_a)
        push    hl
        ld      hl, (mod_b)
        push    hl
        ld      hl, (mod_c)
        push    hl
        ld      hl, (mod_d)
        push    hl
        ld      hl, (mod_root)
        push    hl
        call    str_obj_len
        ex      de, hl                  ; de = length
        pop     hl
        call    str_obj_addr            ; hl = text ptr
        call    run_source
        pop     hl
        ld      (mod_d), hl
        pop     hl
        ld      (mod_c), hl
        pop     hl
        ld      (mod_b), hl
        pop     hl
        ld      (mod_a), hl
        pop     hl
        ld      (rd_end), hl
        pop     hl
        ld      (rd_ptr), hl
        pop     hl
        ld      (mod_root), hl
        ret
ml_next:
        pop     hl                      ; args
        pop     hl                      ; path
        jp      ml_l
ml_notfound:
        jp      throw_tape

; ml_build: build the next candidate path into mod_buf.
; (mod_c) = name symbol, (mod_a) = LIBPATH string or #f,
; (mod_b) = 0ffffh for the bare name first, then the byte
; offset of the next LIBPATH entry.  Returns de = length,
; or carry set when candidates are exhausted.
ml_build:
        ld      hl, (mod_b)
        ld      a, h
        and     l
        inc     a
        jr      nz, mlb_lib             ; not 0ffffh
        ld      hl, 0
        ld      (mod_b), hl
        ld      de, mod_buf              ; dest
        jr      mlb_name
mlb_lib:
        ld      hl, (mod_a)
        ld      a, h
        or      a
        jr      nz, mlb_have
        ld      a, l
        cp      2
        jp      z, mlb_none             ; LIBPATH is #f
mlb_have:
        push    hl
        call    str_obj_len             ; hl = LIBPATH len
        ld      de, (mod_b)
        or      a
        sbc     hl, de
        pop     hl
        jp      c, mlb_none
        jp      z, mlb_none             ; offset at end
        call    str_obj_addr            ; hl = LIBPATH bytes
        ld      de, (mod_b)
        add     hl, de                  ; entry start
        ; copy the entry (up to ';' or end) to mod_buf,
        ; advancing mod_b past it; empty entries retry
        ld      de, mod_buf
        ld      bc, (mod_b)             ; running offset
mlb_cp:
        ld      a, (hl)
        or      a
        jr      z, mlb_eol
        cp      ';'
        jr      z, mlb_sep
        ld      (de), a
        inc     hl
        inc     de
        inc     bc
        jr      mlb_cp
mlb_sep:
        inc     bc                      ; skip ';'
mlb_eol:
        ld      (mod_b), bc
        ld      hl, mod_buf
        or      a
        sbc     hl, de                  ; hl = -entry length
        ld      a, h
        or      l
        jp      z, ml_build             ; empty entry: next
        ; append '/' unless the entry already ends with it
        dec     de
        ld      a, (de)
        inc     de
        cp      '/'
        jr      z, mlb_name
        ld      a, '/'
        ld      (de), a
        inc     de
mlb_name:
        ; append the upper-cased module name + ".SCM";
        ; de = dest cursor.  Overlong paths fail as
        ; not-found rather than truncating silently.
        push    de
        ld      hl, (mod_c)
        call    str_obj_len
        ld      b, l
        ld      a, h
        or      a
        jp      nz, mlb_toolong
        ld      hl, (mod_c)
        call    str_obj_addr            ; hl = name bytes
        pop     de
mlb_nc:
        ld      a, b
        or      a
        jr      z, mlb_ext
        ld      a, (hl)
        cp      'a'
        jr      c, mlb_put
        cp      'z' + 1
        jr      nc, mlb_put
        sub     'a' - 'A'
mlb_put:
        ld      (de), a
        inc     hl
        inc     de
        dec     b
        jr      mlb_nc
mlb_ext:
        ld      hl, mlb_ext_s
        ld      b, 4
mlb_ec:
        ld      a, (hl)
        ld      (de), a
        inc     hl
        inc     de
        dec     b
        jr      nz, mlb_ec
        ex      de, hl                  ; hl = end
        ld      de, mod_buf
        or      a
        sbc     hl, de                  ; hl = length
        ld      de, 96
        or      a
        sbc     hl, de
        jp      nc, mlb_none            ; path too long
        add     hl, de
        ex      de, hl                  ; de = length
        or      a                       ; carry clear
        ret
mlb_toolong:
        pop     de
mlb_none:
        scf
        ret
mlb_ext_s:      db      ".SCM"
mod_buf:        ds      96

; (discard-module 'name): remove the module from the
; registry and splice out genv bindings that still hold
; the exported value (a user redefinition survives).
; Imports into another module's env are not chased.
; Returns #t when a module was discarded, #f otherwise.
; The env then lives only through surviving references
; (imported closures capture it); (gc) reclaims it once
; unreachable.  Symbols stay interned.
mod_discard:
        ld      hl, (cur_expr)
        call    cadr_hl
        ld      de, (cur_env)
        call    eval                    ; the name value
        call    need_sym
        call    mod_unreg
        ld      a, h
        or      l
        jp      z, ret_false
        call    cdr_hl                  ; module
        ld      (mod_a), hl
        call    car_hl                  ; exports
        ld      (mod_b), hl
        ld      a, h
        or      a
        jr      nz, mdis_list
        ld      a, l
        cp      2
        jr      z, mdis_all
        jp      ret_true                ; exported nothing
mdis_list:
        ld      hl, (mod_b)
        ld      a, h
        or      l
        jp      z, ret_true
        push    hl                      ; [exports]
        call    car_hl                  ; sym
        ld      (mod_c), hl
        ld      (lk_sym), hl
        ld      hl, (mod_a)
        call    cdr_hl
        call    cdr_hl                  ; bindings
        ld      (lk_cur), hl
        call    lk_scan
        jr      z, mdis_skip            ; never defined
        call    cdr_hl                  ; exported value
        ld      (bg_val), hl
        call    mdis_clean
mdis_skip:
        pop     hl                      ; exports
        call    cdr_hl
        ld      (mod_b), hl
        jr      mdis_list
mdis_all:
        ld      hl, (mod_a)
        call    cdr_hl
        call    cdr_hl                  ; bindings
        ld      (mod_b), hl
mda_l:
        ld      hl, (mod_b)
        ld      a, h
        or      l
        jp      z, ret_true
        push    hl                      ; [bindings]
        call    car_hl                  ; pair
        push    hl                      ; [bindings, pair]
        call    car_hl                  ; sym
        ld      (mod_c), hl
        pop     hl                      ; pair
        call    cdr_hl                  ; value
        ld      (bg_val), hl
        call    mdis_clean
        pop     hl                      ; bindings
        call    cdr_hl
        ld      (mod_b), hl
        jr      mda_l

; mdis_clean: splice the genv cell binding (mod_c) to
; (bg_val) out of genv, when present with that value.
mdis_clean:
        ld      bc, 0                   ; prev cell
        ld      hl, (genv)
mdc_l:
        ld      a, h
        or      l
        ret     z
        push    hl                      ; cell
        push    bc                      ; prev
        call    car_hl                  ; pair
        push    hl                      ; pair
        call    car_hl                  ; key
        ld      de, (mod_c)
        or      a
        sbc     hl, de
        jr      nz, mdc_next
        pop     hl                      ; pair
        push    hl
        call    cdr_hl                  ; bound value
        ld      de, (bg_val)
        or      a
        sbc     hl, de
        jr      nz, mdc_next
        pop     hl                      ; pair
        pop     bc                      ; prev
        pop     de                      ; cell
        push    de
        ex      de, hl
        call    cdr_hl                  ; next cell
        pop     de                      ; cell (dropped)
        ld      a, b
        or      c
        jr      z, mdc_head
        ld      d, h
        ld      e, l
        ld      h, b
        ld      l, c
        jp      set_cdr_of              ; prev.cdr = next
mdc_head:
        ld      (genv), hl
        ret
mdc_next:
        pop     hl                      ; pair
        pop     bc                      ; prev
        pop     hl                      ; cell
        ld      b, h
        ld      c, l                    ; prev = cell
        call    cdr_hl
        jr      mdc_l

; (list-modules): registered names, newest first.
mod_list:
        ld      hl, (cur_expr)
        call    cdr_hl
        ld      a, h
        or      l
        jp      nz, throw_arity
        ld      hl, (mod_reg)
        ld      (mod_a), hl             ; cursor
        ld      hl, 0
        ld      (mod_b), hl             ; result
mll_l:
        ld      hl, (mod_a)
        ld      a, h
        or      l
        jr      z, mll_done
        call    car_hl                  ; entry
        call    car_hl                  ; name
        ld      de, (mod_b)
        call    mk_cons
        ld      (mod_b), hl
        ld      hl, (mod_a)
        call    cdr_hl
        ld      (mod_a), hl
        jr      mll_l
mll_done:
        ld      hl, (mod_b)
        ret

; Evicted cold primitives (random/date/call/time),
; extracted from src/tscore.inc by tools/mktscm.
        include "tscm-mod-evicted.inc"
