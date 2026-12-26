; fs2cons.inc - consumer-side FS1 ver.1 helpers for
; standalone TOSD programs (DIR / DEL / REN / COPY /
; REBUILD / FSUTIL).  Everything here rides the FSMOD
; boundary (spec 3.7.3): the FS2 services via RST 08H
; numbers 53h-5Eh and the FSMPB parameter block at
; 0E9C0h.  No consumer reads ver.1 on-disk structures
; directly; the only format knowledge is the volume
; claim test (descriptor generation 3 + flag bit1,
; spec 3.7.2) used to choose the ver.1 path.
;
; The including program defines IOCS_BASE and DIRBUF
; (256B) before the include and provides fs_drv
; (fs1prog.inc) or its own drive cell of that name.
;
; PB layout (FSMPB, spec 3.7.2): +0 drive, +1 flags,
; +2 name 16, +18 directory LE32 (0 = root), +22 start
; LE32, +26 size LE32, +30 load LE16, +32 mtime/free,
; +36 pointer, +38 second directory LE32, +42 attr.
F2PB            equ     0e9c0h
F2_DRV          equ     0
F2_FLAG         equ     1
F2_NAME         equ     2
F2_DIR          equ     18
F2_START        equ     22
F2_SIZE         equ     26
F2_LOAD         equ     30
F2_MTIME        equ     32
F2_PTR          equ     36
F2_DIR2         equ     38
F2_ATTR         equ     42

; f2_is_ver1: a = drive -> carry clear when the volume
; claims FS1 ver.1 (descriptor generation 3 + flag
; bit1).  Read-only (MINFO into DIRBUF).  Carry set =
; not ver.1 / unreadable; the caller then takes its
; legacy/ver.0 path, which refuses ver.1 volumes it
; cannot handle.
f2_is_ver1:
        IF      DEFINED F2_HDIO
        cp      3
        jr      z, f2v_hd
        cp      4
        jr      z, f2v_lo
        ENDIF
        ld      hl, DIRBUF
        call    C_MINFO
        ret     c
        ld      a, (DIRBUF + 4)
        cp      3
        jr      nz, f2v_no
        ld      a, (DIRBUF + 14)
        and     2
        jr      z, f2v_no
        or      a
        ret
f2v_no:
        scf
        ret
        IF      DEFINED F2_HDIO
; Drive 3 (HD0:, spec 2.17): MINFO has no such drive,
; so claim by resolving the root through FS2_PATH
; itself (the module validates the descriptor, the
; superblock and the index; HDDRV absent or a blank /
; foreign disk fails defined).  PB is clobbered, as
; DIRBUF is on the MINFO path.
f2v_lo:
        ld      a, 4
        jr      f2v_claim
f2v_hd:
        ld      a, 3
f2v_claim:
        push    af
        call    f2_pb_clear
        pop     af
        ld      (F2PB + F2_DRV), a
        ld      hl, f2v_root
        ld      (F2PB + F2_PTR), hl
        rst     008h
        db      059h                    ; FS2_PATH
        ret                             ; carry = not ver.1
f2v_root:
        db      "/", 0
        ENDIF

; f2_pb_clear: zero the parameter block.
f2_pb_clear:
        ld      hl, F2PB
        ld      b, 64
        xor     a
f2pc_lp:
        ld      (hl), a
        inc     hl
        djnz    f2pc_lp
        ret

; f2_path: hl = path string, a = drive.  PATH service
; with that drive's cwd (spec 3.7.4; a drive prefix in
; the path selects that drive's cwd instead).  Out
; (spec 3.7.2): PB name/parent, PB_FLAG bit0 exists /
; bit1 directory / bit2 trailing slash, PB
; start/size/load/attr filled when present.  Carry set
; = absent (A = 0, parent/name still valid) or error
; (A = 1).
f2_path:
        ld      (f2p_ptr), hl
        ld      (f2p_drv), a
        ; drive prefix FD0:/RD0:/RD1:/HD0: selects the
        ; cwd drive (HD0: has no ENV cwd cell yet, so
        ; its relative paths start at the root)
        ld      a, (hl)
        call    upcase
        cp      'F'
        jr      z, f2p_fd
        IF      DEFINED F2_HDIO
        cp      'H'
        jr      z, f2p_hd
        cp      'L'
        jr      z, f2p_lo
        ENDIF
        cp      'R'
        jr      nz, f2p_go
        inc     hl
        ld      a, (hl)
        call    upcase
        cp      'D'
        jr      nz, f2p_go
        inc     hl
        ld      a, (hl)
        cp      '0'
        jr      z, f2p_r0
        cp      '1'
        jr      nz, f2p_go
        ld      c, 2                    ; RD1:
        jr      f2p_rset
