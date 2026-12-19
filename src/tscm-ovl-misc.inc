; tscm-ovl-misc.inc - misc primitives module.
; ===============================================================
; misc primitives
; ===============================================================
; (arena-info) -> (cons-used cons-cap atom-used atom-cap
;                  str-used str-cap) as fixnums (capped)
p_arenainfo:
        ld      a, h
        or      l
        jp      nz, throw_arity
        ld      hl, 0
        ld      (ai_list), hl
        ld      hl, STR_END - STR_BASE
        call    ai_push
        ld      hl, (str_ptr)
        ld      de, STR_BASE
        or      a
        sbc     hl, de
        call    ai_push
        ld      hl, ATOM_CAP
        call    ai_push
        ld      hl, (atom_ptr)
        ld      de, ATOM_BASE
        or      a
        sbc     hl, de
        srl     h
        rr      l
        srl     h
        rr      l
        srl     h
        rr      l
        call    ai_push
        ld      hl, CONS_CAP
        call    ai_push
        ld      hl, (cons_ptr)
        ld      de, CONS_BASE
        or      a
        sbc     hl, de
        srl     h
        rr      l
        srl     h
        rr      l
        call    ai_push
        ld      hl, (ai_list)
        ret
ai_push:
        call    fix_from_int
        ld      de, (ai_list)
        call    mk_cons
        ld      (ai_list), hl
        ret

; (command-line) -> list of argument strings
p_cmdline:
        ld      a, h
        or      l
        jp      nz, throw_arity
        call    C_ARGADR
        ld      a, (hl)
        ld      (ai_count), a
        ld      hl, 0
        ld      (ai_list), hl
pcl_l:
        ld      a, (ai_count)
        or      a
        jp      z, pcl_done
        dec     a
        ld      (ai_count), a
        call    C_ARGADR
        inc     hl
        ld      a, (ai_count)
        add     a, a
        ld      e, a
        ld      d, 0
        add     hl, de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ex      de, hl                   ; hl = argv text
        push    hl
        call    strlen
        pop     hl
        call    make_string
        ld      de, (ai_list)
        call    mk_cons
        ld      (ai_list), hl
        jp      pcl_l
pcl_done:
        ld      hl, (ai_list)
        ret

; (exit) / (exit n): return to the shell, writing the
; exit code (default 0) to the ARGBUF+63 cell (spec 1.6).
p_exit:
        ld      a, h
        or      l
        jr      z, p_exit_go
        call    pa_arg1
        call    need_fix
        push    hl
        call    pa_end
        pop     hl
        ld      a, l
        push    af
        call    C_ARGADR
        ld      de, 63
        add     hl, de
        pop     af
        ld      (hl), a
p_exit_go:
        jp      tscm_exit


; (sh-split s code): split string s on byte code,
; dropping empty fields, -> list of strings (88).
; (sh-join xs): join list of strings with spaces.
; (sh-find s code): index of byte code in s or #f.
; System helpers for SHBODY.SCM: doing these in Scheme
; cost more cons/atom arena than the shell could spare.
p_shsplit:
        call    pa_arg1
        call    need_str
        ld      (op_a), hl
        ld      hl, (pa_rest)
        call    pa_arg1
        call    need_fix
        ld      a, l
        ld      (sh_code), a
        call    pa_end
        ld      hl, (op_a)
        call    str_obj_addr
        ld      (sh_src), hl
        ld      hl, (op_a)
        call    str_obj_len
        ld      (sh_len), hl
        ld      hl, 0
        ld      (sh_acc), hl
        ld      (sh_i), hl
        ld      (sh_start), hl
psh_loop:
        ld      hl, (sh_i)
        ld      de, (sh_len)
        or      a
        sbc     hl, de
        jr      z, psh_field
        jr      nc, psh_done
        ld      hl, (sh_src)
        ld      de, (sh_i)
        add     hl, de
        ld      a, (hl)
        ld      hl, sh_code
        cp      (hl)
        jr      nz, psh_next
