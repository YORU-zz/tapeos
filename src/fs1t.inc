; fs1t.inc - FS1T tape block-device layer for standalone
; programs (spec 4.7).  FS1T is not a filesystem: a tape is
; a sequence of fixed 4 KiB blocks (16 x 256-byte records),
; each carried as one ordinary tape program (32-byte info
; block + 4096-byte data block, spec 4.1) over the existing
; tape IOCS entries 10-14, and an FS1 ver.1 volume in raw
; geometry (spec 3.7.2) lives on those records unchanged.
; The info header carries the block number, the total block
; count and a CRC-16 of the data, so a reader can scan
; headers to find its position (head seek), detect a
; damaged block, and rewrite a single block in place.  The
; 800-one leaders before the info and data blocks are the
; guard interval that absorbs the start offset of an
; in-place rewrite on a real deck.  (Reproduction-side
; seasoning: the novel does not specify a tape block
; device; see spec 4.7.)
;
; The including program defines, before the include:
;   IOCS_BASE   IOCS table address (0xE400 / 0xC400)
;   T1_STAGE    4096-byte staging buffer
;   T1_SCRATCH  4096-byte scratch/cache buffer
; and provides C_CONOUT etc. only if it prints; this layer
; itself prints nothing.
;
; State: (t1_pos) = block number the deck is positioned at
; (0xFFFF = unknown), (t1_total) = volume blocks (0 =
; unknown, learned from the first header read),
; (t1_cache) = block held in T1_SCRATCH (0xFFFF = none).
; Errors return carry set with (t1_err) = 1 I/O, 2 header,
; 3 sequence/total mismatch, 4 CRC, and (t1_errblk) naming
; the block.  After any error the position is unknown.
;
; Routines:
;   t1_rew           rewind; position = block 0
;   t1_invalidate    position + cache unknown
;   t1_read_block    hl = block, de = dest (4096),
;                    a bit0 = ignore CRC (positioning reads)
;   t1_write_block   hl = block, de = source (4096);
;                    (t1_total) must be set; the caller has
;                    positioned the deck (sequential append
;                    after EJECT, or t1_rewrite_block)
;   t1_rewrite_block hl = block, de = source (not
;                    T1_SCRATCH): seek to the block start
;                    (read the previous block, or rewind
;                    for block 0) and overwrite in place
;   t1_read_rec      hl = record, de = dest (256); reads
;                    through the one-block cache
;   t1_crc16         hl = ptr, de = length -> hl = CRC-16/
;                    CCITT-FALSE (poly 0x1021, init 0xFFFF)

        IF      NOT DEFINED C_TINF
C_TINF          equ     IOCS_BASE + 3 * 10
C_TDAT          equ     IOCS_BASE + 3 * 11
C_TWINF         equ     IOCS_BASE + 3 * 12
C_TWDAT         equ     IOCS_BASE + 3 * 13
C_TCTRL         equ     IOCS_BASE + 3 * 14
        ENDIF

t1_invalidate:
        ld      hl, 0ffffh
        ld      (t1_pos), hl
        ld      (t1_cache), hl
        ret

t1_rew:
        ld      a, 4
        call    C_TCTRL                 ; REW
        ld      hl, 0
        ld      (t1_pos), hl
        ret

; t1_crc16: hl = ptr, de = length -> hl = crc
t1_crc16:
        ld      (t1_ptr), hl
        ld      (t1_left), de
        ld      hl, 0ffffh
        ld      (t1_crcwork), hl
t1c_lp:
        ld      hl, (t1_left)
        ld      a, h
        or      l
        jr      z, t1c_done
        dec     hl
        ld      (t1_left), hl
        ld      hl, (t1_ptr)
        ld      a, (hl)
        inc     hl
        ld      (t1_ptr), hl
        ld      hl, (t1_crcwork)
        xor     h
        ld      h, a
        ld      b, 8
t1c_bit:
        add     hl, hl
        jr      nc, t1c_nx
        ld      a, l
        xor     021h
        ld      l, a
        ld      a, h
        xor     010h
        ld      h, a
t1c_nx:
        djnz    t1c_bit
        ld      (t1_crcwork), hl
        jr      t1c_lp
t1c_done:
        ld      hl, (t1_crcwork)
        ret

; t1_read_block: hl = block, de = dest, a bit0 ignore CRC.
; Scans forward from the current position (rewinding first
; when the target is behind it or the position is unknown),
; reading and discarding intervening data blocks into dest.
t1_read_block:
        ld      (t1_blk), hl
        ld      (t1_dest), de
        ld      (t1_flags), a
        ld      hl, (t1_pos)
        ld      a, h
        and     l
        inc     a
        jr      z, t1r_rew              ; pos = 0xFFFF
        ld      hl, (t1_blk)
        ld      de, (t1_pos)
        or      a
        sbc     hl, de                  ; target - pos
        jr      nc, t1r_scan            ; target >= pos
