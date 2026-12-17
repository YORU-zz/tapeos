; extracted overlay section (segment-backed, seat 0xefa0)
; ===============================================================
; (exec-program "NAME" ["ARGS" [INFILE OUTFILE APPEND]])
; -> exit code, (code . status) when OUTFILE is given,
; or #f (roadmap 88; INFILE/OUTFILE/APPEND are the
; TSCMSH stdio wiring, 2026-12-16).  Run a TOSD program
; from the current drive and return to Scheme
; afterwards.  The program loads over this image (both
; live at 0x4000), so the whole 0x4000-0xCFFF span
; (image + arenas + script buffer) is swapped out to an
; EMM pool extent and restored by a trampoline in the
; work page (0xE640, the free gap before KFSIG).
; Without EMM / the pool driver / a loadable file it
; returns #f -- the shrink behaviour, never a
; half-launch.  ARGBUF is built from ARGS (82
; convention) and the exit-code cell cleared before
; launch, read after return.
;
; Redirection (the receiving end is the stdio idea of
; roadmap 103 / spec 2.12, file-direct form): INFILE
; (#f or a native name on the current drive) is staged
; into the exec extent (8KB cap) and fed through the
; KEYIN entry; OUTFILE captures CONOUT into the extent
; (8KB cap, APPEND pre-stages the old content) and is
; written back through FS_ALLOC/FS_COMMIT after the
; child returns.  Status is 0, 1 = capture overflowed
; (file holds the first 8KB), 2 = outfile write failed.
; The handler is planted at 0xCE00 (script-buffer tail,
; inside the snapshot, restored with it) and the two
; IOCS entries are patched for the child only, so the
; IME/JCON local stages are bypassed exactly like the
; stdio priority-200 stage; the entries are restored
; in exec_back before anything prints.  A child whose
; image would reach 0xCE00 is refused (#f) when
; redirection is requested, and a child that itself
; overwrites 0xCE00-0xCFFF breaks its own redirection
; (the TSHELL-seat class of limitation).  KEYIN feed
; exhaustion falls back to the keyboard (KEYIN has no
; EOF code, as in stdiolib).  Foreign-format media are
; refused for OUTFILE, as with the stream writer.
; ===============================================================
; exec_base_calc: hl = extent head -> exec_base
; (head*4096 + 16, 24-bit), as in cfio_init.
exec_base_calc:
        ld      a, h
        add     a, a
        add     a, a
        add     a, a
        add     a, a
        ld      b, a
        ld      a, l
        rrca
        rrca
        rrca
        rrca
        and     00fh
        or      b
        ld      (exec_base + 2), a
        ld      a, l
        add     a, a
        add     a, a
        add     a, a
        add     a, a
        ld      h, a
        ld      l, 16
        ld      (exec_base), hl
        ret

p_execprogram:
        push    hl                      ; args list
        ld      hl, 2                   ; #f
        ld      (io_in_val), hl
        ld      (io_out_val), hl
        xor     a
        ld      (io_app), a
        ld      (io_flags), a
        ld      (io_status), a
        ld      a, (CUR_DRV)
        ld      (io_drv), a
        pop     hl
        call    pa_arg1
        ld      (op_a), hl
        ld      hl, (pa_rest)
        ld      a, h
        or      l
        jr      z, pep_noargs
        ld      hl, (pa_rest)
        call    pa_arg1
        ld      (op_b), hl
        xor     a
        ld      (io_argn), a
pep_ioloop:
        ld      hl, (pa_rest)
        ld      a, h
        or      l
        jr      z, pep_have
        ld      a, (io_argn)
        cp      3
        jp      nc, throw_arity
        ld      hl, (pa_rest)
        call    pa_arg1                 ; hl = value
        ld      a, (io_argn)
        or      a
        jr      nz, pep_io1
        ld      (io_in_val), hl
        jr      pep_ionext
pep_io1:
        dec     a
        jr      nz, pep_io2
        ld      (io_out_val), hl
        jr      pep_ionext
pep_io2:
        ld      a, h
        or      a
        jr      nz, pep_app
        ld      a, l
        cp      2                       ; #f?
        jr      z, pep_ionext
pep_app:
        ld      a, 1
        ld      (io_app), a
pep_ionext:
        ld      a, (io_argn)
        inc     a
        ld      (io_argn), a
        jr      pep_ioloop
pep_noargs:
        ld      hl, 0
        ld      (op_b), hl
pep_have:
        ; io flags from the infile/outfile values
        ld      hl, (io_in_val)
        ld      a, h
        or      a
        jr      nz, pep_iof_in
        ld      a, l
        cp      2
        jr      z, pep_iof1
pep_iof_in:
        ld      a, (io_flags)
        or      2
        ld      (io_flags), a
pep_iof1:
        ld      hl, (io_out_val)
        ld      a, h
        or      a
        jr      nz, pep_iof_out
        ld      a, l
        cp      2
        jr      z, pep_iof2
pep_iof_out:
        ld      a, (io_flags)
        or      1
        ld      (io_flags), a
pep_iof2:
        ; copy name / args text out of the arenas; the
        ; name may be a ver.1 path (spec 3.7.4), staged
        ; in SCRBUF (dead during exec)
        ld      hl, (op_a)
        ld      de, SCRBUF
        call    copy63
        jp      c, ret_false
        xor     a
        ld      (exec_args), a
        ld      hl, (op_b)
        ld      a, h
        or      l
        jr      z, pep_ioval
        ld      hl, (op_b)
        ld      de, exec_args
        call    copy63
        jp      c, ret_false
pep_ioval:
        ; validate redirect names before anything runs;
        ; outfile on a foreign medium is refused, as
        ; with the stream writer.  foreign_kind swaps
        ; the arenas, so it runs before the extent is
        ; allocated and cfio_base is switched.
        ld      a, (io_flags)
        and     2
        jr      z, pep_ioval2
        ld      hl, (io_in_val)
        call    name_from_string
        jp      c, ret_false
pep_ioval2:
        ld      a, (io_flags)
        and     1
        jr      z, pep_find
        ld      hl, (io_out_val)
        call    name_from_string
        jp      c, ret_false
        call    foreign_kind
        cp      3
        jp      z, ret_false
        cp      5
        jp      z, ret_false
        cp      6
        jp      z, ret_false
pep_find:
        ; path form (contains / \ or :) resolves through
        ; FS2_PATH; a bare name on a ver.1 volume is
        ; cwd-relative the same way; a bare name on a
        ; legacy volume keeps the embedded layer.
        ld      hl, SCRBUF
pep_scan:
        ld      a, (hl)
        or      a
        jr      z, pep_bare
        cp      '/'
        jp      z, pep_path
        cp      05ch
        jp      z, pep_path
        cp      ':'
        jp      z, pep_path
        inc     hl
        jr      pep_scan
pep_bare:
        xor     a
        ld      (exec_argc), a          ; root fallback stage
        ld      hl, (op_a)
        call    name_from_string
        jp      c, ret_false
        call    file_begin
        jp      c, pep_root             ; unreadable: try roots
        ld      a, (fs_mode)
        cp      3
        jp      nc, pep_path            ; ver.1: cwd-relative
        call    find_entry
        jp      c, pep_root
        jp      pep_entry
pep_root:                               ; bare name: FD root,
        ld      a, (exec_argc)          ; then RD root (system
        inc     a                       ; commands live there
        ld      (exec_argc), a          ; when cwd is elsewhere)
        cp      3
        jp      nc, ret_false
        dec     a                       ; stage 1 = drive 0
        ld      (fs_drv), a
        ld      hl, (op_a)
        call    name_from_string
        jp      c, ret_false
        call    fs_begin                ; fs_drv = stage drive
        jp      c, pep_root
        ld      a, (fs_mode)
        cp      3
        jr      c, pep_root_find
        ; ver.1 root: "FD0:/NAME" / "RD0:/NAME"
        ld      hl, SCRBUF + 32
        ld      a, (fs_drv)
        or      a
        ld      a, 'F'
        jr      z, pep_root_pfx
        ld      a, 'R'
pep_root_pfx:
        ld      (hl), a
        inc     hl
        ld      (hl), 'D'
        inc     hl
        ld      (hl), '0'
        inc     hl
        ld      (hl), ':'
        inc     hl
        ld      (hl), '/'
        inc     hl
        ex      de, hl
        ld      hl, SCRBUF
        ld      bc, 32
        ldir
        ld      hl, SCRBUF + 32
        call    fs2_resolve
        jp      c, pep_root
        jp      pep_path_have
pep_root_find:
        call    find_entry
        jp      c, pep_root
        jp      pep_entry
pep_path:
        ld      hl, SCRBUF
        call    fs2_resolve             ; PB filled, FIND done
        jp      c, pep_root
pep_path_have:
        ld      a, (FSMPB + 1)          ; PB_FLAG
        and     1
        jp      z, ret_false
        ld      a, (FSMPB + 1)
        and     2
        jp      nz, ret_false           ; directory: no exec
        ld      a, (FSMPB)              ; resolved drive
        ld      (fs_drv), a
        ld      hl, (FSMPB + 22)        ; start (low 16)
        ld      (exec_start), hl
        ld      hl, (FSMPB + 24)
        ld      a, h
        or      l
        jp      nz, ret_false           ; start beyond 64K blk
        ld      hl, (FSMPB + 26)        ; size (low 16)
        ld      (exec_size), hl
        ld      hl, (FSMPB + 28)
        ld      a, h
        or      l
        jp      nz, ret_false           ; over 64KB
        ld      hl, (FSMPB + 30)        ; load address
        ld      (exec_load), hl
        ex      de, hl
        jr      pep_validate
pep_entry:
        ld      de, 10
        add     hl, de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      (exec_start), de
        inc     hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      (exec_size), de
        inc     hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      (exec_load), de
pep_validate:
        ; validate: load in 0x4000..0xCFFF, end <= 0xD000
        ld      a, d
        cp      040h
        jp      c, ret_false
        ld      hl, (exec_size)
        ld      a, h
        or      l
        jp      z, ret_false
        add     hl, de
        jp      c, ret_false
        ld      a, h
        cp      0d0h
        jp      nc, ret_false
        ; with redirection the handler seat at 0xCE00
        ; must survive the child image load
        ld      a, (io_flags)
        or      a
        jr      z, pep_valok
        ld      a, d
        cp      0ceh
        jp      nc, ret_false
        ld      a, h
        cp      0ceh
        jr      c, pep_valok
        jp      nz, ret_false
        ld      a, l
        or      a
        jp      nz, ret_false
pep_valok:
        ; EMM + pool driver
        call    emm_present
        jp      c, ret_false
        call    C_EPADR
        jp      c, ret_false
        ld      (cfio_eptab), hl
        ld      hl, exec_key
        ld      a, 4                    ; user start
        call    ep_call
        jp      c, ret_false
        ld      (exec_slot), a
        inc     a
        ld      hl, 20                  ; pages (snapshot
                                        ; 0x4000-0xDFFF +
                                        ; staged child; +4
                                        ; for the io areas
                                        ; at +0x13000)
        ld      c, a
        ld      a, (io_flags)
        or      a
        ld      a, c
        jr      z, pep_pages
        ld      hl, 24
pep_pages:
        ld      c, 0
        push    af
        ld      a, 6                    ; allocate
        ld      (cfio_svc), a
        pop     af
        call    ep_call_a
        jp      c, pep_uend_false
        ld      (exec_head), hl
        call    exec_base_calc
        ; point the EMM stream helpers at our extent,
        ; remembering CFIO's base for the restore
        ld      hl, (cfio_base)
        ld      (exec_oldbase), hl
        ld      a, (cfio_base + 2)
        ld      (exec_oldbase + 2), a
        ld      hl, (exec_base)
        ld      (cfio_base), hl
        ld      a, (exec_base + 2)
        ld      (cfio_base + 2), a
        ; stage the program image at extent+0xA000,
        ; sector by sector through the load buffer
        ld      hl, (exec_size)
        ld      de, 255
        add     hl, de
        ld      a, h
        ld      (exec_sec), a
        ld      hl, 0a000h
        ld      (exec_off), hl
        ld      hl, (exec_start)
        ld      (exec_rec), hl
pep_stage:
        ld      a, (exec_sec)
        or      a
        jr      z, pep_staged
        dec     a
        ld      (exec_sec), a
        ld      de, (exec_rec)
        ld      hl, tscm_loadbuf
        ld      a, (fs_drv)
        or      a
        jr      nz, pep_rd
        call    C_DREAD
        jr      pep_rdchk
pep_rd:
        call    C_RREAD
pep_rdchk:
        jp      c, pep_fail
        ld      hl, tscm_loadbuf
        ld      de, (exec_off)
        ld      bc, 256
        call    emm_write
        ld      hl, (exec_off)
        ld      de, 256
        add     hl, de
        ld      (exec_off), hl
        ld      hl, (exec_rec)
        inc     hl
        ld      (exec_rec), hl
        jr      pep_stage
pep_staged:
        ; redirection prep: stage infile / append prefix
        ; into the extent io areas, then plant the
        ; handler and patch the IOCS entries.  Failures
        ; before the plant go through pep_fail with the
        ; entries untouched.
        ld      a, (io_flags)
        or      a
        jr      z, pep_argbuf
        ld      hl, 0
        ld      (io_inlen), hl
        ld      (io_outlen), hl
        and     2
        jr      z, pep_prep_out
        ld      hl, (io_in_val)
        ld      de, 03000h
        call    io_stage_file
        jp      c, pep_fail
        ld      (io_inlen), hl
pep_prep_out:
        ld      a, (io_flags)
        and     1
        jr      z, pep_plant
        ld      a, (io_app)
        or      a
        jr      z, pep_plant
        ld      hl, (io_out_val)
        ld      de, 05000h
        call    io_stage_file
        jr      c, pep_plant             ; absent: fresh
        ld      (io_outlen), hl
pep_plant:
        call    io_plant
pep_argbuf:
        call    exec_argbuf
        ; swap ourselves out (0x4000-0xDFFF: the child
        ; may load FSMOD/TSHELL over the EPOOL driver
        ; seat at 0xD000, PATHRUN -x for one)
        ld      hl, 04000h
        ld      de, 0
        ld      bc, 0a000h
        call    emm_write
        ; plant the trampoline and its data
        call    ovl_plant_tramp
        ld      hl, (exec_base)
        ld      (TRAMP + TD_BASE), hl
        ld      a, (exec_base + 2)
        ld      (TRAMP + TD_BASE2), a
        ld      hl, (exec_load)
        ld      (TRAMP + TD_LOAD), hl
        ld      hl, (exec_size)
        ld      (TRAMP + TD_PSIZE), hl
        ld      hl, (host_sp)
        ld      (TRAMP + TD_HOSTSP), hl
        ld      hl, exec_back
        ld      (TRAMP + TD_CONT), hl
        ld      a, (io_flags)
        ld      (TRAMP + TD_IOFLAG), a
        call    exec_launch
        ; exec_back jumps here with hl = exit code (the
        ; snapshot predates exec_launch's return address,
        ; so exec_back cannot RET to it)
eb_noio:
        call    C_ARGADR
        ld      de, 63
        add     hl, de
        ld      a, (hl)
        ld      (exec_code), a
        ld      a, (io_flags)
        and     1
        jr      z, eb_free
        call    io_write_outfile        ; before the free:
                                        ; capture is in the
                                        ; extent
eb_free:
        ; cfio_base currently holds our extent base (as
        ; saved), put CFIO's back and free the extent.
        ld      hl, (exec_oldbase)
        ld      (cfio_base), hl
        ld      a, (exec_oldbase + 2)
        ld      (cfio_base + 2), a
        xor     a
        ld      hl, (exec_head)
        push    af
        ld      a, 7                    ; free
        ld      (cfio_svc), a
        pop     af
        call    ep_call_a
        ld      a, (exec_slot)
        push    af
        ld      a, 5                    ; user end
        ld      (cfio_svc), a
        pop     af
        call    ep_call_a
        ld      a, (io_flags)
        and     1
        jr      z, eb_code
        ld      a, (io_status)
        ld      l, a
        ld      h, 0
        call    fix_from_int
        ex      de, hl
        ld      a, (exec_code)
        ld      l, a
        ld      h, 0
        call    fix_from_int
        jp      mk_cons                 ; (code . status)
eb_code:
        ld      a, (exec_code)
        ld      l, a
        ld      h, 0
        jp      pep_cont
pep_fail:
        ld      hl, (exec_oldbase)
        ld      (cfio_base), hl
        ld      a, (exec_oldbase + 2)
        ld      (cfio_base + 2), a
        xor     a
        ld      hl, (exec_head)
        push    af
        ld      a, 7
        ld      (cfio_svc), a
        pop     af
        call    ep_call_a
pep_uend_false:
        ld      a, (exec_slot)
        push    af
        ld      a, 5
        ld      (cfio_svc), a
        pop     af
        call    ep_call_a
        jp      ret_false

; (syscall num [a [bc [de [hl]]]]): call the RST 08H
; core-service layer by number (docs/syscall.md) and
; return (carry a bc de hl).  carry is #t/#f; the
; registers are signed 16-bit patterns (the poke/call
; convention: an address above 0x7fff is written as its
; negative pattern, e.g. 0xe400 as -7168).  Omitted
; registers are 0.  This is the one primitive that
; reaches every virtualised device behind the numbered
; services: IOCS seats 0-35, shell services 0x40-0x5f,
; display/graphics 0x60-0x71, PSG/PCG 0x80-0x91 and
; SYSCAP/SYSVER 0xf0/0xf1.  The number byte is patched
; into the overlay seat image before the RST; the seat
; is RAM and the byte is rewritten on every call, so
; eviction/reload of the module is harmless.
p_syscall:
        call    pa_arg1
        call    need_fix
        ld      a, l
        ld      (sc_num), a
        xor     a
        ld      (sc_a), a
        ld      hl, 0
        ld      (sc_bc), hl
        ld      (sc_de), hl
        ld      (sc_hl), hl
        ld      hl, (pa_rest)
        ld      a, h
        or      l
        jr      z, sc_go
        call    pa_arg1
        call    need_fix
        ld      a, l
        ld      (sc_a), a
        ld      hl, (pa_rest)
        ld      a, h
        or      l
        jr      z, sc_go
        call    pa_arg1
        call    need_fix
        ld      (sc_bc), hl
        ld      hl, (pa_rest)
        ld      a, h
        or      l
        jr      z, sc_go
        call    pa_arg1
        call    need_fix
        ld      (sc_de), hl
        ld      hl, (pa_rest)
        ld      a, h
        or      l
        jr      z, sc_go
        call    pa_arg1
        call    need_fix
        ld      (sc_hl), hl
        call    pa_end
sc_go:
        ld      a, (sc_num)
        ld      (sc_rst + 1), a
        ld      a, (sc_a)
        ld      bc, (sc_bc)
        ld      de, (sc_de)
        ld      hl, (sc_hl)
sc_rst:
        rst     008h
        db      0
        ld      (sc_hl), hl
        ld      (sc_de), de
        ld      (sc_bc), bc
        ld      (sc_a), a
        ld      a, 0
        jr      nc, sc_nc
        inc     a
sc_nc:
        ld      (sc_carry), a
        ld      hl, 0
        ld      (ai_list), hl
        ld      hl, (sc_hl)
        call    sc_push
        ld      hl, (sc_de)
        call    sc_push
        ld      hl, (sc_bc)
        call    sc_push
        ld      a, (sc_a)
        ld      l, a
        ld      h, 0
        call    sc_push
        ld      a, (sc_carry)
        or      a
        ld      hl, 2                    ; #f
        jr      z, sc_cons
        ld      hl, 4                    ; #t
sc_cons:
        ld      de, (ai_list)
        jp      mk_cons

sc_push:
        call    fix_from_int
        ld      de, (ai_list)
        call    mk_cons
        ld      (ai_list), hl
        ret