psh_field:
        ld      hl, (sh_i)
        ld      de, (sh_start)
        or      a
        sbc     hl, de
        ld      a, h
        or      l
        jr      z, psh_adv
        ld      (sh_toklen), hl
        ld      hl, (sh_src)
        ld      de, (sh_start)
        add     hl, de
        ld      de, (sh_toklen)
        ld      bc, (sh_acc)
        push    bc
        call    make_string
        pop     de
        call    mk_cons
        ld      (sh_acc), hl
psh_adv:
        ld      hl, (sh_i)
        inc     hl
        ld      (sh_start), hl
psh_next:
        ld      hl, (sh_i)
        inc     hl
        ld      (sh_i), hl
        ld      de, (sh_len)
        or      a
        sbc     hl, de
        jr      c, psh_loop
        jr      z, psh_loop
psh_done:
        ld      hl, (sh_acc)
        jp      rev_list
p_shjoin:
        call    pa_arg1
        ld      (op_a), hl
        call    pa_end
        ld      hl, 0
        ld      (sh_total), hl
        ld      (sh_count), hl
        ld      hl, (op_a)
psj_1:
        ld      a, h
        or      l
        jr      z, psj_alloc
        push    hl
        call    car_hl
        call    need_str
        call    str_obj_len
        ld      de, (sh_total)
        add     hl, de
        ld      (sh_total), hl
        ld      hl, (sh_count)
        inc     hl
        ld      (sh_count), hl
        pop     hl
        call    cdr_hl
        jr      psj_1
psj_alloc:
        ld      hl, (sh_count)
        ld      a, h
        or      l
        jr      z, psj_empty
        dec     hl
        ld      de, (sh_total)
        add     hl, de
        ld      (sh_total), hl
        ex      de, hl
        call    str_alloc
        ld      (sh_dst), hl
        ld      (sh_out), hl
        ld      hl, 0
        ld      (sh_count), hl
psj_2:
        ld      hl, (op_a)
        ld      a, h
        or      l
        jr      z, psj_done
        ld      a, (sh_count)
        or      a
        jr      z, psj_nospace
        ld      hl, (sh_out)
        ld      (hl), 32
        inc     hl
        ld      (sh_out), hl
psj_nospace:
        ld      hl, 1
        ld      (sh_count), hl
        ld      hl, (op_a)
        push    hl
        call    car_hl
        ld      (op_b), hl
        call    str_obj_addr
        ex      de, hl
        ld      hl, (op_b)
        call    str_obj_len
        ld      b, h
        ld      c, l
        ld      hl, (sh_out)
        ld      a, b
        or      c
        jr      z, psj_2n
        ex      de, hl
        ldir
        ld      (sh_out), de
psj_2n:
        pop     hl
        call    cdr_hl
        ld      (op_a), hl
        jr      psj_2
psj_done:
        ld      hl, (sh_dst)
        ld      de, (sh_total)
        jp      obj_string
psj_empty:
        ld      hl, sh_code
        ld      de, 0
        jp      make_string
p_shfind:
        call    pa_arg1
        call    need_str
        ld      (op_a), hl
        ld      hl, (pa_rest)
        call    pa_arg1
        call    need_fix
        ld      a, l
        ld      (sh_code), a
        call    pa_end
        ld      hl, (op_a)
        call    str_obj_addr
        ld      (sh_src), hl
        ld      hl, (op_a)
        call    str_obj_len
        ld      (sh_len), hl
        ld      hl, 0
        ld      (sh_i), hl
psf_loop:
        ld      hl, (sh_i)
        ld      de, (sh_len)
        or      a
        sbc     hl, de
        jp      nc, ret_false
        ld      hl, (sh_src)
        ld      de, (sh_i)
        add     hl, de
        ld      a, (hl)
        ld      hl, sh_code
        cp      (hl)
        jr      z, psf_found
        ld      hl, (sh_i)
        inc     hl
        ld      (sh_i), hl
        jr      psf_loop
psf_found:
        ld      hl, (sh_i)
        jp      fix_from_int

; (exit-code): the ARGBUF+63 cell as a number.
p_exitcode:
        ld      a, h
        or      l
        jp      nz, throw_arity
        call    C_ARGADR
        ld      de, 63
        add     hl, de
        ld      l, (hl)
        ld      h, 0
        jp      fix_from_int

; (guard thunk): call thunk; on error return #f instead
; of landing in err_land.  (last-error) reads the code.
p_guard:
        call    pa_arg1
        ld      (guard_fn), hl
        call    pa_end
        ld      a, (guard_depth)
        cp      4
        jp      nc, throw_arity
        add     a, a
        ld      e, a
        ld      d, 0
        ld      hl, guard_stack
        add     hl, de
        ex      de, hl
        ld      (guard_tmp), sp
        ld      hl, (guard_tmp)
        ex      de, hl
        ld      (hl), e
        inc     hl
        ld      (hl), d
        ld      a, (guard_depth)
        inc     a
        ld      (guard_depth), a
        ld      hl, (guard_fn)
        ld      de, 0
        call    apply_proc
        push    hl
        ld      a, (guard_depth)
        dec     a
        ld      (guard_depth), a
        pop     hl
        ret

; (last-error): last error code (0 = none recorded).
p_lasterror:
        ld      a, h
        or      l
        jp      nz, throw_arity
        ld      a, (err_code)
        ld      l, a
        ld      h, 0
        jp      fix_from_int



; ===============================================================
; .SHBODY snapshot cache (TSCMSH startup speedup).
;
; Evaluating .SHBODY (about 9 KB of defines) dominates
; TSCMSH startup (measured about 3,261 of 4,715 frames,
; 2026-12-17).  The evaluated arena image is cached in
; the EMM pool named extent TSHSNAP (visible in the Z
; listing; free it with `z f TSHSNAP` to invalidate by
; hand) and restored on later starts.  No disk file is
; added, so disk capacities are untouched; without EMM
; or the pool the behaviour is exactly the old source
; evaluation (shrink form).
;
; Image format v1 (extent payload, 5 pages):
;   +0    header sector (256 B, layout below)
;   +256  arena image CONS_BASE..STR_END (18,208 B:
;         cons + GC maps + atom + string, one span;
;         pointers are absolute and the arena bases are
;         fixed in the image, so a raw copy is the
;         evaluated state)
; Header (256 B, arena image at +256): +0 "TSHS",
;   +4 version (1), +5 reserved, +6 .SHBODY hash (djb,
;   16-bit; the hash covers the body size),
;   +8 globals block cons_ptr..sym_listmod (44 B: bump
;   pointers, symtab, genv, special-form symbols),
;   +52 gc block gc_on..str_free (12 B incl. the free
;   lists; the gc transient cells inside are restored
;   as saved and overwritten by the next GC).
;   +64..255 undefined in version 1.
; Validation is magic + version + body hash.  SNAP_VER
; must be bumped when the arena base/layout or the
; primitive table order changes.  A stale or foreign extent is
; ignored on probe and overwritten on save; an extent
; smaller than 80 blocks (user-created TSHSNAP) disables
; the cache until freed.
;
; Order: probe (mode 0) runs after .SHBODY is found,
; before evaluation.  On a hit the image is restored,
; av0 is refreshed from (command-line), and (sm) is
; entered -- AUTO.SCM / AUTO.SH / argument script order
; inside (sm) is therefore identical to the source
; path.  On a miss *s* is defined, the source is
; evaluated as before, and the save hook (mode 1) caches
; the image at the point where definitions are done and
; (sm) has not run, then enters (sm).  Session state is
; never saved.  Plain TSCM AUTO.SCM is not cached (the
; body is a user file with different order semantics).
SNAP_VER        equ     1
SNAP_PAGES      equ     5
SNAP_BLOCKS     equ     80
SNAP_ARENA_LEN  equ     STR_END - CONS_BASE

