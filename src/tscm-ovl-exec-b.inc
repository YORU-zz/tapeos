; extracted overlay section (segment-backed, seat 0xefa0)
; io_seek: hl = position, de = io area low offset
; (0x3000 feed / 0x5000 capture; the areas sit at
; extent +0x13000 / +0x15000).  Positions the EMM
; byte stream; bc = 0x0D03 on return.
io_seek:
        add     hl, de
        ld      de, (exec_base)
        add     hl, de
        ld      a, (exec_base + 2)
        adc     a, 1
        ld      bc, 00d00h
        out     (c), l
        inc     c
        out     (c), h
        inc     c
        out     (c), a
        inc     c
        ret

; io_xfer: move (io_sec) sectors between the disk
; (records from (io_rec) on drive (io_argn)) and the
; extent io area at low offset (io_off).  io_dir 0 =
; disk -> EMM, 1 = EMM -> disk.  Carry = IO failure.
io_xfer:
        ld      a, (io_sec)
        or      a
        ret     z
        dec     a
        ld      (io_sec), a
        ld      a, (io_dir)
        or      a
        jr      nz, iox_out
        ld      de, (io_rec)
        ld      hl, tscm_loadbuf
        ld      a, (io_argn)
        or      a
        jr      nz, iox_rr
        call    C_DREAD
        jr      iox_chk
iox_rr:
        call    C_RREAD
iox_chk:
        ret     c
        ld      hl, 0
        ld      de, (io_off)
        call    io_seek
        ld      hl, tscm_loadbuf
        ld      de, 256
iox_wl:
        ld      a, (hl)
        out     (c), a
        inc     hl
        dec     de
        ld      a, d
        or      e
        jr      nz, iox_wl
        jr      iox_next
iox_out:
        ld      hl, 0
        ld      de, (io_off)
        call    io_seek
        ld      hl, tscm_loadbuf
        ld      de, 256
iox_rl:
        in      a, (c)
        ld      (hl), a
        inc     hl
        dec     de
        ld      a, d
        or      e
        jr      nz, iox_rl
        ld      de, (io_rec)
        ld      hl, tscm_loadbuf
        ld      a, (io_argn)
        or      a
        jr      nz, iox_rw
        call    C_DWRITE
        jr      iox_wchk
iox_rw:
        call    C_RWRITE
iox_wchk:
        ret     c
iox_next:
        ld      hl, (io_rec)
        inc     hl
        ld      (io_rec), hl
        ld      hl, (io_off)
        ld      de, 256
        add     hl, de
        ld      (io_off), hl
        jp      io_xfer

; io_stage_file: hl = name value, de = io area low
; offset.  Stage the native file into the extent io
; area; hl = size on return.  Carry = missing, over
; the 8KB cap, or IO failure.
io_stage_file:
        ld      (io_off), de
        call    file_find               ; hl = entry
        ret     c
        ld      de, 10
        add     hl, de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      (io_rec), de
        inc     hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      (sh_acc), de            ; size
        ld      a, d
        cp      020h
        jr      c, ios_ok
        jr      nz, ios_big
        ld      a, e
        or      a
        jr      z, ios_ok
ios_big:
        scf
        ret
ios_ok:
        ld      hl, (sh_acc)
        ld      de, 255
        add     hl, de
        ld      a, h
        ld      (io_sec), a
        xor     a
        ld      (io_dir), a
        ld      a, (fs_drv)
        ld      (io_argn), a
        call    io_xfer
        ret     c
        ld      hl, (sh_acc)
        or      a
        ret

