; err_land: core error landing pad (SP already reset to
; save_sp by err_throw).  Report and continue: in script
; mode the run ends; in the REPL the loop continues.
err_land:
        call    ovl_ref_dec     ; never returns via ovl_post
        xor     a
        ld      (ovl_cur), a
        ld      a, (sched_active)
        or      a
        jr      z, err_land_msg
        ld      a, (err_code)
        cp      E_BLOCK
        jp      z, sched_loop
        cp      E_YIELD
        jp      z, sched_loop
        xor     a
        ld      (sched_active), a
err_land_msg:
        ; guard (roadmap 88): an active (guard thunk)
        ; catches the error and returns #f; (last-error)
        ; holds the code.  Depth is a small stack so
        ; nested guards (sh inside sh) work.
        ld      a, (guard_depth)
        or      a
        jr      z, err_land_report
        dec     a
        ld      (guard_depth), a
        add     a, a
        ld      e, a
        ld      d, 0
        ld      hl, guard_stack
        add     hl, de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ex      de, hl
        ld      sp, hl
        jp      ret_false
err_land_report:
        ld      hl, tscm_msg_err
        call    con_puts
        ld      a, (err_code)
        add     a, '0'
        cp      '9' + 1
        jr      c, el_dig
        add     a, 'A' - '9' - 1
el_dig:
        call    con_putc
        ; ERR 1 (unbound): name the symbol when lk_sym
        ; still points at a live symbol object, so a
        ; version-skewed script/primitive pair (the
        ; 2026-12-17 FILER device report) is diagnosable
        ; from the screen alone.
        ld      a, (err_code)
        cp      E_UNBOUND
        jr      nz, el_done
        ld      hl, (lk_sym)
        ld      a, h
        or      l
        jr      z, el_done
        dec     hl
        dec     hl
        ld      a, (hl)         ; type byte at base
        cp      T_SYM
        jr      nz, el_done
        ld      a, ' '
        call    con_putc
        ld      hl, (lk_sym)
        call    str_obj_len     ; hl = length
        ld      b, l
        ld      hl, (lk_sym)
        call    str_obj_addr    ; hl = bytes
el_name:
        ld      a, b
        or      a
        jr      z, el_done
        ld      a, (hl)
        call    con_putc        ; preserves bc/de/hl
        inc     hl
        dec     b
        jr      el_name
el_done:
        call    con_crlf
        ld      a, (tscm_script_mode)
        or      a
        jp      nz, tscm_exit
        jp      tscm_repl_l