snap_main:
        ld      a, (snap_mode)
        or      a
        jp      nz, snap_save
        ld      a, 1
        ld      (tscm_script_mode), a
        call    snap_hash_body
        jr      c, snap_miss
        call    snap_ensure
        jr      c, snap_miss            ; no pool / too small
        jr      z, snap_miss            ; newly allocated
        xor     a
        call    snap_hdr_xfer
        call    snap_validate
        jr      nz, snap_miss
        xor     a
        call    snap_arena_xfer
        ld      hl, tscm_loadbuf + 8
        ld      de, cons_ptr
        ld      bc, 44
        ldir
        ld      hl, tscm_loadbuf + 52
        ld      de, gc_on
        ld      bc, 12
        ldir
        ld      hl, snap_hit_src
        ld      de, snap_hit_len
        call    run_source
        or      a                       ; hit: carry clear
        ret
snap_miss:
        ld      hl, snap_mode
        inc     (hl)                    ; save hook next
        ld      hl, snap_def_src
        ld      de, snap_def_len
        call    run_source
        scf
        ret
snap_save:
        call    snap_ensure
        jp      c, snap_enter           ; no extent: shrink
        ld      hl, snap_hdr_tmpl
        ld      de, tscm_loadbuf
        ld      bc, 8
        ldir
        ld      hl, (snap_hash)
        ld      (tscm_loadbuf + 6), hl
        ld      hl, cons_ptr
        ld      de, tscm_loadbuf + 8
        ld      bc, 44
        ldir
        ld      hl, gc_on
        ld      de, tscm_loadbuf + 52
        ld      bc, 12
        ldir
        ld      a, 1
        call    snap_hdr_xfer
        ld      a, 1
        call    snap_arena_xfer
snap_enter:
        ld      hl, snap_sm_src
        ld      de, snap_sm_len
        jp      run_source

; snap_validate: header in tscm_loadbuf -> z = valid.
; Magic + version (5 bytes against the template), body
; hash, arena base.  Bump SNAP_VER when the arena
; layout or primitive table changes in a way the base
; check cannot see.
snap_validate:
        ld      hl, tscm_loadbuf
        ld      de, snap_hdr_tmpl
        ld      b, 6
snap_v_magic:
        ld      a, (de)
        cp      (hl)
        ret     nz
        inc     hl
        inc     de
        djnz    snap_v_magic            ; hl = +6 hash
        ld      de, (snap_hash)
        ; fall through
snap_cmp:
        ld      a, (hl)
        cp      e
        ret     nz
        inc     hl
        ld      a, (hl)
        cp      d
        inc     hl
        ret

; snap_hdr_xfer / snap_arena_xfer: a = 0 read / 1
; write the header block / the arena image against the
; snapshot extent (cfio_base switched and restored).
snap_hdr_xfer:
        ld      hl, tscm_loadbuf
        ld      de, 0
        ld      bc, 256
        jr      snap_xfer
snap_arena_xfer:
        ld      hl, CONS_BASE
        ld      de, 256
        ld      bc, SNAP_ARENA_LEN
snap_xfer:
        push    af
        push    hl
        push    de
        push    bc
        ld      hl, cfio_base
        ld      de, snap_svbase
        ld      bc, 3
        ldir
        ld      hl, snap_base
        ld      de, cfio_base
        ld      bc, 3
        ldir
        pop     bc
        pop     de
        pop     hl
        pop     af
        or      a
        call    z, emm_read
        call    nz, emm_write
        ld      hl, snap_svbase
        ld      de, cfio_base
        ld      bc, 3
        ldir
        ret

; snap_hash_body: djb hash of the .SHBODY file bytes
; (exec_start record, exec_size bytes, fs_drv) into
; snap_hash.  Carry = read failure.
snap_hash_body:
        ld      de, 5381
        ld      hl, exec_start
        ld      de, snap_rec
        ld      bc, 4
        ldir                            ; rec, rem
snap_hb_l:
        ld      hl, (snap_rem)
        ld      a, h
        or      l
        jr      z, snap_hb_done
        push    de                      ; hash
        push    hl                      ; rem
        ld      de, (snap_rec)
        ld      hl, tscm_loadbuf
        ld      a, (fs_drv)
        or      a
        jr      nz, snap_hb_rd
        call    C_DREAD
        jr      snap_hb_chk
snap_hb_rd:
        call    C_RREAD
snap_hb_chk:
        pop     hl                      ; rem
        pop     de                      ; hash
        ret     c
        push    de
        ld      a, h
        or      a
        jr      nz, snap_hb_full
        ld      b, l
        xor     a
        ld      (snap_rem), a
        jr      snap_hb_bytes
snap_hb_full:
        dec     h                       ; rem -= 256
        ld      (snap_rem), hl
        ld      b, 0                     ; 256 bytes
snap_hb_bytes:
        ld      hl, tscm_loadbuf
        pop     de                      ; hash
snap_hb_b:
        push    bc
        ld      a, (hl)
        inc     hl
        push    hl
        ex      de, hl                  ; hl = hash
        ld      d, h
        ld      e, l
        add     hl, hl
        add     hl, hl
        add     hl, hl
        add     hl, hl
        add     hl, hl                  ; hash * 32
        add     hl, de                  ; hash * 33
        ld      e, a
        ld      d, 0
        add     hl, de
        ex      de, hl                  ; de = new hash
        pop     hl
        pop     bc
        djnz    snap_hb_b
        ld      hl, (snap_rec)
        inc     hl
        ld      (snap_rec), hl
        jr      snap_hb_l
snap_hb_done:
        ld      (snap_hash), de
        ret                     ; carry clear from or l

; snap_ensure: NMADR ENSURE (spec 2.8, kind 1 = EMM
; pool name ledger) for TSHSNAP, 80 blocks.  Carry =
; no service / no pool / existing extent too small
; (error 11, cache disabled until freed).  A = 0 newly
; allocated / 1 already existed; snap_base set.
snap_ensure:
        ld      a, 16
        ld      (snap_base), a
        ld      hl, snap_name
        ld      de, SNAP_BLOCKS
        ld      a, 1                    ; kind 1
        call    snap_nm_ensure
        ret     c
        ld      b, 4
snap_mb_l:
        add     hl, hl
        djnz    snap_mb_l               ; hl = head << 4
        ld      (snap_base + 1), hl
        or      a
        ret

; snap_nm_ensure: the ENSURE entry of the NMADR
; service (IOCS 35), the nmlib.inc pattern.
snap_nm_ensure:
        push    hl
        push    de
        push    af
        call    0e469h                  ; C_NMADR, IOCS 35
        jr      c, snap_nm_absent
        ld      de, 4                   ; entry 1 (ENSURE)
        add     hl, de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ex      de, hl
        pop     af
        pop     de
        ex      (sp), hl
        ret
snap_nm_absent:
        pop     af
        pop     de
        pop     hl
        scf
        ret

snap_name:      db      "TSHSNAP   "
snap_hdr_tmpl:  db      "TSHS", SNAP_VER, 0
                dw      0
snap_def_src:   db      "(define *s* #t)"
snap_def_len    equ     $ - snap_def_src
snap_hit_src:   db      "(guard (lambda () (set! av0 (command-line))))"
snap_sm_src:    db      "(if (guard (lambda () sm)) (sm))"
snap_sm_len     equ     $ - snap_sm_src
snap_hit_len    equ     $ - snap_hit_src
; Work cells past the module image (seat RAM, every
; cell is set before use within the call).
snap_rec        equ     $
snap_rem        equ     $ + 2
snap_base       equ     $ + 4
snap_svbase     equ     $ + 7