; io_plant: copy the handler template to its seat,
; fill its state, patch the KEYIN / CONOUT entries.
io_plant:
        ld      hl, ioh_start
        ld      de, IOSEAT
        ld      bc, ioh_end - ioh_start
        ldir
        ld      a, (io_flags)
        ld      (IOSEAT + ioh_flags - ioh_start), a
        xor     a
        ld      (IOSEAT + ioh_ovf - ioh_start), a
        ld      hl, (io_outlen)
        ld      (IOSEAT + ioh_outlen - ioh_start), hl
        ld      hl, (io_inlen)
        ld      (IOSEAT + ioh_inlen - ioh_start), hl
        ld      hl, 0
        ld      (IOSEAT + ioh_inpos - ioh_start), hl
        ld      hl, (exec_base)
        ld      (IOSEAT + ioh_base - ioh_start), hl
        ld      a, (exec_base + 2)
        ld      (IOSEAT + ioh_base + 2 - ioh_start), a
        ld      hl, (C_CONOUT + 1)
        ld      (io_orig_co), hl
        ld      (IOSEAT + ioh_orig_co + 1 - ioh_start), hl
        ld      hl, (C_KEYIN + 1)
        ld      (io_orig_ki), hl
        ld      (IOSEAT + ioh_orig_ki + 1 - ioh_start), hl
        ld      hl, (C_GETLIN + 1)
        ld      (io_orig_gl), hl
        ld      (IOSEAT + ioh_orig_gl + 1 - ioh_start), hl
        ld      hl, IOSEAT
        ld      (C_CONOUT + 1), hl
        ld      hl, IOSEAT + ioh_keyin - ioh_start
        ld      (C_KEYIN + 1), hl
        ld      hl, IOSEAT + ioh_getlin - ioh_start
        ld      (C_GETLIN + 1), hl
        ret