t1r_rew:
        call    t1_rew
t1r_scan:
        ld      hl, t1_infobuf
        call    C_TINF
        jr      c, t1r_ioerr
        call    t1_check_info           ; carry = header error
        jr      c, t1r_hdrerr
        ; header block must be the expected position
        ld      hl, (t1_infobuf + 24)
        ld      de, (t1_pos)
        or      a
        sbc     hl, de
        jr      nz, t1r_seqerr
        ; total: learn it, or check it stays consistent
        ld      hl, (t1_total)
        ld      a, h
        or      l
        jr      nz, t1r_totchk
        ld      hl, (t1_infobuf + 26)
        ld      (t1_total), hl
        jr      t1r_data
t1r_totchk:
        ld      hl, (t1_infobuf + 26)
        ld      de, (t1_total)
        or      a
        sbc     hl, de
        jr      nz, t1r_seqerr
t1r_data:
        ld      hl, (t1_dest)
        ld      de, 4096
        call    C_TDAT
        jr      c, t1r_ioerr
        ld      hl, (t1_pos)
        inc     hl
        ld      (t1_pos), hl            ; deck now at next block
        dec     hl
        ld      de, (t1_blk)
        or      a
        sbc     hl, de
        jr      nz, t1r_scan            ; not the target yet
        ; target read: CRC unless ignored
        ld      a, (t1_flags)
        and     1
        jr      nz, t1r_ok
        ld      hl, (t1_dest)
        ld      de, 4096
        call    t1_crc16
        ld      de, (t1_infobuf + 28)
        or      a
        sbc     hl, de
        jr      nz, t1r_crcerr
t1r_ok:
        or      a
        ret
t1r_ioerr:
        ld      a, 1
        jr      t1r_fail
t1r_hdrerr:
        ld      a, 2
        jr      t1r_fail
t1r_seqerr:
        ld      a, 3
        jr      t1r_fail
t1r_crcerr:
        ld      a, 4
t1r_fail:
        ld      (t1_err), a
        cp      4
        jr      z, t1r_failblk
        ld      hl, (t1_pos)
        jr      t1r_failset
t1r_failblk:
        ld      hl, (t1_blk)
t1r_failset:
        ld      (t1_errblk), hl
        call    t1_invalidate
        scf
        ret

; t1_check_info: validate t1_infobuf (34 bytes incl. the
; byte-sum checksum).  carry = bad header.
t1_check_info:
        ld      a, (t1_infobuf)
        cp      001h
        jr      nz, t1ci_bad
        ld      hl, t1_infobuf + 1
        ld      de, t1_name
        ld      b, 4
t1ci_nm:
        ld      a, (de)
        cp      (hl)
        jr      nz, t1ci_bad
        inc     hl
        inc     de
        djnz    t1ci_nm
        ld      a, (t1_infobuf + 14)
        cp      'T'
        jr      nz, t1ci_bad
        ld      a, (t1_infobuf + 15)
        cp      '1'
        jr      nz, t1ci_bad
        ld      a, (t1_infobuf + 17)     ; format version
        cp      1
        jr      nz, t1ci_bad
        ld      hl, (t1_infobuf + 18)   ; size = 4096
        ld      de, 4096
        or      a
        sbc     hl, de
        jr      nz, t1ci_bad
        ld      a, (t1_infobuf + 30)     ; magic "FT"
        cp      'F'
        jr      nz, t1ci_bad
        ld      a, (t1_infobuf + 31)
        cp      'T'
        jr      nz, t1ci_bad
        ; byte-sum checksum over the 32 info bytes
        ld      hl, t1_infobuf
        ld      de, 0
        ld      b, 32
t1ci_sum:
        ld      a, (hl)
        inc     hl
        add     a, e
        ld      e, a
        jr      nc, t1ci_nc
        inc     d
t1ci_nc:
        djnz    t1ci_sum
        ld      hl, (t1_infobuf + 32)
        or      a
        sbc     hl, de
        jr      nz, t1ci_bad
        or      a
        ret
t1ci_bad:
        scf
        ret

; t1_write_block: hl = block, de = source.  The deck must
; already be positioned at the block start (fresh tape after
; EJECT for a sequential write, or the seek in
; t1_rewrite_block).  (t1_total) must be set.
t1_write_block:
        ld      (t1_blk), hl
        ld      (t1_dest), de
        ; build the info block
        ld      hl, t1_infobuf
        ld      b, 34
        xor     a
t1w_clr:
        ld      (hl), a
        inc     hl
        djnz    t1w_clr
        ld      a, 001h
        ld      (t1_infobuf), a
        ld      hl, t1_name
        ld      de, t1_infobuf + 1
        ld      bc, 4
        ldir
        ; block number as 4 decimal digits at +5..+8
        ld      hl, (t1_blk)
        ld      de, 1000
        call    t1_digit
        ld      (t1_infobuf + 5), a
        ld      de, 100
        call    t1_digit
        ld      (t1_infobuf + 6), a
        ld      de, 10
        call    t1_digit
        ld      (t1_infobuf + 7), a
        ld      a, l
        add     a, '0'
        ld      (t1_infobuf + 8), a
        ld      hl, t1_infobuf + 9      ; pad name to 13
        ld      b, 5
        ld      a, ' '
