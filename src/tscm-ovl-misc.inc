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