f2p_r0:
        ld      c, 1                    ; RD0:
f2p_rset:
        inc     hl
        ld      a, (hl)
        cp      ':'
        jr      nz, f2p_go
        ld      a, c
        ld      (f2p_drv), a
        jr      f2p_go
        IF      DEFINED F2_HDIO
f2p_hd:
        ld      c, 'D'
        ld      b, 3
        jr      f2p_hl
f2p_lo:
        ld      c, 'O'
        ld      b, 4
f2p_hl:
        inc     hl
        ld      a, (hl)
        call    upcase
        cp      c
        jr      nz, f2p_go
        inc     hl
        ld      a, (hl)
        cp      '0'
        jr      nz, f2p_go
        inc     hl
        ld      a, (hl)
        cp      ':'
        jr      nz, f2p_go
        ld      a, b
        ld      (f2p_drv), a
        jr      f2p_go
        ENDIF
f2p_fd:
        inc     hl
        ld      a, (hl)
        call    upcase
        cp      'D'
        jr      nz, f2p_go
        inc     hl
        ld      a, (hl)
        cp      '0'
        jr      nz, f2p_go
        inc     hl
        ld      a, (hl)
        cp      ':'
        jr      nz, f2p_go
        xor     a
        ld      (f2p_drv), a
f2p_go:
        call    f2_pb_clear
        ld      a, (f2p_drv)
        ld      (F2PB + F2_DRV), a
        ld      b, a
        ld      a, 4
        rst     008h
        db      05fh                    ; ENV get cwd
        jr      c, f2p_nocwd
        ld      de, F2PB + F2_DIR
        ld      bc, 4
        ldir
f2p_nocwd:
        ld      hl, (f2p_ptr)
        ld      (F2PB + F2_PTR), hl
        rst     008h
        db      059h                    ; FS2_PATH
        ret
f2p_ptr:        dw      0
f2p_drv:        db      0

        IF      NOT DEFINED F2_MINIMAL
; f2_resolve_dir: hl = directory path string ("" or
; "/" = root), a = drive -> hl = directory head block
; (0 = root convention), carry = not a directory /
; absent / error.  PB ends holding the PATH result.
f2_resolve_dir:
        call    f2_path
        jr      c, f2rd_bad
        ld      a, (F2PB + F2_FLAG)
        and     3
        cp      3
        jr      nz, f2rd_bad
        ; "." names the directory itself: its head is
        ; the parent field; otherwise FIND the entry
        ld      a, (F2PB + F2_NAME)
        cp      '.'
        jr      nz, f2rd_find
        ld      a, (F2PB + F2_NAME + 1)
        cp      ' '
        jr      nz, f2rd_find
        ld      hl, (F2PB + F2_DIR)
        or      a
        ret
f2rd_find:
        rst     008h
        db      053h                    ; FS2_FIND
        ret     c
        ld      hl, (F2PB + F2_START)
        or      a
        ret
f2rd_bad:
        scf
        ret

; f2_name16: hl = text, de = 16-byte destination.
; Space-pad one name component (case preserved) (no path
; separators).  Carry = empty / over 16 / bad char.
; hl ends past the token.
f2_name16:
        push    de
        ld      b, 16
        ld      a, ' '
f2n_sp:
        ld      (de), a
        inc     de
        djnz    f2n_sp
        pop     de
        ld      c, 0
f2n_lp:
        ld      a, (hl)
        or      a
        jr      z, f2n_end
        cp      ' '
        jr      z, f2n_end
        cp      09h
        jr      z, f2n_end
        cp      '/'
        jr      z, f2n_bad
        cp      05ch
        jr      z, f2n_bad
        cp      ':'
        jr      z, f2n_bad
        cp      021h
        jr      c, f2n_bad
        cp      07fh
        jr      z, f2n_bad
        ld      a, c
        cp      16
        jr      nc, f2n_bad
        ld      a, (hl)
        ld      (de), a
        inc     hl
        inc     de
        inc     c
        jr      f2n_lp
f2n_end:
        ld      a, c
        or      a
        jr      z, f2n_bad
        or      a
        ret
f2n_bad:
        scf
        ret

; f2_print_name16: hl = 16-byte space-padded name ->
; print trimmed.  Uses C_CONOUT.
f2_print_name16:
        ld      b, 16
f2p_lp:
        ld      a, (hl)
        cp      ' '
        ret     z
        or      a
        ret     z
        push    hl
        push    bc
        call    C_CONOUT
        pop     bc
        pop     hl
        inc     hl
        djnz    f2p_lp
        ret
        ENDIF