; io_write_outfile: write the capture area back to
; the outfile through FS_ALLOC / FS_COMMIT (the
; stream writer's pair, no-reuse).  Failure sets
; io_status = 2; the reservation is always committed
; (length 0 on a sector failure) so nothing leaks.
io_write_outfile:
        ld      hl, (io_out_val)
        call    name_from_string
        jr      c, iow_fail
        ld      hl, NAMEBUF
        ld      de, K_NAMEBUF
        ld      bc, 10
        ldir
        ld      a, (io_drv)
        ld      (CUR_DRV), a
        ld      hl, (io_outlen)
        ld      de, 255
        add     hl, de
        ld      a, h
        or      a
        jr      nz, iow_sec
        inc     a
iow_sec:
        ld      (io_sec), a
        ld      l, a
        ld      h, 0
        ld      (K_FW_SEC), hl
        ld      hl, 0
        ld      (K_FW_LOAD), hl
        ld      a, 1                    ; no-reuse
        call    svc_wrap
        db      051h                    ; FS_ALLOC
        jr      c, iow_fail
        ld      (io_rec), hl            ; start record
        ld      a, d
        or      a
        jr      nz, iow_xfer            ; reserved >= 256
        ld      a, (io_sec)
        cp      e
        jr      c, iow_xfer
        jr      z, iow_xfer
        jr      iow_commit0             ; short reserve
iow_xfer:
        ld      hl, 05000h
        ld      (io_off), hl
        ld      a, 1
        ld      (io_dir), a
        ld      a, (io_drv)
        ld      (io_argn), a
        call    io_xfer
        jr      c, iow_commit0
        ld      hl, (io_outlen)
        ld      (K_FW_LEN), hl
        jr      iow_commit
iow_commit0:
        ld      hl, 0
        ld      (K_FW_LEN), hl
        ld      a, 2
        ld      (io_status), a
iow_commit:
        ld      hl, 0
        ld      (K_FW_LOAD), hl
        call    svc_wrap
        db      052h                    ; FS_COMMIT
        ret     nc
iow_fail:
        ld      a, 2
        ld      (io_status), a
        ret



fs2_resolve:
        ld      (exec_argsrc), hl
        ld      hl, FSMPB
        ld      de, FSMPB + 1
        ld      bc, 63
        ld      (hl), 0
        ldir
        ld      a, (CUR_DRV)
        ld      (FSMPB), a
        ld      b, a
        ld      hl, (exec_argsrc)
        inc     hl                      ; check "D0:" tail
        ld      a, (hl)
        call    f2r_up
        cp      'D'
        jr      nz, f2r_cwd
        inc     hl
        ld      a, (hl)
        cp      '0'
        jr      nz, f2r_cwd
        inc     hl
        ld      a, (hl)
        cp      ':'
        jr      nz, f2r_cwd
        ld      hl, (exec_argsrc)       ; first letter decides
        ld      a, (hl)
        call    f2r_up
        cp      'F'
        jr      z, f2r_fd
        cp      'R'
        jr      nz, f2r_cwd
        ld      b, 1
        ld      a, 1
        ld      (FSMPB), a
        jr      f2r_cwd
f2r_fd:
        ld      b, 0
        xor     a
        ld      (FSMPB), a
f2r_cwd:
        ld      a, 4
        call    svc_wrap
        db      05fh                    ; ENV get cwd cell
        jr      c, f2r_ptr
        ld      de, FSMPB + 18
        ld      bc, 4
        ldir
f2r_ptr:
        ld      hl, (exec_argsrc)
        ld      (FSMPB + 36), hl        ; PB_PTR
        call    svc_wrap
        db      059h                    ; FS2_PATH
        ret     c
        call    svc_wrap
        db      053h                    ; FS2_FIND
        ret
f2r_up:
        cp      'a'
        ret     c
        cp      'z' + 1
        ret     nc
        sub     32
        ret

; (env-get "PATH"|"LIBPATH") -> string or #f
; (spec 3.7.4 system environment).
p_envget:
        call    pa_arg1
        ld      (op_a), hl
        call    pa_end
        ld      hl, (op_a)
        call    env_fn                  ; a = get fn / carry
        jp      c, ret_false
        call    svc_wrap
        db      05fh                    ; ENV
        jp      c, ret_false
        push    hl
        call    strlen                  ; de = length
        pop     hl
        jp      make_string
; (env-set "PATH"|"LIBPATH" "value") -> #t / #f
p_envset:
        call    pa_arg1
        ld      (op_a), hl
        ld      hl, (pa_rest)
        call    pa_arg1
        ld      (op_b), hl
        call    pa_end
        ld      hl, (op_a)
        call    env_fn
        jp      c, ret_false
        inc     a                       ; set function
        ld      (exec_code), a
        ld      hl, (op_b)
        ld      de, SCRBUF
        ld      a, (exec_code)  ; PATH cap 79 / LIBPATH
        cp      1               ; cap 47 (ENV v4, 3.7.4):
        ld      b, 79           ; over-cap is #f, not a
        jr      z, p_envset_cp  ; silent truncation
        ld      b, 47
p_envset_cp:
        call    need_str
        call    str_copy
        jp      c, ret_false
        ld      a, (exec_code)
        ld      hl, SCRBUF
        call    svc_wrap
        db      05fh                    ; ENV set
        jp      c, ret_false
        jp      ret_true
env_fn:
        ld      de, SCRBUF + 128
        ld      b, 8
        call    str_copy
        jr      c, env_fn_no
        ld      a, (SCRBUF + 128)
        cp      'P'
        jr      z, env_fn_path
        cp      'L'
        jr      nz, env_fn_no
        ld      a, (SCRBUF + 128 + 7)
        or      a
        jr      nz, env_fn_no
        ld      a, 2
        or      a
        ret
env_fn_path:
        ld      a, (SCRBUF + 128 + 4)
        or      a
        jr      nz, env_fn_no
        xor     a
        ret
env_fn_no:
        scf
        ret
copy63:                                 ; hl STR, de dest
        call    need_str
        ld      b, 63
        jp      str_copy
; (chdir "PATH") -> #t / #f: set the named drive's
; cwd (spec 3.7.4).  "" / "/" = current drive root.
p_chdir:
        call    pa_arg1
        ld      (op_a), hl
        call    pa_end
        ld      hl, (op_a)
        ld      de, SCRBUF
        call    copy63
        jp      c, ret_false
        ld      a, (SCRBUF)
        or      a
        jr      nz, pcd_go
        ld      hl, 0002fh
        ld      (SCRBUF), hl
pcd_go:
        ld      hl, SCRBUF
        call    fs2_resolve
        jp      c, ret_false
        ld      a, (FSMPB + 1)
        and     2
        jp      z, ret_false            ; not a directory
        ld      a, (FSMPB + 2)
        cp      '.'
        jr      nz, pcd_start
        ld      a, (FSMPB + 3)
        cp      ' '
        jr      nz, pcd_start
        ld      hl, FSMPB + 18          ; "." = parent head
        jr      pcd_set
pcd_start:
        ld      hl, FSMPB + 22
pcd_set:
        ld      de, exec_start          ; reuse as blk cell
        ld      bc, 4
        ldir
        ld      a, (FSMPB)
        ld      b, a
        ld      hl, exec_start
        ld      a, 5
        call    svc_wrap
        db      05fh                    ; ENV set cwd
        jp      c, ret_false
        ld      a, (FSMPB)              ; cd also selects
        ld      (CUR_DRV), a            ; the drive
        jp      ret_true

; str_copy: hl = STR value, de = dst, b = max chars.
; NUL-terminates.  Carry set = too long.
str_copy:
        ld      (exec_argsrc), hl
        push    de
        push    bc
        call    str_obj_len
        pop     bc
        ld      a, h
        or      a
        jr      nz, strc_bad
        ld      a, l
        cp      b
        jr      z, strc_ok
        jr      nc, strc_bad
strc_ok:
        ld      b, l
        ld      hl, (exec_argsrc)
        push    bc
        call    str_obj_addr
        pop     bc
        pop     de
        ld      a, b
        or      a
        jr      z, strc_term
strc_l:
        ld      a, (hl)
        ld      (de), a
        inc     hl
        inc     de
        djnz    strc_l
strc_term:
        xor     a
        ld      (de), a
        ret
strc_bad:
        pop     de
        scf
        ret

; exec_argbuf: build ARGBUF from exec_args (space-split,
; max 8 tokens) and clear the exit-code cell.
exec_argbuf:
        call    C_ARGADR
        ld      (exec_argp), hl
        ld      b, 64
        xor     a
eab_clear:
        ld      (hl), a
        inc     hl
        djnz    eab_clear
        ld      hl, (exec_argp)
        ld      de, 17
        add     hl, de
        ld      (exec_argdst), hl
        ld      hl, exec_args
        ld      (exec_argsrc), hl
        xor     a
        ld      (exec_argc), a
eab_tok:
        ld      hl, (exec_argsrc)
eab_skip:
        ld      a, (hl)
        cp      ' '
        jr      nz, eab_chk
        inc     hl
        jr      eab_skip
eab_chk:
        or      a
        jr      z, eab_done
        ld      a, (exec_argc)
        cp      8
        jr      nc, eab_done
        ld      (exec_argsrc), hl
        ; argv[argc] = dst
        ld      hl, (exec_argp)
        inc     hl
        ld      a, (exec_argc)
        add     a, a
        ld      e, a
        ld      d, 0
        add     hl, de
        ld      de, (exec_argdst)
        ld      (hl), e
        inc     hl
        ld      (hl), d
        ld      a, (exec_argc)
        inc     a
        ld      (exec_argc), a
        ld      hl, (exec_argsrc)
        ld      de, (exec_argdst)
eab_cp:
        ld      a, (hl)
        or      a
        jr      z, eab_tend
        cp      ' '
        jr      z, eab_tend
        ld      (de), a
        inc     hl
        inc     de
        jr      eab_cp
eab_tend:
        xor     a
        ld      (de), a
        inc     de
        ld      (exec_argdst), de
        ld      (exec_argsrc), hl
        jr      eab_tok
eab_done:
        ld      hl, (exec_argp)
        ld      a, (exec_argc)
        ld      (hl), a
        ret


; (string->symbol "name")
p_str2sym:
        call    pa_arg1
        push    hl
        call    pa_end
        pop     hl
        call    need_str
        push    hl
        call    str_obj_addr
        ld      (nfs_addr), hl
        pop     hl
        call    str_obj_len
        ex      de, hl
        ld      hl, (nfs_addr)
        jp      intern


; plant_tramp: copy the trampoline template to
; TRAMP while this module is in the seat (the stub
; return restores the caller's module, so the copy
; cannot happen in resident code afterwards).
plant_tramp:
        ld      hl, tramp_start
        ld      de, TRAMP
        ld      bc, tramp_data_end - tramp_start
        ldir
        ret

; trampoline: copied to TRAMP (0xE640) before launch.
; All internal references are TRAMP-relative; data at
; fixed offsets TD_*.  The layout straddles the child
; evidence block at 0xE680 (STATUS, written by CAT and
; friends on exit): launch/seek/copy sit below it and
; the restore path above it, so a child writing its
; signature cannot corrupt the return path.
tramp_start:
        ld      sp, (TRAMP + TD_HOSTSP)
        ld      de, 0a000h
        call    TRAMP + (tramp_seek - tramp_start)
        ld      hl, (TRAMP + TD_LOAD)
        ld      de, (TRAMP + TD_PSIZE)
        call    TRAMP + (tramp_copy - tramp_start)
        ld      hl, TRAMP + (tramp_restore - tramp_start)
        push    hl
        ld      hl, (TRAMP + TD_LOAD)
        jp      (hl)
tramp_seek:
        ld      hl, (TRAMP + TD_BASE)
        add     hl, de
        ld      a, (TRAMP + TD_BASE2)
        adc     a, 0
        ld      bc, 00d00h
        out     (c), l
        inc     c
        out     (c), h
        inc     c
        out     (c), a
        inc     c
        ret
tramp_copy:
        in      a, (c)
        ld      (hl), a
        inc     hl
        dec     de
        ld      a, d
        or      e
        jr      nz, tramp_copy
        ret
        ds      4
        ds      13                      ; 0xE680 STATUS gap
tramp_restore:
        ld      hl, (IOSEAT + ioh_outlen - ioh_start)
        ld      (TRAMP + TD_OUTLEN), hl
        ld      a, (IOSEAT + ioh_ovf - ioh_start)
        ld      (TRAMP + TD_OVF), a
        ld      sp, (TRAMP + TD_HOSTSP)
        ld      de, 0
        call    TRAMP + (tramp_seek - tramp_start)
        ld      hl, 04000h
        ld      de, 0a000h
        ; the copy loop is inline, not a call: the
        ; snapshot span ends at 0xDFFF, so the copy
        ; overwrites the host stack slots just below
        ; STACKTOP -- a return address pushed there
        ; (the old call tramp_copy) is replaced by
        ; snapshot bytes and the RET lands in the
        ; shell front instead of back here.  That was
        ; the external-command return bug: every child
        ; exit fell through to TMSH.
tramp_rcopy:
        in      a, (c)
        ld      (hl), a
        inc     hl
        dec     de
        ld      a, d
        or      e
        jr      nz, tramp_rcopy         ; relative: copy-safe
        ld      sp, (TRAMP + TD_SAVEDSP)
        ld      hl, (TRAMP + TD_CONT)
        jp      (hl)
        ds      17                      ; TD_* data area
tramp_data_end:
; The redirect handler template, copied to IOSEAT
; before launch.  All state references are IOSEAT-
; relative; internal calls are absolute to the seat.
; CONOUT preserves every register; KEYIN returns the
; fed code in A preserving BC/DE/HL.  Capture and
; feed go through the EMM byte-stream ports, so the
; data survives the snapshot restore.
ioh_start:
        push    af
        ld      a, (IOSEAT + ioh_flags - ioh_start)
        and     1
        jr      nz, ioh_cap
        pop     af
        jp      IOSEAT + ioh_orig_co - ioh_start
ioh_cap:
        push    bc
        push    de
        push    hl
        ld      hl, 7
        add     hl, sp
        ld      a, (hl)                 ; saved char
        ld      (IOSEAT + ioh_char - ioh_start), a
        ld      hl, (IOSEAT + ioh_outlen - ioh_start)
        ld      a, h
        cp      020h
        jr      nc, ioh_ovfset
        ld      de, 05000h
        call    IOSEAT + ioh_seek - ioh_start
        ld      a, (IOSEAT + ioh_char - ioh_start)
        out     (c), a
        ld      hl, (IOSEAT + ioh_outlen - ioh_start)
        inc     hl
        ld      (IOSEAT + ioh_outlen - ioh_start), hl
        jr      ioh_codone
ioh_ovfset:
        ld      a, 1
        ld      (IOSEAT + ioh_ovf - ioh_start), a
ioh_codone:
        pop     hl
        pop     de
        pop     bc
        pop     af
        ret
ioh_keyin:
        push    af
        ld      a, (IOSEAT + ioh_flags - ioh_start)
        and     2
        jr      nz, ioh_feed
        pop     af
        jp      IOSEAT + ioh_orig_ki - ioh_start
ioh_feed:
        push    bc
        push    de
        push    hl
        ld      hl, (IOSEAT + ioh_inpos - ioh_start)
        ld      de, (IOSEAT + ioh_inlen - ioh_start)
        or      a
        sbc     hl, de
        jr      nc, ioh_eof
        ld      hl, (IOSEAT + ioh_inpos - ioh_start)
        ld      de, 03000h
        call    IOSEAT + ioh_seek - ioh_start
        in      a, (c)
        ld      (IOSEAT + ioh_char - ioh_start), a
        ld      hl, (IOSEAT + ioh_inpos - ioh_start)
        inc     hl
        ld      (IOSEAT + ioh_inpos - ioh_start), hl
        pop     hl
        pop     de
        pop     bc
        inc     sp
        inc     sp                      ; drop saved AF
        ld      a, (IOSEAT + ioh_char - ioh_start)
        ret
ioh_eof:
        pop     hl
        pop     de
        pop     bc
        pop     af
        jp      IOSEAT + ioh_orig_ki - ioh_start
ioh_getlin:                     ; B17: GETLIN supply
        push    af
        ld      a, (IOSEAT + ioh_flags - ioh_start)
        and     2
        jr      nz, ioh_glfeed
        pop     af
        jp      IOSEAT + ioh_orig_gl - ioh_start
ioh_glfeed:
        pop     af
        push    bc
        push    de
        ld      (IOSEAT + ioh_glbuf - ioh_start), hl
        ld      a, b
        ld      (IOSEAT + ioh_glmax - ioh_start), a
        xor     a
        ld      (IOSEAT + ioh_gllen - ioh_start), a
ioh_gllp:
        ld      hl, (IOSEAT + ioh_inpos - ioh_start)
        ld      de, (IOSEAT + ioh_inlen - ioh_start)
        or      a
        sbc     hl, de
        jr      nc, ioh_gldone  ; EOF: empty/short line
        ld      hl, (IOSEAT + ioh_inpos - ioh_start)
        ld      de, 03000h
        call    IOSEAT + ioh_seek - ioh_start
        in      a, (c)
        ld      (IOSEAT + ioh_char - ioh_start), a
        ld      hl, (IOSEAT + ioh_inpos - ioh_start)
        inc     hl
        ld      (IOSEAT + ioh_inpos - ioh_start), hl
        ld      a, (IOSEAT + ioh_char - ioh_start)
        cp      10
        jr      z, ioh_gldone
        cp      13
        jr      z, ioh_glcr
        ld      b, a
        ld      a, (IOSEAT + ioh_gllen - ioh_start)
        ld      hl, IOSEAT + ioh_glmax - ioh_start
        cp      (hl)
        jr      nc, ioh_gllp    ; over max: discard
        ld      hl, (IOSEAT + ioh_glbuf - ioh_start)
        ld      e, a
        ld      d, 0
        add     hl, de
        ld      (hl), b
        inc     a
        ld      (IOSEAT + ioh_gllen - ioh_start), a
        jr      ioh_gllp
ioh_glcr:                       ; swallow following LF
        ld      hl, (IOSEAT + ioh_inpos - ioh_start)
        ld      de, (IOSEAT + ioh_inlen - ioh_start)
        or      a
        sbc     hl, de
        jr      nc, ioh_gldone
        ld      hl, (IOSEAT + ioh_inpos - ioh_start)
        ld      de, 03000h
        call    IOSEAT + ioh_seek - ioh_start
        in      a, (c)
        cp      10
        jr      nz, ioh_gldone
        ld      hl, (IOSEAT + ioh_inpos - ioh_start)
        inc     hl
        ld      (IOSEAT + ioh_inpos - ioh_start), hl
ioh_gldone:
        ld      a, (IOSEAT + ioh_gllen - ioh_start)
        ld      hl, (IOSEAT + ioh_glbuf - ioh_start)
        ld      e, a
        ld      d, 0
        push    hl
        add     hl, de
        ld      (hl), 0
        pop     hl
        pop     de
        pop     bc
        ret
ioh_seek:
        add     hl, de
        ld      de, (IOSEAT + ioh_base - ioh_start)
        add     hl, de
        ld      a, (IOSEAT + ioh_base + 2 - ioh_start)
        adc     a, 1
        ld      bc, 00d00h
        out     (c), l
        inc     c
        out     (c), h
        inc     c
        out     (c), a
        inc     c
        ret
ioh_flags:      db      0
ioh_ovf:        db      0
ioh_char:       db      0
ioh_outlen:     dw      0
ioh_inlen:      dw      0
ioh_inpos:      dw      0
ioh_base:       ds      3
ioh_orig_co:    jp      0
ioh_orig_ki:    jp      0
ioh_orig_gl:    jp      0
ioh_glbuf:      dw      0
ioh_glmax:      db      0
ioh_gllen:      db      0
ioh_end:
