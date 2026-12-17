; minfo.inc - IOCS MINFO (31): device descriptor query
; (spec 3.6, roadmap 79). Shared by all machines; include
; after the media IOCS (needs i_dread / i_rread, which
; preserve hl, and rd_blocks) and after data_*.inc's
; dir_magic. Machine constants DATAREC0 / MAXREC apply.
;
;   in:  a = drive (0 = FD, 1 = RD0, 2 = RD1 on X1
;        classic), hl = buffer (256 B)
;   out: the directory sector is read into the buffer and the
;        header (+0..15) is completed in place to the
;        effective descriptor: a descriptor disk (+4 >= 2,
;        invariants sane) keeps its stored fields; a legacy
;        disk gets +8..15 filled with the drive's
;        conventional values (data start / total / no free
;        index / no flags). The FD total is media-driven
;        (roadmap 180): on the X1 the FD driver's media
;        selection (fd_media, roadmap 179 - settled by the
;        directory read itself) picks MAXREC (2D) or
;        MAXREC2HD (2HD), so MINFO is the capacity
;        authority every format/migrate path reads. Even
;        when the FD read fails or the magic is absent
;        (blank medium), +8..15 are completed the same
;        way before carry is returned, so a formatter can
;        take the total from the buffer. carry = error
;        (bad drive, read error, RAMDISK not configured,
;        no "TOSD" magic, broken descriptor invariants).
;   bc / de / hl preserved. Read-only: never writes.
; The drive number is kept in b throughout.

i_minfo:
        push    bc
        push    de
        push    hl
        ld      (mn_buf), hl            ; for the blank fill
        ld      b, a                    ; b = drive
        ld      de, 32                  ; FD directory record
        or      a
        jr      z, mn_rd
        IF      DEFINED EXTIOCS
        cp      3
        jr      nc, mn_fail             ; 1 = RD0, 2 = RD1
        dec     a
        call    rd_sel                  ; unit for i_rread
                                        ; (preserves bc/de/hl)
        ELSE
        cp      1
        jr      nz, mn_fail
        ENDIF
        ld      de, 0                   ; RAMDISK block 0
        IF      DEFINED EXTIOCS
        xor     a                       ; read the unit rd_sel
        call    r_io_sel                ; selected (cur_drv may
                                        ; name the other unit)
        ELSE
        call    i_rread
        ENDIF
        jr      mn_got
mn_rd:
        call    i_dread
mn_got:
        jr      c, mn_blank             ; read error: still fill
        ld      de, dir_magic           ; "TOSD"
        call    magic4                  ; hl -> buffer + 4
        jr      c, mn_blank             ; no magic: blank medium
        ; hl = buffer + 4: descriptor generation
        ld      a, (hl)
        cp      2
        jr      nc, mn_desc             ; +4 >= 2: descriptor
        jr      mn_legacy               ; legacy disk

; blank / unreadable FD: complete +8..15 (media total)
; in the buffer, then fail - the formatter's capacity
; source (roadmap 180). RAMDISK keeps the plain failure.
mn_blank:
        ld      a, b
        or      a
        jr      nz, mn_fail
        ld      hl, (mn_buf)
        ld      de, 8
        add     hl, de                  ; hl -> +8
        call    mn_fill
        jr      mn_fail

; legacy disk: fill +8..15 with conventional values
mn_legacy:
        inc     hl
        inc     hl
        inc     hl
        inc     hl                      ; hl -> +8
        call    mn_fill
        jr      mn_ok

; mn_fill: hl -> +8, b = drive; write +8..15 conventional
; values. Clobbers a / bc / de / hl.
mn_fill:
        ld      a, b
        or      a
        jr      z, mn_lfd
        ld      de, 1                   ; RAMDISK data start
        ld      bc, (rd_blocks)         ; total = RINIT value
        jr      mn_lst
mn_lfd:
        ld      de, DATAREC0            ; FD data start (48)
        ld      bc, MAXREC              ; FD total: 2D 1280
        IF      DEFINED TARGET_X1
        ld      a, (fd_media)           ; 179 media selection,
        or      a                       ; settled by the read
        jr      z, mn_lst
        ld      bc, MAXREC2HD           ; 2HD: 2464 (180)
        ENDIF
mn_lst:
        ld      (hl), e
        inc     hl
        ld      (hl), d
        inc     hl
        ld      (hl), c
        inc     hl
        ld      (hl), b
        inc     hl
        xor     a
        ld      b, 4
mn_lz:
        ld      (hl), a                 ; +12..15 = 0
        inc     hl
        djnz    mn_lz
        ret
mn_fail:
        scf
        jr      mn_pop
mn_ok:
        or      a
mn_pop:
        pop     hl
        pop     de
        pop     bc
        ret

; descriptor disk: validate the invariants (spec 3.6)
mn_desc:
        ld      a, b
        or      a
        ld      de, 33                  ; FD: directory end
        jr      z, mn_dm
        ld      de, 1                   ; RAMDISK: dir end
mn_dm:
        ld      (mn_min), de
        inc     hl
        inc     hl
        inc     hl
        inc     hl                      ; hl -> +8
        ld      de, mn_ds
        ld      bc, 6
        ldir                            ; ds / total / pos
        ld      hl, (mn_ds)
        ld      de, (mn_min)
        or      a
        sbc     hl, de
        jr      c, mn_fail              ; data start < dir end
        ld      hl, (mn_ds)
        ld      de, (mn_tot)
        or      a
        sbc     hl, de
        jr      nc, mn_fail             ; total <= data start
        ld      hl, (mn_pos)
        ld      a, h
        or      l
        jr      z, mn_ok                ; no free index: fine
        ld      de, (mn_min)
        or      a
        sbc     hl, de
        jr      c, mn_fail              ; index pos < dir end
        ld      hl, (mn_pos)
        ld      de, (mn_tot)
        or      a
        sbc     hl, de
        jr      nc, mn_fail             ; index pos >= total
        jr      mn_ok

        IF      DEFINED NUCLEUS
mn_buf          equ     0e2f6h         ; 232 shrink hole cells
mn_ds           equ     0e2f8h         ; (GTLEDIT seat tail,
mn_tot          equ     0e2fah         ; boot-cleared; every cell
mn_pos          equ     0e2fch         ; is written before read
mn_min          equ     0e2feh         ; within one MINFO call)
        ELSE
mn_buf:
        dw      0
mn_ds:
        dw      0
mn_tot:
        dw      0
mn_pos:
        dw      0
mn_min:
        dw      0
        ENDIF