t1w_pad:
        ld      (hl), a
        inc     hl
        djnz    t1w_pad
        ld      a, 'T'
        ld      (t1_infobuf + 14), a
        ld      a, '1'
        ld      (t1_infobuf + 15), a
        ld      a, ' '
        ld      (t1_infobuf + 16), a
        ld      a, 1                    ; format version
        ld      (t1_infobuf + 17), a
        ld      hl, 4096
        ld      (t1_infobuf + 18), hl
        ld      hl, 08000h              ; load/exec: staging
        ld      (t1_infobuf + 20), hl
        ld      (t1_infobuf + 22), hl
        ld      hl, (t1_blk)
        ld      (t1_infobuf + 24), hl
        ld      hl, (t1_total)
        ld      (t1_infobuf + 26), hl
        ld      hl, (t1_dest)
        ld      de, 4096
        call    t1_crc16
        ld      (t1_infobuf + 28), hl
        ld      a, 'F'
        ld      (t1_infobuf + 30), a
        ld      a, 'T'
        ld      (t1_infobuf + 31), a
        ld      hl, t1_infobuf
        call    C_TWINF
        ld      hl, (t1_dest)
        ld      de, 4096
        call    C_TWDAT
        call    t1_invalidate           ; position after REC
        or      a                       ; is not a read position
        ret

; t1_digit: hl = value, de = divisor -> a = digit char,
; hl = remainder.  (Block numbers stay below 10000.)
t1_digit:
        ld      a, '0' - 1
t1d_lp:
        inc     a
        or      a
        sbc     hl, de
        jr      nc, t1d_lp
        add     hl, de
        ret

        IF      NOT DEFINED CFIO_T1
; t1_rewrite_block: hl = block, de = source (not
; T1_SCRATCH).  Seek to the block start and overwrite it in
; place; neighbouring blocks are not touched.  On a real
; deck the guard leader absorbs the REC start offset.  In
; the xmil core a REC that does not directly follow a REC
; starts a fresh tape, so in-place rewrite is a real-deck
; operation there (spec 4.7); the host tool's rewrite is
; the container-side equivalent.
t1_rewrite_block:
        ld      (t1_rwblk), hl          ; t1_blk is reused by
        ld      (t1_src), de            ; the positioning read
        ld      a, h
        or      l
        jr      z, t1rw_rew
        dec     hl                      ; read previous block:
        ld      de, T1_SCRATCH          ; deck ends at the
        ld      a, 1                    ; target block start
        call    t1_read_block           ; (CRC ignored: only
        ret     c                       ; positioning matters)
        jr      t1rw_write
t1rw_rew:
        call    t1_rew
t1rw_write:
        ld      hl, 0ffffh
        ld      (t1_cache), hl
        ld      hl, (t1_rwblk)
        ld      de, (t1_src)
        jp      t1_write_block

; t1_read_rec: hl = record, de = dest (256 bytes), through
; the one-block cache in T1_SCRATCH (CRC verified on load).
t1_read_rec:
        ld      (t1_rec), hl
        ld      (t1_rdest), de          ; t1_dest is reused
                                        ; by t1_read_block
        ; block = rec >> 4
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
        ld      l, a
        ld      h, 0                    ; hl = block (rec < 4096)
        ld      de, (t1_cache)
        push    hl
        or      a
        sbc     hl, de
        pop     hl
        jr      z, t1rr_copy
        ld      (t1_cache), hl
        ld      de, T1_SCRATCH
        xor     a
        call    t1_read_block
        jr      c, t1rr_fail
t1rr_copy:
        ld      a, (t1_rec)
        and     00fh
        ld      h, a
        ld      l, 0
        ld      de, T1_SCRATCH
        add     hl, de
        ld      de, (t1_rdest)
        ld      bc, 256
        ldir
        or      a
        ret
t1rr_fail:
        ld      hl, 0ffffh
        ld      (t1_cache), hl
        scf
        ret

        ENDIF
t1_name:        db      "FS1T"
t1_infobuf:     ds      34
t1_pos:         dw      0ffffh
t1_total:       dw      0
t1_cache:       dw      0ffffh
t1_blk:         dw      0
t1_rwblk:       dw      0
t1_src:         dw      0
t1_dest:        dw      0
t1_rdest:       dw      0
t1_rec:         dw      0
t1_ptr:         dw      0
t1_left:        dw      0
t1_crcwork:     dw      0
t1_errblk:      dw      0
t1_err:         db      0
t1_flags:       db      0
