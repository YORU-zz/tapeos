; fmtprog.inc - foreign disk format layer for TOSD disk
; programs (roadmap 55): format detection, the CP/M
; (X1-2D DPB) driver and the FAT12 (256 B sector) driver,
; the name mapping of spec 3.4/3.8, and TOSD streaming
; read/write built on fs1prog.inc. The Hu-BASIC (X1 2D)
; driver was added by roadmap 56 (see its section).
;
; The including program defines, before fs1prog.inc:
;   IOCS_BASE   IOCS table address (0xE400 / 0xC400)
;   DIRBUF      0x7000 by convention
;   IDXBUF      0x7100 by convention
; and, before this file:
;   SECBUF      256 B sector buffer (0x7200)
;   SECBUF2     256 B sector buffer (0x7300)
;   FATBUF      1024 B FAT cache (0x7400)
;   CPMDIR      2048 B CP/M directory cache (0x7800)
;   STAGE       16 KB staging buffer (FCOPY swap copies)
; and provides print/input via the IOCS calls below.
; include order: fs1prog.inc, hubsig.inc, fmtprog.inc.
; (The buffer block sat at 0x6800..0x7800 in roadmap 55;
; roadmap 56 moved it to 0x7000..0x8000 because the
; tools outgrew the 0x4000..0x6800 code area - a tool's
; own variables must never reach the buffer block.)
;
; Format kinds (fmt_kind):
;   0 unknown / 1 TOSD legacy / 2 TOSD FS1 ver.0 /
;   3 FAT / 4 undecided (possibly Hu-BASIC, no
;   signature) / 5 CP/M / 6 Hu-BASIC (signature
;   matched) / 7 TOSD FS2 (descriptor generation
;   3 + flags 3, spec 3.7.2) / 9 TOSD FS1
;   (generation 3 + flags 7, spec 3.7.9; without
;   these a hierarchical disk misclassifies as
;   legacy, because record 40 holds an index
;   magic, and FS1/FS2 must not cross-claim)
;
; Write discipline (brief, roadmap 55): detection never
; writes. FAT writes need no extra confirmation (the
; BPB is self-describing); CP/M writes are gated by the
; CALLER (the format is heuristic) - FNEW's explicit
; format choice and FCOPY's confirmation prompt are the
; two gates. Unknown / undecided disks are never
; written by the drivers.

C_RTGET         equ     IOCS_BASE + 3 * 23

; --- CP/M X1-2D DPB (spec 3.8) ---
CPM_SPT         equ     32
CPM_OFF         equ     4
; SPT counts 128 B CP/M sectors; in 256 B records the
; directory starts at OFF*SPT/2 = 64 (spec 3.8).  The
; formula once omitted the /2 and the FCOPY/FDIR/FNEW
; driver used record 128, disagreeing with the spec
; and with DSM=151; fixed with the CPMOD module
; (2026-12-15).  Disks formatted by the old driver
; (directory at 128) are not claimed by either driver.
CPM_DIRREC      equ     CPM_OFF * CPM_SPT / 2   ; 64
CPM_NENT        equ     64
CPM_DSM         equ     151
CPM_DATAREC     equ     CPM_DIRREC + 8          ; 72
CPM_BLKRECS     equ     8                       ; 2048 B / 256

; --- physical layer (foreign volume) ---
; Default: the FD (drive 0), sec_read/sec_write are
; plain equates and every includer is byte-identical.
; A program defining FMT_DRVSEL (FDIR, B15) gets real
; routines honouring (fmt_drv): 0 = FD, 1/2 = RD0/RD1
; foreign volume at the same record numbers, with
; cur_drv selected around RREAD/RWRITE and restored.
        IF      DEFINED FMT_DRVSEL
sec_read:
        xor     a
        jr      fmt_io
sec_write:
        ld      a, 1
fmt_io:
        ld      (fmt_rw), a
        ld      a, (fmt_drv)
        or      a
        jr      z, fmt_fd
        ld      a, (0e904h)             ; cur_drv
        ld      (fmt_savdrv), a
        ld      a, (fmt_drv)
        ld      (0e904h), a
        ld      a, (fmt_rw)
        or      a
        jr      nz, fmt_wr
        call    C_RREAD
        jr      fmt_done
fmt_wr:
        call    C_RWRITE
fmt_done:
        push    af
        ld      a, (fmt_savdrv)
        ld      (0e904h), a
        pop     af
        ret
fmt_fd:
        ld      a, (fmt_rw)
        or      a
        jp      z, C_DREAD
        jp      C_DWRITE
fmt_drv:        db      0
fmt_rw:         db      0
fmt_savdrv:     db      0
        ELSE
sec_read:       equ     C_DREAD                 ; de=rec, hl=buf
sec_write:      equ     C_DWRITE
        ENDIF

; flush0: read a high record into SECBUF2 (FD flush
; assist, see fs1prog.inc flush_fd). Record 0 itself
; is NOT used: reading track 0 back makes the
; emulator core drop pending track-0 writes (the
; FAT area and root directory live there), while a
; high record triggers the same write-back safely.
; Destroys SECBUF2.
flush0:
        IF      DEFINED FMT_DRVSEL
        ld      a, (fmt_drv)
        or      a
        ret     nz                      ; RAMDISK: no flush
        ENDIF
        ld      de, 1000
        ld      hl, SECBUF2
        jp      sec_read

        IF      NOT DEFINED FMT_MINIMAL
; --- decimal printing ---
; dv32 (4 bytes LE) /= 10 in place; a = remainder.
div32_10:
        ld      de, 0                   ; remainder (< 10 at
        ld      b, 32                   ;  every step start,
dv_l:                                   ;  <= 19 after the
        or      a                       ;  shift, so d = 0)
        ld      hl, dv32
        rl      (hl)
        inc     hl
        rl      (hl)
        inc     hl
        rl      (hl)
        inc     hl
        rl      (hl)                    ; carry = old bit 31
        rl      e
        rl      d                       ; remainder = rem*2+bit
        ld      a, e
        sub     10
        jr      c, dv_skip              ; remainder < 10
        ld      e, a                    ; remainder -= 10
        ld      a, (dv32)
        or      1
        ld      (dv32), a               ; quotient bit = 1
dv_skip:
        djnz    dv_l
        ld      a, e
        ret

; prt_dec32: print hl:de (hl = high word) in decimal.
prt_dec32:
        ld      a, e
        ld      (dv32), a
        ld      a, d
        ld      (dv32 + 1), a
        ld      a, l
        ld      (dv32 + 2), a
        ld      a, h
        ld      (dv32 + 3), a
        ld      c, 0                    ; digit count
pd_lp:
        call    div32_10
        add     a, '0'
        push    af
        inc     c
        ld      a, (dv32)
        ld      hl, dv32 + 1
        or      (hl)
        inc     hl
        or      (hl)
        inc     hl
        or      (hl)
        jr      nz, pd_lp
pd_out:
        pop     af
        call    C_CONOUT
        dec     c
        jr      nz, pd_out
        ret

; prt_dec16: print hl in decimal.
prt_dec16:
        ld      e, l
        ld      d, h
        ld      hl, 0
        jr      prt_dec32

; prt_hex8: print a as two hex digits.
prt_hex8:
        push    af
        rrca
        rrca
        rrca
        rrca
        call    ph_nib
        pop     af
ph_nib:
        and     0fh
        add     a, '0'
        cp      '9' + 1
        jr      c, ph_out
        add     a, 'A' - '9' - 1
ph_out:
        jp      C_CONOUT

; --- format detection ---
        ENDIF
; fmt_detect: classify the FD in drive 0. Reads only;
; never writes. Sets (fmt_kind) and, for FAT, the BPB
; fields. Uses DIRBUF, SECBUF, SECBUF2, CPMDIR.
fmt_detect:
        ; TOSD? record 32 starts with "TOSD"
        ld      de, 32
        ld      hl, SECBUF
        call    sec_read
        jp      c, fd_ioerr
        ld      hl, SECBUF
        call    chk_tosd
        jr      nz, fd_not_tosd
        ld      a, (SECBUF + 4)
        cp      3
        jr      nz, fd_v0chk
        ld      a, (SECBUF + 14)
        and     7
        ld      b, a
        cp      7
        ld      a, 9                    ; FS1 (flags 7)
        jr      z, fd_set
        ld      a, b
        cp      3
        jr      nz, fd_v0chk
        ld      a, 7                    ; FS2 (flags 3)
        jr      fd_set
fd_v0chk:
        ld      de, 40
        ld      hl, SECBUF
        call    sec_read
        jr      c, fd_ioerr
        ld      hl, SECBUF
        ld      de, str_tosf
        ld      b, 4
        call    memcmp4
        ld      a, 1
        jr      nz, fd_set                ; legacy
        ld      a, 2                      ; FS1
        jr      fd_set
fd_not_tosd:
        ; FAT? record 0 = boot sector with a sane BPB
        ld      de, 0
        ld      hl, SECBUF
        call    sec_read
        jr      c, fd_ioerr
        ld      de, 1
        ld      hl, SECBUF2
        call    sec_read
        jr      c, fd_ioerr
        call    bpb_check
        jr      c, fd_not_fat
        ld      a, 3
        jr      fd_set
fd_not_fat:
        ; Hu-BASIC branch (signature interface)
        call    hub_check
        cp      1
        jr      z, fd_hub
        ld      (hub_res), a
        ; CP/M? directory heuristic over records 64..71
        call    cpm_load_dir
        jr      c, fd_ioerr
        call    cpm_heu
        jr      c, fd_not_cpm
        ld      a, 5
        jr      fd_set
fd_not_cpm:
        ; blank (uniform fill) -> unknown; anything
        ; else with no registered signature -> undecided
        call    blank_check
        jr      c, fd_unk
        ld      a, (hub_res)
        or      a
        jr      nz, fd_unk              ; sigs exist, no match
        ld      a, 4
        jr      fd_set
fd_unk:
        xor     a
        jr      fd_set
fd_hub:
        ld      a, 6
fd_set:
        ld      (fmt_kind), a
        or      a                       ; carry clear
        ret
fd_ioerr:
        scf
        ret

; chk_tosd: hl = buffer; z if it starts with "TOSD".
chk_tosd:
        ld      de, str_tosd
        ld      b, 4
        ; fall into memcmp4
; memcmp4: compare b bytes at hl vs de; z = equal.
memcmp4:
        ld      a, (de)
        cp      (hl)
        ret     nz
        inc     hl
        inc     de
        djnz    memcmp4
        ret

str_tosd:       db      "TOSD"
str_tosf:       db      "TOSF"

; bpb_check: SECBUF = boot sector. carry = not a sane
; FAT BPB. On success the fmt_* fields are filled and
; the FAT type (12/16/32) is in (fmt_fattyp).
bpb_check:
        ld      a, (SECBUF)             ; jump opcode
        cp      0ebh
        jr      z, bc_jmp
        cp      0e9h
        jr      nz, bc_badj
bc_jmp:
        jr      bc_jm2
bc_badj:
        jp      bc_bad
bc_jm2:
        ld      hl, (SECBUF + 11)       ; bytes/sector
        ld      a, h
        or      a
        jr      nz, bc_bps_hi
        ld      a, l
        cp      128
        jr      nz, bc_badj
        ld      hl, 128
        jr      bc_bps_ok
bc_bps_hi:
        ld      a, l
        or      a
        jr      nz, bc_badj              ; low byte must be 0
        ld      a, h
        cp      17
        jr      nc, bc_badj              ; at most 4096
        ld      b, a
        dec     a
        and     b
        jr      nz, bc_badj              ; not a power of two
        ld      h, b
        ld      l, 0
bc_bps_ok:
        ld      (fmt_bps), hl
        ld      a, (SECBUF + 13)        ; sectors/cluster
        or      a
        jr      z, bc_badj
        ld      b, a
        dec     a
        and     b
        jr      nz, bc_badj              ; not a power of two
        ld      a, b
        ld      (fmt_spc), a
        ld      hl, (SECBUF + 14)       ; reserved sectors
        ld      a, h
        or      l
        jr      z, bc_badj
        ld      (fmt_res), hl
        ld      a, (SECBUF + 16)        ; number of FATs
        or      a
        jr      z, bc_badj
        cp      5
        jr      nc, bc_badj
        ld      (fmt_nfats), a
        ld      hl, (SECBUF + 17)       ; root entries
        ld      a, h
        and     0f8h
        jr      nz, bc_badj              ; rootent > 2047: no
        ld      a, h
        or      l
        jr      z, bc_badj
        ld      (fmt_rootent), hl
        ld      hl, (SECBUF + 19)       ; total sectors 16
        ld      a, h
        or      l
        jr      nz, bc_tot
        ld      hl, (SECBUF + 32)       ; total sectors 32
        ld      a, h
        or      a
        jr      nz, bc_badj              ; > 64K sectors: no
        ld      hl, (SECBUF + 32)
bc_tot:
        ld      (fmt_total), hl
        ld      a, (SECBUF + 21)        ; media byte
        cp      0f0h
        jp      c, bc_bad
        ld      (fmt_media), a
        ld      hl, (SECBUF + 22)       ; FAT size 16
        ld      a, h
        or      l
        jp      z, bc_bad               ; FAT32 not handled
        ld      (fmt_fatsz), hl
        ; rootsec = res + nfats * fatsz
        ld      de, (fmt_fatsz)
        ld      hl, 0
        ld      a, (fmt_nfats)
bc_mul:
        add     hl, de
        dec     a
        jr      nz, bc_mul
        ld      de, (fmt_res)
        add     hl, de
        ld      (fmt_rootsec), hl
        ; rootsecs = rootent * 32 / bps, must be exact
        ld      hl, (fmt_rootent)
        add     hl, hl
        add     hl, hl
        add     hl, hl
        add     hl, hl
        add     hl, hl                  ; hl = rootent * 32
        ld      de, (fmt_bps)
        call    div16
        ld      de, (dv_rem)
        ld      a, d
        or      e
        jr      nz, bc_bad              ; not divisible
        ld      (fmt_rootsecs), hl
        ; datasec = rootsec + rootsecs
        ld      de, (fmt_rootsec)
        add     hl, de
        ld      (fmt_datasec), hl
        ; nclust = (total - datasec) / spc
        ld      de, (fmt_total)
        ex      de, hl
        or      a
        sbc     hl, de                  ; total - datasec
        jr      c, bc_bad
        ld      a, h
        or      l
        jr      z, bc_bad
        ld      a, (fmt_spc)
        ld      e, a
        ld      d, 0
        call    div16                   ; hl = nclust
        ld      (fmt_nclust), hl
        ; FAT type by cluster count
        ld      de, 4085
        or      a
        sbc     hl, de
        ld      a, 12
        jr      c, bc_typ
        ld      hl, (fmt_nclust)
        ld      de, 65525
        or      a
        sbc     hl, de
        ld      a, 16
        jr      c, bc_typ
        ld      a, 32
bc_typ:
        ld      (fmt_fattyp), a
        xor     a
        ld      (fmt_fat16typed), a
        ld      a, (SECBUF + 38)
        cp      29h
        jr      nz, bc_done
        ld      hl, SECBUF + 54
        ld      de, bc_fat16
        ld      b, 5
bc_typ2:
        ld      a, (de)
        cp      (hl)
        jr      nz, bc_done
        inc     hl
        inc     de
        djnz    bc_typ2
        ld      a, 1
        ld      (fmt_fat16typed), a
bc_done:
        or      a                       ; carry clear
        ret
bc_fat16:
        db      "FAT16"
bc_bad:
        scf
        ret

; div16: hl = hl / de (unsigned 16/16). Quotient in
; hl, remainder in (dv_rem). de is preserved.
div16:
        ld      (dv_div), de
        ld      de, 0                   ; remainder
        ld      a, 16
        ld      (dv_cnt), a
dv16_l:
        add     hl, hl                  ; carry = next bit
        rl      e
        rl      d                       ; remainder <<= 1 + bit
        push    hl
        ld      h, d
        ld      l, e
        or      a
        ld      bc, (dv_div)
        sbc     hl, bc                  ; rem - divisor
        jr      c, dv16_no              ; rem < divisor
        ld      d, h
        ld      e, l                    ; remainder = diff
        pop     hl
        inc     hl                      ; quotient bit = 1
        jr      dv16_nx
dv16_no:
        pop     hl
dv16_nx:
        ld      a, (dv_cnt)
        dec     a
        ld      (dv_cnt), a
        jr      nz, dv16_l
        ld      (dv_rem), de
        ld      de, (dv_div)
        ret

dv_div:         dw      0
dv_rem:         dw      0
dv_cnt:         db      0

; blank_check: carry = the sampled records (record 0
; in SECBUF, record 64 = CPMDIR[0..255]) are one uniform
; fill byte (00/E5/FF/1A) - a blank or erased medium.
blank_check:
        ld      a, (SECBUF)
        ld      hl, SECBUF
        ld      b, 0
bl_lp1:
        cp      (hl)
        jr      nz, bl_no
        inc     hl
        djnz    bl_lp1
        ld      hl, CPMDIR
        ld      b, 0
bl_lp2:
        cp      (hl)
        jr      nz, bl_no
        inc     hl
        djnz    bl_lp2
        ; a is the fill byte: accept the common fills
        cp      0
        jr      z, bl_yes
        cp      0e5h
        jr      z, bl_yes
        cp      0ffh
        jr      z, bl_yes
        cp      1ah
        jr      z, bl_yes
        jr      bl_no
bl_yes:
        scf
        ret
bl_no:
        or      a
        ret

; cpm_heu: validate the cached directory (CPMDIR)
; against the X1-2D DPB. Every entry must be either
; 0xE5 (free) or a plausible file extent: user <= 31,
; name/ext bytes printable with the attribute bit
; masked, EX <= 31, RC <= 128, block pointers <= DSM
; (with zeros only after the blocks the RC needs).
; An all-0xE5 directory passes (empty CP/M disk).
; carry = the heuristic fails.
cpm_heu:
        ld      hl, CPMDIR
        ld      (heu_ptr), hl
        ld      b, CPM_NENT
heu_ent:
        push    bc
        ld      hl, (heu_ptr)
        ld      a, (hl)
        cp      0e5h
        jr      z, heu_next
        cp      32
        jr      nc, heu_bad             ; user number > 31
        inc     hl
        ld      c, 11                   ; name + ext bytes
heu_nm:
        ld      a, (hl)
        and     7fh
        cp      20h
        jr      c, heu_bad
        cp      7fh
        jr      z, heu_bad
        inc     hl
        dec     c
        jr      nz, heu_nm
        ld      a, (hl)                 ; EX
        cp      32
        jr      nc, heu_bad
        inc     hl
        inc     hl                      ; skip S1
        ld      a, (hl)                 ; S2
        cp      32
        jr      nc, heu_bad             ; implausible here
        inc     hl
        ld      a, (hl)                 ; RC
        cp      129
        jr      nc, heu_bad
        ld      (heu_rc), a
        inc     hl                      ; block pointers
        ; needed pointers = ceil(RC*128 / 2048)
        ld      a, (heu_rc)
        add     a, 15
        rrca
        rrca
        rrca
        rrca
        and     0fh                     ; a = needed (0..8)
        ld      c, a
        ld      b, 16
heu_bp:
        ld      a, (hl)
        inc     hl
        ld      d, a
        ld      a, c
        or      a
        jr      z, heu_bz               ; beyond needed
        dec     c
        ld      a, d
        or      a
        jr      z, heu_bad              ; hole in the map
        cp      CPM_DSM + 1
        jr      nc, heu_bad
        jr      heu_bn
heu_bz:
        ld      a, d
        or      a
        jr      nz, heu_bad             ; stray pointer
heu_bn:
        djnz    heu_bp
heu_next:
        ld      hl, (heu_ptr)
        ld      de, 32
        add     hl, de
        ld      (heu_ptr), hl
        pop     bc
        djnz    heu_ent
        or      a
        ret
heu_bad:
        pop     bc
        scf
        ret

heu_ptr:        dw      0
heu_rc:         db      0

; --- name mapping (spec 3.4 / 3.8) ---
; Foreign 8.3 (FNAME8/FEXT3, space padded) <-> TOSD
; NAMEBUF (10 bytes, space padded). Foreign -> TOSD:
; name chars then ext chars, concatenated, truncated
; to 10 bytes (ABCDEFGH.XYZ -> ABCDEFGHXY). TOSD ->
; foreign: split at a well-placed '.', else positional
; (first 8 = name, rest = ext); characters outside the
; foreign-legal set make the name unmappable (carry).

        IF      NOT DEFINED FMT_MINIMAL
; map_to_tosd: FNAME8/FEXT3 -> NAMEBUF.
map_to_tosd:
        ld      hl, NAMEBUF
        ld      b, 10
        ld      a, ' '
mt_pad:
        ld      (hl), a
        inc     hl
        djnz    mt_pad
        ld      de, NAMEBUF
        ld      a, 10
        ld      (mt_left), a
        ld      hl, FNAME8
        ld      b, 8
        call    mt_cp
        ld      hl, FEXT3
        ld      b, 3
mt_cp:
        ld      a, (mt_left)
        or      a
        ret     z                       ; NAMEBUF full
        ld      a, (hl)
        cp      ' '
        ret     z                       ; source exhausted
        call    upcase
        ld      (de), a
        inc     hl
        inc     de
        ld      a, (mt_left)
        dec     a
        ld      (mt_left), a
        djnz    mt_cp
        ret

mt_left:        db      0

; map_from_tosd: NAMEBUF -> FNAME8/FEXT3.
        ENDIF
; carry = unmappable name.
map_from_tosd:
        ; find the token length (to the first space)
        ld      hl, NAMEBUF
        ld      b, 10
        ld      c, 0
mf_len:
        ld      a, (hl)
        cp      ' '
        jr      z, mf_lenok
        inc     hl
        inc     c
        djnz    mf_len
mf_lenok:
        ld      a, c
        ld      (mf_n), a
        or      a
        scf
        ret     z                       ; empty: unmappable
        ; look for '.': position 1..8, with 1..3 chars
        ; after it and nothing else (a second dot or a
        ; trailing dot makes it unmappable).
        ld      hl, NAMEBUF
        ld      b, c
        ld      d, 0                    ; d = dot position
        xor     a
        ld      (mf_dotpos), a
mf_dot:
        ld      a, (hl)
        cp      '.'
        jr      z, mf_dotf
        inc     hl
        inc     d
        djnz    mf_dot
        jr      mf_pos                  ; no dot: positional
mf_dotf:
        ld      a, d
        ld      (mf_dotpos), a
        or      a
        jr      z, mf_bad               ; leading dot
        cp      9
        jr      nc, mf_bad              ; dot past name part
        ld      a, (mf_n)
        sub     d
        dec     a                       ; chars after dot
        jr      z, mf_bad               ; trailing dot
        cp      4
        jr      nc, mf_bad              ; ext too long
        ld      (mf_ext), a
        ld      a, d
        ld      (mf_nam), a
        jr      mf_split
mf_pos:
        ld      a, (mf_n)
        cp      9
        jr      c, mf_pos1
        ld      a, 8
        ld      (mf_nam), a
        ld      a, (mf_n)
        sub     8
        ld      (mf_ext), a
        jr      mf_split
mf_pos1:
        ld      a, (mf_n)
        ld      (mf_nam), a
        xor     a
        ld      (mf_ext), a
mf_split:
        ; fill FNAME8 with spaces, copy (mf_nam) chars
        ld      hl, FNAME8
        ld      b, 11
        ld      a, ' '
mf_fill:
        ld      (hl), a
        inc     hl
        djnz    mf_fill
        ld      hl, NAMEBUF
        ld      de, FNAME8
        ld      a, (mf_nam)
        or      a
        jr      z, mf_extcp
        ld      b, a
        call    mf_cpchk
        ret     c
mf_extcp:
        ld      a, (mf_ext)
        or      a
        ret     z
        ld      b, a
        ; ext source offset: dotpos+1 with a dot, else
        ; the positional cut at (mf_nam)
        ld      a, (mf_dotpos)
        or      a
        jr      z, mf_expos
        inc     a
        jr      mf_exsrc
mf_expos:
        ld      a, (mf_nam)
mf_exsrc:
        ld      e, a
        ld      d, 0
        ld      hl, NAMEBUF
        add     hl, de
        ld      de, FEXT3
        call    mf_cpchk
        ret
mf_bad:
        scf
        ret

; mf_cpchk: copy b chars hl -> de, validating each
; against the foreign-legal set. carry = illegal char.
mf_cpchk:
        ld      a, (hl)
        call    mf_legal
        ret     c
        ld      (de), a
        inc     hl
        inc     de
        djnz    mf_cpchk
        or      a
        ret

; mf_legal: a = char; returns it uppercased, carry if
; not legal in a CP/M / FAT name: printable 0x21..0x7E
; except " * + , / : ; < = > ? [ ] and '.'.
mf_legal:
        cp      21h
        jr      c, mfl_bad
        cp      7fh
        jr      nc, mfl_bad
        push    hl
        push    bc
        ld      hl, mf_illeg
        ld      b, 16
mfl_lp:
        cp      (hl)
        jr      z, mfl_popbad
        inc     hl
        djnz    mfl_lp
        pop     bc
        pop     hl
        call    upcase
        or      a
        ret
mfl_popbad:
        pop     bc
        pop     hl
mfl_bad:
        scf
        ret

mf_illeg:       db      '"*+,/:;<=>?[].'
mf_n:           db      0
mf_nam:         db      0
mf_ext:         db      0
mf_dotpos:      db      0

; parse83: hl = text -> FNAME8/FEXT3 (token ends at
; space, NUL or '/'; one optional '.'). Upper-cases.
; carry = bad name. hl ends past the token.
parse83:
        push    hl
        ld      hl, FNAME8
        ld      b, 11
        ld      a, ' '
p83_fill:
        ld      (hl), a
        inc     hl
        djnz    p83_fill
        pop     hl
        ld      de, FNAME8
        ld      c, 8                    ; name capacity
p83_nm:
        ld      a, (hl)
        or      a
        jr      z, p83_ok
        cp      ' '
        jr      z, p83_ok
        cp      '/'
        jr      z, p83_ok
        cp      '.'
        jr      z, p83_ext
        ld      a, c
        or      a
        jr      z, p83_bad              ; name too long
        ld      a, (hl)
        call    mf_legal
        jr      c, p83_bad
        ld      (de), a
        inc     hl
        inc     de
        dec     c
        jr      p83_nm
p83_ext:
        inc     hl                      ; skip the dot
        ld      de, FEXT3
        ld      c, 3
p83_xl:
        ld      a, (hl)
        or      a
        jr      z, p83_ok
        cp      ' '
        jr      z, p83_ok
        cp      '/'
        jr      z, p83_ok
        cp      '.'
        jr      z, p83_bad              ; second dot
        ld      a, c
        or      a
        jr      z, p83_bad
        ld      a, (hl)
        call    mf_legal
        jr      c, p83_bad
        ld      (de), a
        inc     hl
        inc     de
        dec     c
        jr      p83_xl
p83_ok:
        ; empty name is an error
        ld      a, (FNAME8)
        cp      ' '
        jr      z, p83_bad
        or      a
        ret
p83_bad:
        scf
        ret

        IF      NOT DEFINED FMT_MINIMAL
; prt_83: print the 8.3 name at hl (name 8 bytes then
; ext 3 bytes, the FAT layout; for CP/M entries call
; with hl = entry + 1).
prt_83:
        push    hl
        ld      b, 8
        call    p83_p                   ; trimmed name
        pop     hl
        ld      de, 8
        add     hl, de                  ; hl = ext
        ld      a, (hl)
        cp      ' '
        ret     z
        push    hl
        ld      a, '.'
        call    C_CONOUT
        pop     hl
        ld      b, 3
        jr      p83_p                   ; trimmed ext
p83_p:
        ld      a, (hl)
        cp      ' '
        ret     z
        push    hl
        push    bc
        and     7fh
        call    C_CONOUT
        pop     bc
        pop     hl
        inc     hl
        djnz    p83_p
        ret

; --- CP/M driver (X1-2D DPB) ---
        ENDIF
; The 2 KB directory is cached in CPMDIR; writes go
; through the cache and cpm_save_dir. The allocation
; bitmap CPMBM (152 bits) is rebuilt by cpm_build_bm.

; cpm_load_dir: CPMDIR <- records 64..71.
cpm_load_dir:
        ld      hl, CPMDIR
        ld      (cd_ptr), hl
        ld      de, CPM_DIRREC
        ld      a, CPM_NENT * 32 / 256  ; 8 records
cd_ld_l:
        push    af
        push    de
        ld      hl, (cd_ptr)
        call    sec_read
        jr      c, cd_ld_e
        pop     de
        inc     de
        ld      hl, (cd_ptr)
        ld      bc, 256
        add     hl, bc
        ld      (cd_ptr), hl
        pop     af
        dec     a
        jr      nz, cd_ld_l
        or      a
        ret
cd_ld_e:
        pop     de
        pop     af
        scf
        ret

; cpm_save_dir: CPMDIR -> records 64..71 + flush.
cpm_save_dir:
        ld      hl, CPMDIR
        ld      (cd_ptr), hl
        ld      de, CPM_DIRREC
        ld      a, CPM_NENT * 32 / 256
cd_sv_l:
        push    af
        push    de
        ld      hl, (cd_ptr)
        call    sec_write
        jr      c, cd_ld_e
        pop     de
        inc     de
        ld      hl, (cd_ptr)
        ld      bc, 256
        add     hl, bc
        ld      (cd_ptr), hl
        pop     af
        dec     a
        jr      nz, cd_sv_l
        jp      flush0

cd_ptr:         dw      0

; cpm_build_bm: rebuild CPMBM from CPMDIR; block 0 is
; always allocated (directory). Also (cpm_free) =
; number of free blocks.
cpm_build_bm:
        ld      hl, CPMBM
        ld      b, 20
        xor     a
cb_z:
        ld      (hl), a
        inc     hl
        djnz    cb_z
        ld      a, 80h
        ld      (CPMBM), a              ; block 0
        ld      hl, CPMDIR
        ld      (cd_ptr), hl
        ld      b, CPM_NENT
cb_ent:
        push    bc
        ld      hl, (cd_ptr)
        ld      a, (hl)
        cp      0e5h
        jr      z, cb_nx
        ld      de, 16
        add     hl, de                  ; block pointers
        ld      b, 16
cb_bp:
        ld      a, (hl)
        inc     hl
        or      a
        jr      z, cb_bn
        push    hl
        call    bm_set
        pop     hl
cb_bn:
        djnz    cb_bp
cb_nx:
        ld      hl, (cd_ptr)
        ld      de, 32
        add     hl, de
        ld      (cd_ptr), hl
        pop     bc
        djnz    cb_ent
        ; count free blocks 1..DSM
        ld      hl, 0
        ld      (cpm_free), hl
        ld      a, 1
cb_cnt:
        push    af
        call    bm_test
        jr      nz, cb_used
        ld      hl, (cpm_free)
        inc     hl
        ld      (cpm_free), hl
cb_used:
        pop     af
        inc     a
        cp      CPM_DSM + 1
        jr      c, cb_cnt
        ret

; bm_set: mark block a in CPMBM. bm_test: z = free.
bm_set:
        push    hl
        push    bc
        ld      c, a
        rrca
        rrca
        rrca
        and     1fh                     ; byte index
        ld      hl, CPMBM
        ld      e, a
        ld      d, 0
        add     hl, de
        ld      a, c
        and     07h
        ld      b, a
        ld      a, 80h
        jr      z, bm_s2
bm_s1:
        rrca
        djnz    bm_s1
bm_s2:
        or      (hl)
        ld      (hl), a
        pop     bc
        pop     hl
        ret

bm_test:
        push    hl
        push    bc
        ld      c, a
        rrca
        rrca
        rrca
        and     1fh
        ld      hl, CPMBM
        ld      e, a
        ld      d, 0
        add     hl, de
        ld      a, c
        and     07h
        ld      b, a
        ld      a, 80h
        jr      z, bm_t2
bm_t1:
        rrca
        djnz    bm_t1
bm_t2:
        and     (hl)
        pop     bc
        pop     hl
        ret                             ; z = free

; cpm_alloc: -> a = a free block (marked), or carry.
cpm_alloc:
        ld      a, 1
ca_l:
        push    af
        call    bm_test
        jr      nz, ca_used
        pop     af
        push    af
        call    bm_set
        pop     af
        or      a
        ret
ca_used:
        pop     af
        inc     a
        cp      CPM_DSM + 1
        jr      c, ca_l
        scf
        ret

; cpm_find1: find the first entry of (cpm_user,
; FNAME8/FEXT3). -> hl = entry, or carry.
cpm_find1:
        ld      hl, CPMDIR
        ld      b, CPM_NENT
cf_l:
        push    hl
        push    bc
        ld      a, (hl)
        ld      c, a
        ld      a, (cpm_user)
        cp      c
        jr      nz, cf_no
        inc     hl
        ld      de, FNAME8
        ld      b, 11
cf_cmp:
        ld      a, (de)
        cp      (hl)
        jr      nz, cf_no
        inc     hl
        inc     de
        djnz    cf_cmp
        pop     bc
        pop     hl
        or      a
        ret
cf_no:
        pop     bc
        pop     hl
        ld      de, 32
        add     hl, de
        djnz    cf_l
        scf
        ret

; cpm_ext_list: build CPMEXT (sorted extent pointers)
; for (cpm_user, FNAME8/FEXT3); (cpm_next) = count,
; (cpm_frecs) = total 128 B records. carry = absent.
cpm_ext_list:
        ld      a, 0
        ld      (cpm_next), a
        ld      hl, 0
        ld      (cpm_frecs), hl
        call    cpm_find1
        ret     c
        ; repeatedly pick the smallest unpicked key
        xor     a
        ld      (cpm_havep), a          ; no previous pick
ce_pick:
        ld      hl, CPMDIR
        ld      (cd_ptr), hl
        ld      b, CPM_NENT
        ld      hl, 0
        ld      (cpm_best), hl
        ld      a, 255
        ld      (cpm_bkey), a
        ld      a, 255
        ld      (cpm_bkey2), a
ce_scan:
        push    bc
        ld      hl, (cd_ptr)
        ld      a, (hl)
        ld      c, a
        ld      a, (cpm_user)
        cp      c
        jr      nz, ce_nx
        push    hl
        inc     hl
        ld      de, FNAME8
        ld      b, 11
ce_cmp:
        ld      a, (de)
        cp      (hl)
        jr      nz, ce_cmpn
        inc     hl
        inc     de
        djnz    ce_cmp
        pop     hl                      ; hl = entry
        ; key = (S2 << 5) | (EX & 31): compare with the
        ; previous pick; skip if <= previous
        ld      de, 12
        add     hl, de                  ; hl -> EX
        ld      a, (hl)
        and     1fh
        ld      c, a                    ; c = key low
        inc     hl
        inc     hl                      ; hl -> S2
        ld      a, (hl)
        ld      (ce_s2), a
        ld      a, (cpm_havep)
        or      a
        jr      z, ce_cand              ; first pick: all
        ; full key as (S2, low) pair compare
        ld      a, (cpm_pkey2)
        ld      b, a
        ld      a, (ce_s2)
        cp      b
        jr      c, ce_nx2               ; s2 < prev: used
        jr      nz, ce_cand             ; s2 > prev: cand
        ld      a, c
        ld      b, a
        ld      a, (cpm_pkey)
        cp      b
        jr      nc, ce_nx2              ; low <= prev: used
ce_cand:
        ; candidate if key < best key
        ld      a, (cpm_bkey2)
        ld      b, a
        ld      a, (ce_s2)
        cp      b
        jr      nc, ce_nx2
        jr      nz, ce_take
        ld      a, c
        ld      b, a
        ld      a, (cpm_bkey)
        cp      b
        jr      nc, ce_nx2
ce_take:
        ld      a, (ce_s2)
        ld      (cpm_bkey2), a
        ld      a, c
        ld      (cpm_bkey), a
        ld      hl, (cd_ptr)
        ld      (cpm_best), hl
        jr      ce_nx2
ce_cmpn:
        pop     hl
ce_nx:
        pop     bc
        ld      hl, (cd_ptr)
        ld      de, 32
        add     hl, de
        ld      (cd_ptr), hl
        dec     b
        jr      nz, ce_scan
        jr      ce_got
ce_nx2:
        pop     bc
        ld      hl, (cd_ptr)
        ld      de, 32
        add     hl, de
        ld      (cd_ptr), hl
        dec     b
        jp      nz, ce_scan
ce_got:
        ld      hl, (cpm_best)
        ld      a, h
        or      l
        jr      z, ce_done              ; no more extents
        ; append to CPMEXT, add RC to total
        ld      a, (cpm_bkey)
        ld      (cpm_pkey), a
        ld      a, (cpm_bkey2)
        ld      (cpm_pkey2), a
        ld      a, 1
        ld      (cpm_havep), a
        ld      de, (cpm_best)
        ld      hl, CPMEXT
        ld      a, (cpm_next)
        add     a, a
        ld      c, a
        ld      b, 0
        add     hl, bc
        ld      (hl), e
        inc     hl
        ld      (hl), d
        ld      hl, (cpm_best)
        ld      de, 15
        add     hl, de
        ld      a, (hl)                 ; RC
        ld      e, a
        ld      d, 0
        ld      hl, (cpm_frecs)
        add     hl, de
        ld      (cpm_frecs), hl
        ld      a, (cpm_next)
        inc     a
        ld      (cpm_next), a
        cp      40
        jp      c, ce_pick
ce_done:
        ld      a, (cpm_next)
        or      a
        jr      z, ce_none
        or      a
        ret
ce_none:
        scf
        ret

ce_s2:          db      0

; cpm_read_128: de = 128 B record index in the file
; (cpm_ext_list must have run), hl = 128 B buffer.
; Reads through SECBUF2 (256 B record granularity).
; carry = index out of range / I/O error.
cpm_read_128:
        ld      (cr_idx), de
        ld      (cr_ptr), hl
        ld      hl, 0
        ld      (cr_base), hl           ; records before ext
        ld      hl, CPMEXT
        ld      (cr_ep), hl
        ld      a, (cpm_next)
        or      a
        jr      nz, cr_ext
        jp      cr_bad
cr_ext:
        ld      hl, (cr_ep)
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      (cr_ent), de
        ld      hl, 15
        add     hl, de
        ld      a, (hl)                 ; RC of this extent
        ld      (cr_rc), a
        ld      e, a
        ld      d, 0
        ld      hl, (cr_base)
        add     hl, de                  ; hl = base + RC
        ex      de, hl
        ld      hl, (cr_idx)
        or      a
        sbc     hl, de                  ; idx - (base+RC)
        jr      c, cr_found             ; idx < base+RC
        ld      hl, (cr_base)
        ld      a, (cr_rc)
        ld      e, a
        ld      d, 0
        add     hl, de
        ld      (cr_base), hl
        ld      hl, (cr_ep)
        inc     hl
        inc     hl
        ld      (cr_ep), hl
        jr      cr_ext
cr_found:
        ; offset within extent = idx - base (128 B units)
        ld      hl, (cr_idx)
        ld      de, (cr_base)
        or      a
        sbc     hl, de                  ; records into extent
        ld      (cr_rec), hl
        ld      a, l
        and     0fh
        ld      (cr_r16), a             ; records mod 16
        srl     h
        rr      l
        srl     h
        rr      l
        srl     h
        rr      l
        srl     h
        rr      l                       ; hl = block index
        ld      de, (cr_ent)
        ld      bc, 16
        ex      de, hl
        add     hl, bc                  ; hl = entry + 16
        add     hl, de                  ; hl = &pointer[blk]
        ld      a, (hl)                 ; block number
        or      a
        jr      z, cr_bad
        dec     a
        ld      l, a
        ld      h, 0
        add     hl, hl
        add     hl, hl
        add     hl, hl                  ; (blk-1) * 8
        ld      de, CPM_DATAREC
        add     hl, de
        ld      a, (cr_r16)
        rrca
        and     07h                     ; sector in block
        ld      e, a
        ld      d, 0
        add     hl, de
        ex      de, hl                  ; de = record number
        ld      hl, SECBUF2
        call    sec_read
        jr      c, cr_bad2
        ; copy the right 128 B half
        ld      hl, SECBUF2
        ld      a, (cr_r16)
        and     01h
        jr      z, cr_cp
        ld      de, 128
        add     hl, de
cr_cp:
        ld      de, (cr_ptr)
        ld      bc, 128
        ldir
        or      a
        ret
cr_bad:
        scf
        ret
cr_bad2:
        scf
        ret

cr_idx:         dw      0
cr_base:        dw      0
cr_ep:          dw      0
cr_ptr:         dw      0
cr_ent:         dw      0
cr_rec:         dw      0
cr_blk:         dw      0
cr_srec:        dw      0
cr_rc:          db      0
cr_r16:         db      0

; cpm_create: erase any existing entries of (cpm_user,
; FNAME8/FEXT3) in the cache and reset the write state.
; The bitmap is rebuilt afterwards (erased blocks are
; free again). Directory is NOT saved yet.
cpm_create:
        ld      hl, CPMDIR
        ld      (cd_ptr), hl
        ld      b, CPM_NENT
cc_l:
        push    hl
        push    bc
        ld      a, (hl)
        ld      c, a
        ld      a, (cpm_user)
        cp      c
        jr      nz, cc_nx
        inc     hl
        ld      de, FNAME8
        ld      b, 11
cc_cmp:
        ld      a, (de)
        cp      (hl)
        jr      nz, cc_nx
        inc     hl
        inc     de
        djnz    cc_cmp
        pop     bc
        pop     hl
        ld      (hl), 0e5h              ; erase the entry
        push    hl
        push    bc
cc_nx:
        pop     bc
        pop     hl
        ld      de, 32
        add     hl, de
        djnz    cc_l
        xor     a
        ld      (cpm_w_ent), a
        ld      (cpm_w_ent + 1), a
        ld      (cpm_w_exno), a
        ld      (cpm_w_rc), a
        ld      (cpm_w_blk), a
        ld      (cpm_w_nptr), a
        ld      a, 0
        ld      (cpm_w_boff), a
        ld      (cpm_w_boff + 1), a
        jp      cpm_build_bm

; cpm_new_entry: start a fresh extent entry in the
; cache. -> (cpm_w_ent) set; carry = directory full.
cpm_new_entry:
        ld      hl, CPMDIR
        ld      b, CPM_NENT
cn_l:
        ld      a, (hl)
        cp      0e5h
        jr      z, cn_found
        ld      de, 32
        add     hl, de
        djnz    cn_l
        scf
        ret
cn_found:
        ld      (cpm_w_ent), hl
        push    hl
        ld      b, 32
        xor     a
cn_z:
        ld      (hl), a
        inc     hl
        djnz    cn_z
        pop     hl
        ld      a, (cpm_user)
        ld      (hl), a
        inc     hl
        ld      de, FNAME8
        ld      bc, 11
        ex      de, hl
        ldir
        ex      de, hl                  ; hl = entry + 12
        ld      a, (cpm_w_exno)
        and     1fh
        ld      (hl), a                 ; EX
        inc     hl
        inc     hl                      ; S1 = 0 already
        ld      a, (cpm_w_exno)
        rrca
        rrca
        rrca
        rrca
        rrca
        and     07h
        ld      (hl), a                 ; S2
        ld      a, (cpm_w_exno)
        inc     a
        ld      (cpm_w_exno), a
        xor     a
        ld      (cpm_w_rc), a
        ld      (cpm_w_nptr), a
        or      a
        ret

; cpm_write_128: append the 128 B at hl to the file
; being written (cpm_create or cpm_write_resume first).
; carry = disk full / directory full / I/O error.
cpm_write_128:
        ld      (cw_src), hl
        ld      a, (cpm_w_blk)
        or      a
        jr      nz, cw_have
        ; need a block: need an entry first if the
        ; current one is absent or full (RC = 128)
        ld      hl, (cpm_w_ent)
        ld      a, h
        or      l
        jr      z, cw_new
        ld      a, (cpm_w_rc)
        cp      128
        jr      nz, cw_alloc
cw_new:
        call    cpm_new_entry
        ret     c
cw_alloc:
        call    cpm_alloc
        ret     c
        ld      (cpm_w_blk), a
        ; store the pointer in the entry
        ld      hl, (cpm_w_ent)
        ld      de, 16
        add     hl, de
        ld      a, (cpm_w_nptr)
        ld      e, a
        ld      d, 0
        add     hl, de
        ld      a, (cpm_w_blk)
        ld      (hl), a
        ld      a, (cpm_w_nptr)
        inc     a
        ld      (cpm_w_nptr), a
        ld      hl, 0
        ld      (cpm_w_boff), hl
cw_have:
        ; record = DATAREC + (blk-1)*8 + boff/256
        ld      a, (cpm_w_blk)
        dec     a
        ld      l, a
        ld      h, 0
        add     hl, hl
        add     hl, hl
        add     hl, hl
        ld      de, CPM_DATAREC
        add     hl, de
        ld      de, (cpm_w_boff)
        ld      a, d                    ; boff / 256 = d
        ld      e, a
        ld      d, 0
        add     hl, de
        ld      (cw_rec), hl
        ; read-modify-write through SECBUF2
        ex      de, hl
        ld      hl, SECBUF2
        call    sec_read
        ret     c
        ld      hl, SECBUF2
        ld      a, (cpm_w_boff)
        and     80h                     ; half select
        jr      z, cw_cp
        ld      de, 128
        add     hl, de
cw_cp:
        ex      de, hl
        ld      hl, (cw_src)
        ld      bc, 128
        ldir
        ld      de, (cw_rec)
        ld      hl, SECBUF2
        call    sec_write
        ret     c
        ; advance state
        ld      hl, (cpm_w_boff)
        ld      de, 128
        add     hl, de
        ld      (cpm_w_boff), hl
        ld      a, h
        cp      08h                     ; 2048 reached?
        jr      nz, cw_rc
        xor     a
        ld      (cpm_w_blk), a          ; block full
cw_rc:
        ld      a, (cpm_w_rc)
        inc     a
        ld      (cpm_w_rc), a
        ld      hl, (cpm_w_ent)
        ld      de, 15
        add     hl, de
        ld      (hl), a                 ; entry RC
        or      a
        ret

cw_src:         dw      0
cw_rec:         dw      0

        IF      NOT DEFINED FMT_MINIMAL
; cpm_write_resume: set the write state to append to
; the existing file (cpm_ext_list must have run).
; carry = file absent.
cpm_write_resume:
        ld      a, (cpm_next)
        or      a
        jr      z, crs_bad
        ; last extent = CPMEXT[next - 1]
        dec     a
        add     a, a
        ld      e, a
        ld      d, 0
        ld      hl, CPMEXT
        add     hl, de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      (cpm_w_ent), de
        ld      hl, 15
        add     hl, de
        ld      a, (hl)                 ; RC of last extent
        ld      (cpm_w_rc), a
        ld      a, (cpm_next)
        ld      (cpm_w_exno), a         ; next entry index
        ; pointers used = ceil(RC / 16)
        ld      a, (cpm_w_rc)
        add     a, 15
        rrca
        rrca
        rrca
        rrca
        and     0fh
        ld      (cpm_w_nptr), a
        ; position in the last block: (RC mod 16) * 128
        ld      a, (cpm_w_rc)
        and     0fh
        ld      l, a
        ld      h, 0
        add     hl, hl
        add     hl, hl
        add     hl, hl
        add     hl, hl
        add     hl, hl
        add     hl, hl
        add     hl, hl                  ; * 128
        ld      (cpm_w_boff), hl
        ld      a, h
        or      l
        jr      z, crs_nb               ; block boundary
        ; current block = pointer[nptr - 1]
        ld      hl, (cpm_w_ent)
        ld      de, 16
        add     hl, de
        ld      a, (cpm_w_nptr)
        dec     a
        ld      e, a
        ld      d, 0
        add     hl, de
        ld      a, (hl)
        ld      (cpm_w_blk), a
        or      a
        ret
crs_nb:
        xor     a
        ld      (cpm_w_blk), a          ; allocate on write
        ret
crs_bad:
        scf
        ret

        ENDIF
; cpm_close: finish a write: an empty file still gets
; its (RC = 0) entry; then save the directory + flush.
cpm_close:
        ld      hl, (cpm_w_ent)
        ld      a, h
        or      l
        jr      nz, ccl_save
        call    cpm_new_entry
        ret     c
ccl_save:
        jp      cpm_save_dir

; --- FAT driver ---
; Works on the BPB captured by fmt_detect. Only the
; 256 B/sector geometry is driven (the TapeOS medium);
; other geometries are reported by detection and
; refused here. The FAT (<= 4 sectors) is cached in
; FATBUF; fat_flush writes both FAT copies.

; fat_begin: load FAT #0 into FATBUF. carry = the
; format cannot be driven (bps != 256, FAT too big,
; total beyond the medium).
fat_begin:
        ; FAT16-typed volumes belong to FATMOD (spec
        ; 3.7.3 ID 3); this driver is FAT12-only and must
        ; never drive them (the cluster count of a
        ; TOSFAT16 volume is in the FAT12 range, so the
        ; EBPB type string is the discriminator;
        ; bpb_check records it in fmt_fat16typed).
        ld      a, (fmt_fat16typed)
        or      a
        jr      nz, fb_bad
        ld      hl, (fmt_bps)
        ld      de, 256
        or      a
        sbc     hl, de
        jr      nz, fb_bad
        ld      hl, (fmt_fatsz)
        ld      a, h
        or      a
        jr      nz, fb_bad
        ld      a, l
        cp      5
        jr      nc, fb_bad              ; FAT > 4 sectors
        ld      hl, (fmt_total)
        ld      de, 1281
        or      a
        sbc     hl, de
        jr      nc, fb_bad              ; beyond the medium
        ; clear FATBUF, load fatsz records from fmt_res
        ld      hl, FATBUF
        ld      bc, 1024
fb_cl:
        ld      (hl), 0
        inc     hl
        dec     bc
        ld      a, b
        or      c
        jr      nz, fb_cl
        ld      de, (fmt_res)
        ld      hl, FATBUF
        ld      (cd_ptr), hl
        ld      a, (fmt_fatsz)
fb_ld:
        push    af
        push    de
        ld      hl, (cd_ptr)
        call    sec_read
        jr      c, fb_e
        pop     de
        inc     de
        ld      hl, (cd_ptr)
        ld      bc, 256
        add     hl, bc
        ld      (cd_ptr), hl
        pop     af
        dec     a
        jr      nz, fb_ld
        or      a
        ret
fb_e:
        pop     de
        pop     af
fb_bad:
        scf
        ret

; clus_sec: hl = cluster -> hl = its first record.
clus_sec:
        dec     hl
        dec     hl                      ; hl = cluster - 2
        ld      a, (fmt_spc)
cs_l:
        cp      1
        jr      z, cs_d
        srl     a                       ; spc is a power of
        add     hl, hl                  ; two: multiply by
        jr      cs_l                    ; shifting
cs_d:
        ld      de, (fmt_datasec)
        add     hl, de
        ret

; fat_get: hl = cluster -> hl = its FAT12 value.
fat_get:
        ld      (fg_c), hl
        ld      e, l
        ld      d, h
        srl     h
        rr      l                       ; hl = c / 2
        add     hl, de                  ; hl = c + c/2
        ld      de, FATBUF
        add     hl, de                  ; hl = &pair
        ld      e, (hl)
        inc     hl
        ld      d, (hl)                 ; de = pair
        ld      a, (fg_c)
        and     01h
        jr      nz, fg_odd
        ld      a, d
        and     0fh
        ld      h, a
        ld      l, e
        ret
fg_odd:
        ; value = pair >> 4
        ld      a, e
        rrca
        rrca
        rrca
        rrca
        and     0fh                     ; a = low byte >> 4
        ld      l, a
        ld      a, d
        add     a, a
        add     a, a
        add     a, a
        add     a, a                    ; a = high byte << 4
        or      l
        ld      l, a                    ; l = value low
        ld      a, d
        rrca
        rrca
        rrca
        rrca
        and     0fh                     ; a = high byte >> 4
        ld      h, a
        ret

fg_c:           dw      0

; fat_set: hl = cluster, de = value (12-bit).
fat_set:
        ld      (fg_c), hl
        ld      (fs_v), de
        ld      e, l
        ld      d, h
        srl     h
        rr      l
        add     hl, de
        ld      de, FATBUF
        add     hl, de
        ld      (fs_p), hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)                 ; de = old pair
        ld      a, (fg_c)
        and     01h
        jr      nz, fs_odd
        ; even: pair = (old & 0xF000) | value
        ld      a, d
        and     0f0h
        ld      d, a
        ld      hl, (fs_v)
        ld      a, h
        and     0fh
        or      d
        ld      d, a
        ld      e, l
        jr      fs_st
fs_odd:
        ; odd: pair = (old & 0x000F) | (value << 4)
        ld      a, e
        and     0fh
        ld      e, a
        ld      hl, (fs_v)
        add     hl, hl
        add     hl, hl
        add     hl, hl
        add     hl, hl                  ; value << 4
        ld      d, h                    ; high byte replaced
        ld      a, l
        or      e
        ld      e, a
fs_st:
        ld      hl, (fs_p)
        ld      (hl), e
        inc     hl
        ld      (hl), d
        ret

fs_v:           dw      0
fs_p:           dw      0

; fat_flush: write FATBUF to every FAT copy + flush.
fat_flush:
        ld      a, (fmt_nfats)
        ld      (ff_n), a
        ld      de, (fmt_res)
        ld      (ff_sec), de
ffl_lp:
        ld      hl, FATBUF
        ld      (cd_ptr), hl
        ld      a, (fmt_fatsz)
        ld      de, (ff_sec)
ff_wr:
        push    af
        push    de
        ld      hl, (cd_ptr)
        call    sec_write
        jr      c, ff_e
        pop     de
        inc     de
        ld      hl, (cd_ptr)
        ld      bc, 256
        add     hl, bc
        ld      (cd_ptr), hl
        pop     af
        dec     a
        jr      nz, ff_wr
        ld      hl, (ff_sec)
        ld      de, (fmt_fatsz)
        add     hl, de
        ld      (ff_sec), hl
        ld      a, (ff_n)
        dec     a
        ld      (ff_n), a
        jr      nz, ffl_lp
        jp      flush0
ff_e:
        pop     de
        pop     af
        scf
        ret

ff_n:           db      0
ff_sec:         dw      0

; fat_alloc: -> hl = a fresh cluster (marked 0xFFF in
; FATBUF), or carry when the disk is full.
fat_alloc:
        ld      hl, 2
        ld      (fa_c), hl
fa_l:
        ld      hl, (fa_c)
        push    hl
        call    fat_get
        ld      a, h
        or      l
        pop     hl
        jr      z, fa_found
        ld      hl, (fa_c)
        inc     hl
        ld      (fa_c), hl
        ld      de, (fmt_nclust)
        inc     de
        inc     de                      ; max cluster + 1
        or      a
        sbc     hl, de
        jr      c, fa_l
        scf
        ret
fa_found:
        ld      hl, (fa_c)
        push    hl
        ld      de, 0fffh
        call    fat_set
        pop     hl
        or      a
        ret

fa_c:           dw      0

; fat_free_chain: hl = first cluster; zero its chain
; in FATBUF.
fat_free_chain:
        ld      a, h
        or      l
        ret     z
        ld      (fa_c), hl
ffc_l:
        ld      hl, (fa_c)
        ld      de, 2
        or      a
        sbc     hl, de
        ret     c                       ; below 2: done
        ld      hl, (fa_c)
        push    hl
        call    fat_get
        ld      (fa_c), hl              ; next
        pop     hl
        ld      de, 0
        call    fat_set
        ld      hl, (fa_c)
        ld      de, 0ff8h
        or      a
        sbc     hl, de
        jr      c, ffc_l
        ret

; --- directory iteration ---
; (d_mode) 0 = root, 1 = subdirectory chain. (d_sec)
; is the current sector, (d_off) the slot index 0..7,
; (d_end) set at the end. SECBUF holds (d_sec).

dir_open_root:
        xor     a
        ld      (d_mode), a
        ld      hl, 0
        ld      (pd_clus), hl
        ld      hl, (fmt_rootsec)
        ld      (d_sec), hl
        jr      dir_load

dir_open_clus:
        ld      a, 1
        ld      (d_mode), a
        ld      (pd_clus), hl
        ld      (d_clus), hl
        xor     a
        ld      (d_sidx), a
        call    clus_sec
        ld      (d_sec), hl
        jr      dir_load

dir_load:
        xor     a
        ld      (d_off), a
        ld      (d_end), a
        ld      de, (d_sec)
        ld      hl, SECBUF
        jp      sec_read

; dir_slot: -> hl = the current slot in SECBUF, or
; carry at the end.
dir_slot:
        ld      a, (d_end)
        or      a
        jr      nz, ds_end
        ld      a, (d_off)
        add     a, a
        add     a, a
        add     a, a
        add     a, a
        add     a, a                    ; * 32
        ld      e, a
        ld      d, 0
        ld      hl, SECBUF
        add     hl, de
        or      a
        ret
ds_end:
        scf
        ret

; dir_adv: move to the next slot (loads the next
; sector when needed). Sets (d_end) at the end.
dir_adv:
        ld      a, (d_off)
        inc     a
        ld      (d_off), a
        cp      8
        jr      nc, da_advsec           ; sector full:
                                        ; advance
        or      a                       ; same sector:
        ret                             ; carry clear
da_advsec:
        xor     a
        ld      (d_off), a
        ld      a, (d_mode)
        or      a
        jr      nz, da_sub
        ld      hl, (d_sec)
        inc     hl
        ld      (d_sec), hl
        ld      de, (fmt_rootsec)
        ld      de, (fmt_rootsecs)
        ld      hl, (fmt_rootsec)
        add     hl, de                  ; end sector
        ex      de, hl
        ld      hl, (d_sec)
        or      a
        sbc     hl, de
        jr      nc, da_end
        jr      dir_load_sec
da_sub:
        ld      a, (d_sidx)
        inc     a
        ld      (d_sidx), a
        ld      e, a
        ld      a, (fmt_spc)
        cp      e
        jr      nz, da_ssec
        ; next cluster
        ld      hl, (d_clus)
        call    fat_get
        ld      de, 0ff8h
        or      a
        sbc     hl, de
        jr      nc, da_end
        add     hl, de
        ld      (d_clus), hl
        xor     a
        ld      (d_sidx), a
        call    clus_sec
        ld      (d_sec), hl
        jr      dir_load_sec
da_ssec:
        ld      hl, (d_sec)
        inc     hl
        ld      (d_sec), hl
dir_load_sec:
        ld      de, (d_sec)
        ld      hl, SECBUF
        jp      sec_read
da_end:
        ld      a, 1
        ld      (d_end), a
        or      a
        ret

; dir_save_sec: write SECBUF back to (d_sec).
dir_save_sec:
        ld      de, (d_sec)
        ld      hl, SECBUF
        jp      sec_write

; dir_next: cooked iteration - skip deleted, LFN and
; volume-label slots; stop at the 0x00 terminator.
; -> hl = entry in SECBUF; carry = no more entries.
dir_next:
        call    dir_slot
        ret     c
        ld      a, (hl)
        or      a
        jr      z, dn_end               ; terminator
        cp      0e5h
        jr      z, dn_skip
        ld      de, 11
        add     hl, de
        ld      a, (hl)
        cp      0fh                     ; LFN
        jr      z, dn_skip
        and     08h                     ; volume label
        jr      nz, dn_skip
        call    dir_slot                ; hl = entry again
        or      a
        ret
dn_skip:
        call    dir_adv
        ret     c
        jr      dir_next
dn_end:
        scf
        ret

d_mode:         db      0
d_clus:         dw      0
d_sec:          dw      0
d_sidx:         db      0
d_off:          db      0
d_end:          db      0

; --- FAT paths, create, read, write ---

; find_in_dir: FNAME8/FEXT3 vs the open directory
; (cooked scan). -> hl = entry in SECBUF, (f_esec) /
; (f_eoff) set; carry = not found.
find_in_dir:
        call    dir_next
        ret     c
        push    hl
        ld      de, FNAME8
        ld      b, 11
fid_cmp:
        ld      a, (de)
        cp      (hl)
        jr      nz, fid_no
        inc     hl
        inc     de
        djnz    fid_cmp
        pop     hl
        ld      de, (d_sec)
        ld      (f_esec), de
        ld      a, (d_off)
        add     a, a
        add     a, a
        add     a, a
        add     a, a
        add     a, a
        ld      e, a
        ld      d, 0
        ld      (f_eoff), de
        or      a
        ret
fid_no:
        pop     hl
        call    dir_adv
        ret     c
        jr      find_in_dir

; fat_walk_dirs: hl = directory path text ('/'-split,
; NUL-terminated, may be empty for root). Opens the
; named directory. carry = a component is missing or
; not a directory.
fat_walk_dirs:
        push    hl                      ; dir_open_root
        call    dir_open_root         ; clobbers hl
        pop     hl
        ret     c
        ld      a, (hl)
        or      a
        ret     z                       ; root itself
fwd_l:
        call    parse83                 ; -> FNAME8/FEXT3
        ret     c
        push    hl                      ; rest of the path
        call    find_in_dir
        jr      c, fwd_e
        ld      de, 11
        add     hl, de
        ld      a, (hl)
        and     10h
        jr      z, fwd_e                ; not a directory
        ld      de, 26 - 11
        add     hl, de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ex      de, hl                  ; hl = cluster
        call    dir_open_clus
        jr      c, fwd_e
        pop     hl
        ld      a, (hl)
        or      a
        ret     z                       ; path exhausted
        cp      '/'
        ret     nz                      ; (parse83 stops
        inc     hl                      ;  at '/' or NUL)
        jr      fwd_l
fwd_e:
        pop     hl
        scf
        ret

; fat_parent_of: hl = full path. Copies it to
; PATHBUF, opens the parent directory, and parses
; the final component into FNAME8/FEXT3.
; carry = bad path / parent missing.
fat_parent_of:
        ld      de, PATHBUF
        ld      b, 63
fpo_cp:
        ld      a, (hl)
        ld      (de), a
        or      a
        jr      z, fpo_cpd
        inc     hl
        inc     de
        djnz    fpo_cp
        xor     a
        ld      (de), a
fpo_cpd:
        ; find the last '/'
        ld      hl, PATHBUF
        ld      de, 0                   ; last slash ptr
fpo_sl:
        ld      a, (hl)
        or      a
        jr      z, fpo_sd
        cp      '/'
        jr      nz, fpo_sn
        ld      d, h
        ld      e, l
fpo_sn:
        inc     hl
        jr      fpo_sl
fpo_sd:
        ld      a, d
        or      e
        jr      z, fpo_root             ; no slash: root
        ex      de, hl                  ; hl = last slash
        ld      (hl), 0                 ; parent | final
        inc     hl
        ld      (fpo_fin), hl
        ld      hl, PATHBUF
        call    fat_walk_dirs
        ret     c
        ld      hl, (fpo_fin)
        jp      parse83
fpo_root:
        call    dir_open_root
        ret     c
        ld      hl, PATHBUF
        jp      parse83

fpo_fin:        dw      0

; fat_find_path: hl = full path -> the entry copied
; to FENTBUF, (f_esec)/(f_eoff) set. carry = absent.
fat_find_path:
        call    fat_parent_of
        ret     c
        call    find_in_dir
        ret     c
        ld      de, FENTBUF
        ld      bc, 32
        ldir
        or      a
        ret

; fat_create_path: hl = full path. Prepares a write:
; an existing file of the same name is truncated
; (chain freed, slot kept, entry zeroed on disk);
; otherwise the first free slot is claimed (the entry
; itself is written by fat_close). Write state reset.
; carry = error (directory in the way, dir full...).
fat_create_path:
        call    fat_parent_of
        ret     c
        ; pass 1: existing entry?
        call    dir_load_sec0
        jr      fc_scan
fc_restart:
        call    dir_open_again
fc_scan:
        call    dir_slot
        jr      c, fc_free
        ld      a, (hl)
        or      a
        jr      z, fc_term              ; terminator slot
        cp      0e5h
        jr      z, fc_del               ; deleted slot
        jr      fc_live
fc_term:
        ld      a, (fc_pass2)
        or      a
        jr      nz, fc_claim            ; pass 2: claim it
        jr      fc_free                 ; pass 1: absent
fc_del:
        ld      a, (fc_pass2)
        or      a
        jr      nz, fc_claim            ; pass 2: claim it
        jr      fc_sadv                 ; pass 1: skip
fc_live:
        push    hl
        ld      de, 11
        add     hl, de
        ld      a, (hl)
        cp      0fh
        pop     hl
        jr      z, fc_sadv              ; LFN: not a match
        push    hl
        ld      de, FNAME8
        ld      b, 11
fc_cmp:
        ld      a, (de)
        cp      (hl)
        jr      nz, fc_cmpn
        inc     hl
        inc     de
        djnz    fc_cmp
        pop     hl                      ; hl = the entry
        ld      de, 11
        add     hl, de
        ld      a, (hl)
        and     10h
        jr      nz, fc_dirbad           ; a directory
        ld      de, 26 - 11
        add     hl, de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ex      de, hl                  ; old first cluster
        push    hl
        call    fat_free_chain
        pop     hl
        ; zero cluster + size in the on-disk entry
        call    dir_slot
        ld      de, 26
        add     hl, de
        ld      b, 6
fc_z:
        ld      (hl), 0
        inc     hl
        djnz    fc_z
        call    dir_save_sec
        ret     c
        jr      fc_claim
fc_cmpn:
        pop     hl
fc_sadv:
        call    dir_adv
        jr      nc, fc_scan
fc_free:
        ; pass 2: first free slot (restart the scan)
        ld      a, (fc_pass2)
        or      a
        jr      nz, fc_full
        ld      a, 1
        ld      (fc_pass2), a
        jr      fc_restart
fc_claim:
        ld      de, (d_sec)
        ld      (fw_esec), de
        ld      a, (d_off)
        add     a, a
        add     a, a
        add     a, a
        add     a, a
        add     a, a
        ld      e, a
        ld      d, 0
        ld      (fw_eoff), de
        jr      fc_state
fc_dirbad:
        scf
        ret
fc_full:
        scf
        ret
fc_state:
        xor     a
        ld      (fc_pass2), a
        ld      hl, 0
        ld      (fw_first), hl
        ld      (fw_last), hl
        ld      (fw_clus), hl
        ld      (fw_size), hl
        ld      (fw_size + 2), hl
        ld      a, (fmt_spc)
        ld      h, a
        ld      l, 0                    ; csize = spc * 256
        ld      (fw_csize), hl
        ld      (fw_coff), hl           ; force allocation
        ld      hl, FNAME8
        ld      de, fw_name
        ld      bc, 11
        ldir
        or      a
        ret

fc_pass2:       db      0

; dir_load_sec0 / dir_open_again: restart the current
; directory scan from its first sector. For the root
; that is dir_open_root; for a subdirectory the chain
; head is in (fc_dirclus), saved by fat_create_path's
; caller-visible state... the parent dir was opened by
; fat_parent_of; its first cluster is kept in
; (pd_clus) by dir_open_clus (root: 0).
dir_load_sec0:
        ret                             ; scan already at
                                        ; the start (pass 1
                                        ; follows the open)
dir_open_again:
        ld      hl, (pd_clus)
        ld      a, h
        or      l
        jp      z, dir_open_root
        jp      dir_open_clus

; fat_write_rec: hl = buffer, bc = valid bytes.
; Appends one 256 B sector (the caller pads the tail
; of the final sector). carry = full / I/O error.
fat_write_rec:
        ld      (fw_buf), hl
        ld      hl, (fw_coff)
        ld      de, (fw_csize)
        or      a
        sbc     hl, de
        jr      nz, fw_wr
        ; allocate a new cluster
        call    fat_alloc
        ret     c
        ld      (fw_clus), hl
        ld      de, (fw_first)
        ld      a, d
        or      e
        jr      z, fw_first1
        ld      hl, (fw_last)
        ex      de, hl
        ld      hl, (fw_clus)
        ex      de, hl                  ; hl = last, de = new
        call    fat_set
        jr      fw_link
fw_first1:
        ld      hl, (fw_clus)
        ld      (fw_first), hl
fw_link:
        ld      hl, (fw_clus)
        ld      (fw_last), hl
        ld      hl, 0
        ld      (fw_coff), hl
fw_wr:
        ld      hl, (fw_clus)
        call    clus_sec
        ld      a, (fw_coff + 1)        ; coff / 256
        ld      e, a
        ld      d, 0
        add     hl, de
        ex      de, hl                  ; de = record
        ld      hl, (fw_buf)
        call    sec_write
        ret     c
        ld      hl, (fw_coff)
        ld      de, 256
        add     hl, de
        ld      (fw_coff), hl
        ; fw_size += bc
        ld      hl, (fw_size)
        add     hl, bc
        ld      (fw_size), hl
        ld      hl, (fw_size + 2)
        ld      de, 0
        adc     hl, de
        ld      (fw_size + 2), hl
        or      a
        ret

fw_buf:         dw      0

; fat_close: write the entry (name, attr, timestamps,
; first cluster, size) at (fw_esec)/(fw_eoff), then
; flush the FATs. carry = I/O error.
fat_close:
        ld      de, (fw_esec)
        ld      hl, SECBUF
        call    sec_read
        ret     c
        ld      hl, SECBUF
        ld      de, (fw_eoff)
        add     hl, de
        ld      (fcl_ent), hl
        ld      de, fw_name
        ex      de, hl
        ld      bc, 11
        ldir                            ; name -> entry+0
        ld      hl, (fcl_ent)
        ld      de, 11
        add     hl, de
        ld      (hl), 20h               ; attr: archive
        inc     hl
        ld      b, 14                   ; +12..+25 zero
fcl_z:
        ld      (hl), 0
        inc     hl
        djnz    fcl_z
        call    fat_dostime             ; de = time,
                                        ; hl = date
        ld      (fcl_date), hl
        ld      h, d
        ld      l, e
        ld      (fcl_time), hl
        ld      hl, (fcl_ent)
        ld      de, 14
        add     hl, de
        ld      de, (fcl_time)
        ld      (hl), e
        inc     hl
        ld      (hl), d                 ; +14 create time
        inc     hl
        ld      de, (fcl_date)
        ld      (hl), e
        inc     hl
        ld      (hl), d                 ; +16 create date
        inc     hl
        ld      (hl), e
        inc     hl
        ld      (hl), d                 ; +18 access date
        inc     hl                      ; +20 (EA index)
        inc     hl                      ; +21
        inc     hl                      ; -> +22
        ld      de, (fcl_time)
        ld      (hl), e
        inc     hl
        ld      (hl), d                 ; +22 write time
        inc     hl
        ld      de, (fcl_date)
        ld      (hl), e
        inc     hl
        ld      (hl), d                 ; +24 write date
        inc     hl
        ld      de, (fw_first)
        ld      (hl), e
        inc     hl
        ld      (hl), d                 ; +26 first cluster
        inc     hl
        ld      de, (fw_size)
        ld      (hl), e
        inc     hl
        ld      (hl), d                 ; +28 size low
        inc     hl
        ld      de, (fw_size + 2)
        ld      (hl), e
        inc     hl
        ld      (hl), d                 ; +30 size high
        ld      de, (fw_esec)
        ld      hl, SECBUF
        call    sec_write
        ret     c
        jp      fat_flush

fcl_ent:        dw      0
fcl_time:       dw      0
fcl_date:       dw      0

; fat_dostime: -> de = DOS time, hl = DOS date from
; RTGET; on clock error de = 0, hl = 0x21 (1980-01-01).
fat_dostime:
        ld      hl, RTBUF
        call    C_RTGET
        jr      c, fdt_def
        ld      a, (RTBUF)              ; year (2-digit)
        cp      80
        jr      nc, fdt_y                 ; 1980..1999
        add     a, 20                     ; 2000..2079
        jr      fdt_y2
fdt_y:
        sub     80
fdt_y2:
        ld      (fdt_yr), a
        ; date = (yr << 9) | (month << 5) | day
        ld      a, (RTBUF + 1)
        add     a, a
        add     a, a
        add     a, a
        add     a, a
        add     a, a
        ld      e, a
        ld      a, (RTBUF + 2)
        or      e
        ld      e, a
        ld      a, (fdt_yr)
        add     a, a
        ld      d, a                    ; yr << 1
        ld      a, (RTBUF + 1)
        rrca
        rrca
        rrca
        and     01h                     ; month >> 3
        or      d
        ld      d, a                    ; date high byte
        ld      h, d
        ld      l, e
        push    hl
        ; time = (hour << 11) | (min << 5) | (sec >> 1)
        ld      a, (RTBUF + 3)
        add     a, a
        add     a, a
        add     a, a
        ld      d, a                    ; hour << 3 (hi)
        ld      a, (RTBUF + 4)
        add     a, a
        add     a, a
        add     a, a
        add     a, a
        add     a, a
        ld      e, a
        ld      a, (RTBUF + 4)
        rrca
        rrca
        rrca
        and     07h
        or      d
        ld      d, a                    ; time high
        ld      a, (RTBUF + 5)
        rrca
        and     1fh
        or      e
        ld      e, a                    ; time low
        pop     hl
        ret
fdt_def:
        ld      de, 0
        ld      hl, 21h
        ret

fdt_yr:         db      0

; fat_open_read: hl = full path. Sets the read state
; from FENTBUF. carry = absent / a directory.
fat_open_read:
        call    fat_find_path
        ret     c
        ld      a, (FENTBUF + 11)
        and     10h
        jr      nz, fr_dir
        ld      hl, (FENTBUF + 26)
        ld      (fr_first), hl
        ld      (fr_clus), hl
        ld      hl, (FENTBUF + 28)
        ld      (fr_left), hl
        ld      hl, (FENTBUF + 30)
        ld      (fr_left + 2), hl
        ld      hl, 0
        ld      (fr_coff), hl
        ld      a, (fmt_spc)
        ld      h, a
        ld      l, 0
        ld      (fr_csize), hl
        ; empty file: no cluster needed
        ld      hl, (fr_left)
        ld      a, h
        or      l
        ret     nz
        ld      hl, (fr_left + 2)
        ld      a, h
        or      l
        ret     nz
        ld      hl, 0
        ld      (fr_clus), hl
        ret
fr_dir:
        scf
        ret

; fat_read_rec: hl = buffer -> bc = bytes read (the
; final partial sector is short). carry = EOF / error.
fat_read_rec:
        ld      (fr_buf), hl
        ld      hl, (fr_left)
        ld      a, h
        or      l
        jr      nz, fr_go
        ld      hl, (fr_left + 2)
        ld      a, h
        or      l
        jr      z, fr_eof
fr_go:
        ld      hl, (fr_clus)
        ld      a, h
        or      l
        jr      z, fr_err               ; no cluster
        ld      de, 0ff8h
        or      a
        sbc     hl, de
        jr      nc, fr_err              ; chain ended early
        ld      hl, (fr_clus)
        call    clus_sec
        ld      a, (fr_coff + 1)
        ld      e, a
        ld      d, 0
        add     hl, de
        ex      de, hl                  ; de = record
        ld      hl, (fr_buf)
        call    sec_read
        jr      c, fr_err
        ; bc = min(256, fr_left)
        ld      bc, 256
        ld      hl, (fr_left + 2)
        ld      a, h
        or      l
        jr      nz, fr_sub              ; > 64 KB left
        ld      hl, (fr_left)
        ld      de, 257
        or      a
        sbc     hl, de
        jr      nc, fr_sub              ; > 256 left
        ld      hl, (fr_left)
        ld      b, h
        ld      c, l                    ; bc = fr_left
fr_sub:
        ; fr_left -= bc
        ld      hl, (fr_left)
        or      a
        sbc     hl, bc
        ld      (fr_left), hl
        ld      hl, (fr_left + 2)
        ld      de, 0
        sbc     hl, de
        ld      (fr_left + 2), hl
        ; advance within / across clusters
        ld      hl, (fr_coff)
        ld      de, 256
        add     hl, de
        ld      (fr_coff), hl
        ld      de, (fr_csize)
        or      a
        sbc     hl, de
        jr      nz, fr_incl             ; still in cluster
        ld      hl, (fr_clus)
        call    fat_get
        ld      (fr_clus), hl
        ld      hl, 0
        ld      (fr_coff), hl
        or      a
        ret
fr_incl:
        or      a
        ret
fr_eof:
        scf
        ret
fr_err:
        scf
        ret

fr_buf:         dw      0

; --- TOSD streaming (on fs1prog.inc) ---
; Programs that never stream TOSD files (FDIR /
; FNEW / REN: foreign list, format, rename) define
; FMT_NO_TSD to drop this whole section.
        IF      NOT DEFINED FMT_NO_TSD
; Legacy / FS1 ver.0 volumes use the embedded fs1prog
; layer.  FS1 ver.1 volumes (spec 3.7.2) are handled
; at the root only, through the FS2 services
; (FIND / ALLOC / COMMIT, RST 08H 53h-55h, FSMPB at
; 0E9C0h): the 10-char NAMEBUF name is widened to a
; 16-char root name, data records are streamed
; directly, and a write is ALLOC (no-reuse) ..
; COMMIT, so an aborted copy leaves the old file
; untouched and the reservation reclaimable by
; REBUILD.  This ver.1 path is excluded under
; FMT_MINIMAL (CFIO has its own hierarchical ver.1
; path and its seat is full), so CFIO is unchanged.
; fs_read2 / fs_write2: de = record, hl = buffer, the
; drive taken from (fs_drv).
fs_read2:
        ld      a, (fs_drv)
        or      a
        jp      z, C_DREAD
        IF      DEFINED FMT_HDIO
        cp      3
        ld      a, 1
        jr      nc, fs_xio              ; HD0:/LO0:
        ENDIF
        jp      C_RREAD

fs_write2:
        ld      a, (fs_drv)
        or      a
        jp      z, C_DWRITE
        IF      DEFINED FMT_HDIO
        cp      3
        ld      a, 2
        jr      nc, fs_xio
        ENDIF
        jp      C_RWRITE
        IF      DEFINED FMT_HDIO
fs_xio:
        ld      b, a                    ; rw (pop af would
        ld      a, (fs_drv)              ; restore flags)
        cp      4
        ld      a, b
        jp      z, lo_rec_io
        jp      hd_rec_io
        ENDIF

; tsd_read_open: NAMEBUF + (fs_drv) set by the caller.
; -> (t_start)/(t_size)/(tsd_load) loaded, position 0.
; carry = error / not TOSD / file absent.
tsd_read_open:
        call    fs_begin
        ret     c
        IF      NOT DEFINED FMT_MINIMAL
        xor     a
        ld      (tsd_v1), a
        call    fs_is_ver1              ; carry = ver.1
        jp      c, tsd_v1_read
        ENDIF
        call    find_entry
        ret     c
        ld      de, 10
        add     hl, de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        inc     hl
        ld      (t_start), de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        inc     hl
        ld      (t_size), de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      (tsd_load), de
        ld      hl, (t_start)
        ld      (t_rec), hl
        ld      hl, (t_size)
        ld      (t_left), hl
        or      a
        ret

        IF      NOT DEFINED FMT_MINIMAL
; tsd_v1_pb: FSMPB <- cleared, drive, root directory,
; NAMEBUF widened to a 16-char space-padded name.
tsd_v1_pb:
        ld      hl, 0e9c0h
        ld      b, 64
        xor     a
tvp_clr:
        ld      (hl), a
        inc     hl
        djnz    tvp_clr
        ld      a, (fs_drv)
        ld      (0e9c0h), a
        ld      hl, NAMEBUF
        ld      de, 0e9c2h
        ld      bc, 10
        ldir
        ld      b, 6
        ld      a, ' '
tvp_pad:
        ld      (de), a
        inc     de
        djnz    tvp_pad
        ret

; tsd_v1_read: FS2_FIND the root name; reject
; directories and start/size beyond the 16-bit
; streaming contract.  Sets the same cells as the
; ver.0 path.
tsd_v1_read:
        ld      a, 1
        ld      (tsd_v1), a
        call    tsd_v1_pb
        rst     008h
        db      053h                    ; FS2_FIND
        ret     c
        ld      a, (0e9c0h + 42)        ; attr bit0 = dir
        and     1
        jr      nz, tv1_bad
        ld      hl, (0e9c0h + 24)       ; start high
        ld      a, h
        or      l
        jr      nz, tv1_bad
        ld      hl, (0e9c0h + 28)       ; size high
        ld      a, h
        or      l
        jr      nz, tv1_bad
        ld      hl, (0e9c0h + 22)
        ld      (t_start), hl
        ld      (t_rec), hl
        ld      hl, (0e9c0h + 26)
        ld      (t_size), hl
        ld      (t_left), hl
        ld      hl, (0e9c0h + 30)
        ld      (tsd_load), hl
        or      a
        ret
tv1_bad:
        scf
        ret

tsd_v1:         db      0
        ENDIF

; tsd_read_rec: hl = buffer -> bc = bytes (the final
; sector may be short). carry = EOF / I/O error.
tsd_read_rec:
        ld      (tr_buf), hl
        ld      hl, (t_left)
        ld      a, h
        or      l
        jr      z, tr_eof
        ld      bc, 256
        ld      de, 256
        or      a
        sbc     hl, de
        jr      nc, tr_full             ; >= 256 left
        ld      hl, (t_left)
        ld      b, h
        ld      c, l
        jr      tr_part
tr_full:
        ld      de, (t_rec)
        ld      hl, (tr_buf)
        call    fs_read2
        jr      c, tr_err
        ld      bc, 256
        jr      tr_adv
tr_part:
        ld      de, (t_rec)
        ld      hl, SECBUF2
        call    fs_read2
        jr      c, tr_err
        ld      hl, SECBUF2
        ld      de, (tr_buf)
        push    bc
        ldir
        pop     bc
tr_adv:
        ld      hl, (t_rec)
        inc     hl
        ld      (t_rec), hl
        ld      hl, (t_left)
        or      a
        sbc     hl, bc
        ld      (t_left), hl
        or      a
        ret
tr_eof:
        scf
        ret
tr_err:
        scf
        ret

tr_buf:         dw      0

; tsd_write_begin: NAMEBUF + (fs_drv) set, de = size,
; (tsd_load) set. Allocates (resident W rules: reuse
; when it fits, else free + allocate; FS1 first-fit,
; legacy append) and sets the write position.
; carry = error / read-only / full / absent medium.
tsd_write_begin:
        ld      (t_size), de
        ; sectors = ceil(size / 256)
        ld      a, d
        or      e
        jr      z, tw_s0
        dec     de
        ld      a, d                    ; (size-1) >> 8
        inc     a
        ld      e, a
        ld      d, 0
        jr      tw_s1
tw_s0:
        ld      de, 0
tw_s1:
        ld      (t_sec), de
        call    fs_begin
        ret     c
        IF      NOT DEFINED FMT_MINIMAL
        xor     a
        ld      (tsd_v1), a
        call    fs_is_ver1              ; carry = ver.1
        jp      c, tsd_v1_write
        ENDIF
        ld      a, (fs_mode)
        cp      2
        jp      z, tw_ro
        call    find_entry
        jp      c, tw_alloc
        ; existing: reuse if the new data fits
        ld      (t_entry), hl
        ld      a, (dirblk)
        ld      (t_eblk), a
        ld      de, 10
        add     hl, de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        inc     hl
        ld      (t_start), de           ; old start
        ld      e, (hl)
        inc     hl
        ld      d, (hl)                 ; de = old size
        ld      a, d
        or      e
        jr      z, tw_old0
        dec     de
        ld      a, d
        inc     a
        ld      e, a
        ld      d, 0                    ; de = old sectors
        jr      tw_cmp
tw_old0:
        ld      de, 0
tw_cmp:
        ld      hl, (t_sec)
        or      a
        sbc     hl, de                  ; new - old
        jp      c, tw_state             ; fits: reuse
        jp      z, tw_state
        ; does not fit: free the old extent (FS1) and
        ; the entry, then allocate afresh
        ld      a, (fs_mode)
        or      a
        jr      z, tw_free1             ; legacy: no index
        push    de                      ; old sectors
        ld      hl, (t_start)
        pop     de
        call    fs_free_extent
tw_free1:
        ld      hl, (t_entry)
        ld      (hl), 0
        ld      a, (t_eblk)
        ld      (dirblk), a
        call    dir_save_n
        ret     c
tw_alloc:
        ld      a, (fs_mode)
        or      a
        jp      nz, tw_ff               ; FS1: first-fit
        ; legacy: append at the header next-free
        call    find_free
        ret     c
        ld      (t_entry), hl
        ld      a, (dirblk)
        ld      (t_eblk), a
        xor     a
        ld      (dirblk), a
        call    dir_load_n
        ret     c
        ld      hl, (DIRBUF + 6)
        ld      (t_start), hl
        ld      de, (t_sec)
        add     hl, de
        ld      de, (fs_cap)
        inc     de
        or      a
        sbc     hl, de
        jp      nc, tw_full             ; beyond capacity
        ld      hl, (DIRBUF + 6)
        ld      de, (t_sec)
        add     hl, de
        ld      (DIRBUF + 6), hl
        call    dir_save_n
        ret     c
        ld      a, (t_eblk)
        ld      (dirblk), a
        call    dir_load_n
        ret     c
        jp      tw_state
tw_ff:
        ; first-fit over the FS1 free index in IDXBUF
        ld      a, (IDXBUF + 4)
        or      a
        jp      z, tw_full              ; no extents
        ld      b, a
        ld      hl, IDXBUF + 8
tw_ff_l:
        push    bc
        push    hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)                 ; de = ext start
        inc     hl
        ld      c, (hl)
        inc     hl
        ld      b, (hl)                 ; bc = ext length
        ld      hl, (t_sec)
        or      a
        sbc     hl, bc                  ; needed - length
        jr      c, tw_fit               ; needed < length
        jr      z, tw_fitx              ; exact fit
        pop     hl
        ld      de, 4
        add     hl, de
        pop     bc
        djnz    tw_ff_l
        jr      tw_full
tw_fit:
        pop     hl
        pop     bc
        ld      (t_start), de
        push    hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)                 ; de = ext start
        ld      hl, (t_sec)
        add     hl, de                  ; new ext start
        pop     de
        ex      de, hl                  ; hl = ptr
        ld      (hl), e
        inc     hl
        ld      (hl), d                 ; start += needed
        inc     hl
        push    hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)                 ; de = ext length
        ld      hl, (t_sec)
        ex      de, hl
        or      a
        sbc     hl, de                  ; length - needed
        ex      de, hl
        pop     hl
        ld      (hl), e
        inc     hl
        ld      (hl), d                 ; length -= needed
        call    idx_save
        ret     c
        jr      tw_newent
tw_fitx:
        pop     hl
        pop     bc                      ; b = extents left
        ld      (t_start), de
        dec     b
        ld      a, b
        or      a
        jr      z, tw_fx1
        push    hl
        ld      l, b
        ld      h, 0
        add     hl, hl
        add     hl, hl                  ; bytes to move
        ld      b, h
        ld      c, l
        pop     hl
        push    hl
        ld      d, h
        ld      e, l
        inc     de
        inc     de
        inc     de
        inc     de
        ex      de, hl
        ldir
        pop     hl
tw_fx1:
        ld      a, (IDXBUF + 4)
        dec     a
        ld      (IDXBUF + 4), a
        call    idx_save
        ret     c
tw_newent:
        call    find_free
        ret     c
        ld      (t_entry), hl
        ld      a, (dirblk)
        ld      (t_eblk), a
tw_state:
        ; write the entry already now: a multi-chunk
        ; copy re-opens it via tsd_write_resume, and a
        ; partial copy stays coherent. tsd_write_end
        ; rewrites the same values.
        call    tw_fillent
        ret     c
        ld      hl, (t_start)
        ld      (t_rec), hl
        ld      hl, (t_size)
        ld      (t_left), hl
        or      a
        ret
tw_ro:
        scf
        ret
tw_full:
        scf
        ret

        IF      NOT DEFINED FMT_MINIMAL
; tsd_v1_write: FS2_ALLOC (no-reuse) a root file of
; (t_size) bytes.  The FSMPB ALLOC pending state must
; survive until tsd_write_end COMMITs; nothing in
; the streaming loop touches the PB, and the resume
; path below deliberately does not re-FIND (that
; would destroy the pending state).
tsd_v1_write:
        ld      a, 1
        ld      (tsd_v1), a
        call    tsd_v1_pb
        ld      a, 1                    ; no-reuse
        ld      (0e9c0h + 1), a
        ld      hl, (t_size)
        ld      (0e9c0h + 26), hl
        ld      hl, (tsd_load)
        ld      (0e9c0h + 30), hl
        rst     008h
        db      054h                    ; FS2_ALLOC
        ret     c
        ld      hl, (0e9c0h + 24)       ; start high
        ld      a, h
        or      l
        jr      nz, tv1w_reclaim
        ld      hl, (0e9c0h + 22)
        ld      (t_start), hl
        ld      (t_rec), hl
        ld      hl, (t_size)
        ld      (t_left), hl
        or      a
        ret
tv1w_reclaim:
        ; start beyond the 16-bit streaming contract:
        ; recompute the free index to drop the
        ; reservation (the old file was never touched)
        call    tsd_v1_pb
        ld      hl, FATBUF
        ld      (0e9c0h + 36), hl
        rst     008h
        db      05eh                    ; FS2_REBUILD
        scf
        ret
        ENDIF

; tsd_write_rec: hl = buffer, bc = valid bytes.
; Writes one sector (the final one may be partial).
tsd_write_rec:
        ld      (tw_buf), hl
        ld      hl, (t_left)
        ld      a, h
        or      l
        ret     z                       ; nothing to write
        ld      de, 256
        or      a
        sbc     hl, de
        jr      c, tw_part              ; < 256 left: bc ok
        ld      de, (t_rec)
        ld      hl, (tw_buf)
        call    fs_write2
        ret     c
        ld      bc, 256
        jr      tw_adv
tw_part:
        ; copy bc bytes into SECBUF2 (zero-filled) and
        ; write that
        push    bc
        ld      hl, SECBUF2
        ld      b, 0
        xor     a
tw_z:
        ld      (hl), a
        inc     hl
        djnz    tw_z
        ld      hl, (tw_buf)
        ld      de, SECBUF2
        pop     bc
        push    bc
        ldir
        ld      de, (t_rec)
        ld      hl, SECBUF2
        call    fs_write2
        pop     bc
        ret     c
tw_adv:
        ld      hl, (t_rec)
        inc     hl
        ld      (t_rec), hl
        ld      hl, (t_left)
        or      a
        sbc     hl, bc
        ld      (t_left), hl
        or      a
        ret

tw_buf:         dw      0

; tw_fillent: write NAMEBUF/start/size/load into the
; entry at (t_entry) in block (t_eblk) and save that
; directory block.
tw_fillent:
        ld      a, (t_eblk)
        ld      (dirblk), a
        call    dir_load_n
        ret     c
        ld      hl, NAMEBUF
        ld      de, (t_entry)
        ld      bc, 10
        ldir
        ld      hl, (t_entry)
        ld      de, 10
        add     hl, de
        ld      de, (t_start)
        ld      (hl), e
        inc     hl
        ld      (hl), d
        inc     hl
        ld      de, (t_size)
        ld      (hl), e
        inc     hl
        ld      (hl), d
        inc     hl
        ld      de, (tsd_load)
        ld      (hl), e
        inc     hl
        ld      (hl), d
        jp      dir_save_n

; tsd_write_end: fill in the directory entry and save
; it (+ FD flush assist).
tsd_write_end:
        IF      NOT DEFINED FMT_MINIMAL
        ld      a, (tsd_v1)
        or      a
        jr      z, twe_v0
        ; FS2_COMMIT: the PB still holds the ALLOC
        ; pending state; only size/load are re-read
        ld      hl, (t_size)
        ld      (0e9c0h + 26), hl
        ld      hl, (tsd_load)
        ld      (0e9c0h + 30), hl
        rst     008h
        db      055h                    ; FS2_COMMIT
        ret     c
        jp      flush_fd
twe_v0:
        ENDIF
        call    tw_fillent
        ret     c
        jp      flush_fd

        IF      NOT DEFINED FMT_MINIMAL
; tsd_write_resume: NAMEBUF + (fs_drv) + (t_size)
; set by the caller, (twr_done) = bytes already
; written (a multiple of 256). Re-establishes the
; write position on the existing entry (the
; allocation from the first tsd_write_begin stands).
tsd_write_resume:
        call    fs_begin
        ret     c
        ld      a, (tsd_v1)
        or      a
        jr      z, twr_v0
        ; ver.1: the ALLOC reservation and (t_start)
        ; stand; only confirm the swapped-in volume
        ; still claims ver.1 (MINFO does not touch
        ; the FSMPB pending state)
        call    fs_is_ver1
        jr      nc, twr_bad
        jr      twr_pos
twr_bad:
        scf
        ret
twr_v0:
        call    find_entry
        ret     c
        ld      (t_entry), hl
        ld      a, (dirblk)
        ld      (t_eblk), a
        ld      de, 10
        add     hl, de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      (t_start), de
twr_pos:
        ld      hl, (twr_done)
        ld      a, h                    ; done >> 8
        ld      e, a
        ld      d, 0
        ld      hl, (t_start)
        add     hl, de
        ld      (t_rec), hl
        ld      hl, (t_size)
        ld      de, (twr_done)
        or      a
        sbc     hl, de
        ld      (t_left), hl
        or      a
        ret

twr_done:       dw      0

        ENDIF
        ENDIF
; --- Hu-BASIC driver (X1 2D, roadmap 56) ---
; The third foreign format, on the layout documented
; from public sources (HuDisk format notes by
; BouKiCHi; the L3DiskEx DiskBasicSpec and the two
; open-source implementations - see the survey in
; hubasic-format.md). A group (cluster) is 16 records
; (4 KB); 80 groups (0..79). Group 0 is the
; management track (boot header at record 0, group
; table at record 14), group 1 holds the directory
; (records 16..31). The group table (one byte per
; group: 00h = free, 01h..7Fh = next group,
; 80h..FFh = final group with code-80h+1 used
; sectors) is cached in FATBUF (the FAT cache is
; idle on a Hu-BASIC disk). The directory (128
; entries of 32 bytes) is iterated sector-at-a-time
; through SECBUF, like the FAT directory; a found
; entry is copied to FENTBUF (likewise shared).
; Entry layout: +0 type (01h Bin / 02h Bas / 04h
; Asc / 80h directory; attribute bits 10h hidden,
; 20h verify, 40h read-only; 00h = deleted, FFh =
; end of directory), +1..13 name, +14..16 ext,
; +17 password (20h = none), +18 size LE16 (0 for
; Asc - not recorded), +20 load LE16, +22 exec
; LE16, +24..28 date/time (BCD year, (month<<4)|
; weekday, BCD day / hour / minute), +29..31 start
; group in the 7-bit split encoding (+30 bits
; 0..6, +31 bits 7..13, +29 bits 14..).
; Asc data ends at the first 1Ah (Hu-BASIC) or 00h
; (S-OS) byte of the chain; the size field is not
; used for Asc files. Subdirectories are listed and
; refused as copy sources/targets, never entered.

HUB_FATREC      equ     14
HUB_DIRREC      equ     16
HUB_NGROUPS     equ     80

; hub_load_fat: group table (record 14) -> FATBUF.
; The system chain head (table[0] = 01h) is required
; by both reference implementations, so it is
; validated here. carry = I/O error / not a
; Hu-BASIC structure.
hub_load_fat:
        ld      de, HUB_FATREC
        ld      hl, FATBUF
        call    sec_read
        ret     c
        ld      a, (FATBUF)
        cp      01h
        ret     z                       ; carry clear
        scf
        ret

; hub_save_fat: FATBUF -> record 14 + flush.
hub_save_fat:
        ld      de, HUB_FATREC
        ld      hl, FATBUF
        call    sec_write
        ret     c
        jp      flush0

; hub_dir_open: start a directory scan (SECBUF =
; record 16, slot offset 0). carry = I/O error.
hub_dir_open:
        ld      de, HUB_DIRREC
        ld      (hd_sec), de
        xor     a
        ld      (hd_off), a
        ld      (hd_end), a
        ld      hl, SECBUF
        jp      sec_read

; hub_dir_slot: -> hl = the current entry in SECBUF;
; carry at the end of the directory.
hub_dir_slot:
        ld      a, (hd_end)
        or      a
        jr      nz, hdsl_end
        ld      a, (hd_off)
        ld      e, a
        ld      d, 0
        ld      hl, SECBUF
        add     hl, de
        or      a
        ret
hdsl_end:
        scf
        ret

; hub_dir_adv: move to the next slot (loads the
; next record when needed); sets (hd_end) past the
; last directory record. carry = I/O error.
hub_dir_adv:
        ld      a, (hd_off)
        add     a, 32
        ld      (hd_off), a
        ret     nc                      ; same record
        ld      hl, (hd_sec)
        inc     hl
        ld      (hd_sec), hl
        ld      a, l
        cp      HUB_DIRREC + 16
        jr      c, hda_ld
        ld      a, 1
        ld      (hd_end), a
        or      a
        ret
hda_ld:
        ex      de, hl
        ld      hl, SECBUF
        jp      sec_read

; hub_dir_next: cooked iteration - skip deleted
; entries, stop at the FFh terminator. -> hl =
; entry in SECBUF, (hub_esec)/(hub_eoff) = its
; position; carry = no more entries / I/O error.
hub_dir_next:
        call    hub_dir_slot
        ret     c
        ld      a, (hl)
        cp      0ffh
        jr      z, hdn_end
        or      a
        jr      z, hdn_skip             ; deleted
        ld      de, (hd_sec)
        ld      (hub_esec), de
        ld      a, (hd_off)
        ld      (hub_eoff), a
        or      a
        ret
hdn_skip:
        call    hub_dir_adv
        ret     c
        jr      hub_dir_next
hdn_end:
        ld      a, 1
        ld      (hd_end), a
        scf
        ret

; hub_cmpname: hl = entry in SECBUF vs HUBNAME /
; HUBEXT (the 16 bytes are contiguous in both),
; case-insensitive (both sides folded). z = match.
; hl is preserved.
hub_cmpname:
        push    hl
        inc     hl                      ; entry + 1
        ld      de, HUBNAME
        ld      b, 16
hcn_l:
        ld      a, (de)
        call    upcase
        ld      c, a
        ld      a, (hl)
        call    upcase
        cp      c
        jr      nz, hcn_no
        inc     hl
        inc     de
        djnz    hcn_l
        pop     hl
        xor     a                       ; z
        ret
hcn_no:
        pop     hl
        ld      a, 1
        or      a                       ; nz
        ret

; hub_find: HUBNAME/HUBEXT -> the first matching
; entry (first-seen wins, spec 3.8) copied to
; FENTBUF, (hub_esec)/(hub_eoff) set. carry =
; absent / I/O error.
hub_find:
        call    hub_dir_open
        ret     c
hf_l:
        call    hub_dir_next
        ret     c
        call    hub_cmpname
        jr      nz, hf_nx
        ld      de, FENTBUF
        ld      bc, 32
        ldir
        or      a
        ret
hf_nx:
        call    hub_dir_adv
        ret     c
        jr      hf_l

; hub_find_slot: -> (hub_esec)/(hub_eoff) = the
; first reusable slot (deleted 00h or the FFh
; terminator) in scan order. carry = directory
; full / I/O error.
hub_find_slot:
        call    hub_dir_open
        ret     c
hfs_l:
        call    hub_dir_slot
        ret     c
        ld      a, (hl)
        or      a
        jr      z, hfs_got
        cp      0ffh
        jr      z, hfs_got
        call    hub_dir_adv
        ret     c
        jr      hfs_l
hfs_got:
        ld      de, (hd_sec)
        ld      (hub_esec), de
        ld      a, (hd_off)
        ld      (hub_eoff), a
        or      a
        ret

; hub_gget: a = group -> a = its group-table byte.
hub_gget:
        ld      e, a
        ld      d, 0
        ld      hl, FATBUF
        add     hl, de
        ld      a, (hl)
        ret

; hub_gset: a = group, b = value.
hub_gset:
        ld      e, a
        ld      d, 0
        ld      hl, FATBUF
        add     hl, de
        ld      (hl), b
        ret

; hub_galloc: -> a = a fresh group (searched from
; group 2), provisionally marked 8Fh. carry = full.
hub_galloc:
        ld      a, 2
hga_l:
        push    af
        call    hub_gget
        or      a
        jr      z, hga_got
        pop     af
        inc     a
        cp      HUB_NGROUPS
        jr      c, hga_l
        scf
        ret
hga_got:
        pop     af
        push    af
        ld      b, 08fh
        call    hub_gset
        pop     af
        or      a
        ret

; hub_gfree: a = start group; free its chain in
; the table (at most 80 steps, so a corrupt chain
; cannot loop forever).
hub_gfree:
        ld      (hgf_g), a
        ld      b, HUB_NGROUPS
hgf_l:
        push    bc
        ld      a, (hgf_g)
        call    hub_gget
        ld      (hgf_v), a
        ld      a, (hgf_g)
        ld      b, 0
        call    hub_gset
        pop     bc
        ld      a, (hgf_v)
        cp      080h
        ret     nc                      ; final group
        or      a
        ret     z                       ; was free
        ld      (hgf_g), a
        djnz    hgf_l
        ret

; hub_gused: a = group -> a = used sectors in it
; (16 for a linked group, code-80h+1 for a final
; one, 0 for a free group).
hub_gused:
        call    hub_gget
        or      a
        ret     z
        cp      080h
        jr      c, hgu_16
        sub     07fh                    ; code-80h+1
        ret
hgu_16:
        ld      a, 16
        ret

        IF      NOT DEFINED FMT_MINIMAL
; hub_free_count: -> hl = the number of free
; groups (table byte 00h) among groups 0..79.
; The group table must be loaded.
hub_free_count:
        ld      hl, 0
        ld      b, HUB_NGROUPS
        ld      de, FATBUF
hfc_l:
        ld      a, (de)
        or      a
        jr      nz, hfc_n
        inc     hl
hfc_n:
        inc     de
        djnz    hfc_l
        ret

        ENDIF
; hub_ent_start: -> a = the start group decoded
; from FENTBUF (+29..31, 7-bit split). carry =
; the value cannot be a data group (2..79).
hub_ent_start:
        ld      a, (FENTBUF + 31)
        and     07fh
        ld      l, a
        ld      h, 0
        add     hl, hl
        add     hl, hl
        add     hl, hl
        add     hl, hl
        add     hl, hl
        add     hl, hl
        add     hl, hl                  ; << 7
        ld      a, (FENTBUF + 30)
        and     07fh
        ld      e, a
        ld      d, 0
        add     hl, de
        ld      a, h
        or      a
        jr      nz, hes_bad
        ld      a, l
        cp      2
        jr      c, hes_bad
        cp      HUB_NGROUPS
        jr      nc, hes_bad
        or      a
        ret
hes_bad:
        scf
        ret

; hub_classify: a = a type byte -> a = 0 (Bin),
; 1 (Bas), 2 (Asc), or carry for a directory.
hub_classify:
        bit     7, a
        jr      nz, hcl_dir
        bit     1, a
        jr      nz, hcl_bas
        and     00ch                    ; 04h (Asc) or
        jr      nz, hcl_asc             ; 08h (ditto)
        xor     a
        ret
hcl_bas:
        ld      a, 1
        ret
hcl_asc:
        ld      a, 2
        ret
hcl_dir:
        scf
        ret

; hub_scan_asc: a = start group -> hl = the Asc
; data size: the offset of the first 1Ah or 00h
; byte in the chain, or the chain capacity when
; there is none. Uses SECBUF2. carry = I/O error /
; bad chain.
hub_scan_asc:
        ld      (hsa_g), a
        ld      hl, 0
        ld      (hsa_pos), hl
hsa_gl:
        ld      a, (hsa_g)
        call    hub_gused
        or      a
        scf
        ret     z                       ; free in chain
        ld      (hsa_n), a
        xor     a
        ld      (hsa_s), a
hsa_sl:
        ld      a, (hsa_g)
        ld      l, a
        ld      h, 0
        add     hl, hl
        add     hl, hl
        add     hl, hl
        add     hl, hl                  ; group * 16
        ld      a, (hsa_s)
        ld      e, a
        ld      d, 0
        add     hl, de
        ex      de, hl                  ; de = record
        ld      hl, SECBUF2
        call    sec_read
        ret     c
        ld      hl, SECBUF2
        xor     a
        ld      (hsa_i), a
hsa_bl:
        ld      a, (hl)
        or      a
        jr      z, hsa_hit              ; 00h
        cp      01ah
        jr      z, hsa_hit              ; 1Ah
        inc     hl
        ld      a, (hsa_i)
        inc     a
        ld      (hsa_i), a
        jr      nz, hsa_bl
        ; sector done: pos += 256, advance
        ld      hl, (hsa_pos)
        ld      de, 256
        add     hl, de
        ld      (hsa_pos), hl
        ld      a, (hsa_s)
        inc     a
        ld      (hsa_s), a
        ld      hl, hsa_n
        cp      (hl)
        jr      c, hsa_sl
        ; group done: follow the link
        ld      a, (hsa_g)
        call    hub_gget
        cp      080h
        jr      nc, hsa_cap             ; final group
        or      a
        scf
        ret     z                       ; free: bad
        ld      (hsa_g), a
        jr      hsa_gl
hsa_hit:
        ld      hl, (hsa_pos)
        ld      a, (hsa_i)
        ld      e, a
        ld      d, 0
        add     hl, de
        or      a
        ret
hsa_cap:
        ld      hl, (hsa_pos)
        or      a
        ret

; hub_open_read: HUBNAME/HUBEXT -> the read state
; (hr_*) set, (hr_size) = the effective size,
; position 0. carry = absent / a directory / bad
; structure / I/O error.
hub_open_read:
        call    hub_load_fat
        ret     c
        call    hub_find
        ret     c
        ld      a, (FENTBUF)
        call    hub_classify
        jr      c, hor_bad
        ld      (hr_type), a
        call    hub_ent_start
        jr      c, hor_bad
        ld      (hr_first), a
        ld      (hr_clus), a
        xor     a
        ld      (hr_secin), a
        ld      a, (hr_clus)
        call    hub_gused
        or      a
        jr      z, hor_bad              ; empty chain
        ld      (hr_gsec), a
        ld      a, (hr_type)
        cp      2
        jr      z, hor_asc
        ld      hl, (FENTBUF + 18)
        ld      (hr_size), hl
        ld      (hr_left), hl
        or      a
        ret
hor_asc:
        ld      a, (hr_first)
        call    hub_scan_asc
        ret     c
        ld      (hr_size), hl
        ld      (hr_left), hl
        or      a
        ret
hor_bad:
        scf
        ret

; hub_read_rec: hl = buffer -> bc = bytes
; delivered (the final sector may be short).
; carry = EOF / I/O error. Mirrors fat_read_rec.
hub_read_rec:
        ld      (hr_buf), hl
        ld      hl, (hr_left)
        ld      a, h
        or      l
        jr      z, hrr_eof
        ld      a, (hr_clus)
        ld      l, a
        ld      h, 0
        add     hl, hl
        add     hl, hl
        add     hl, hl
        add     hl, hl                  ; group * 16
        ld      a, (hr_secin)
        ld      e, a
        ld      d, 0
        add     hl, de
        ex      de, hl                  ; de = record
        ld      hl, (hr_buf)
        call    sec_read
        jr      c, hrr_err
        ; bc = min(256, hr_left); hr_left -= bc
        ld      hl, (hr_left)
        ld      bc, 256
        or      a
        sbc     hl, bc
        jr      nc, hrr_set             ; left >= 256
        ld      hl, (hr_left)
        ld      b, h
        ld      c, l                    ; bc = left
        ld      hl, 0
hrr_set:
        ld      (hr_left), hl
        ; advance within / across groups, but only
        ; when more data is expected (at an exact
        ; end the position is moot and the final
        ; group's end code must not be followed)
        ld      a, h
        or      l
        jr      z, hrr_ok
        ld      a, (hr_secin)
        inc     a
        ld      (hr_secin), a
        ld      hl, hr_gsec
        cp      (hl)
        jr      c, hrr_ok
        ld      a, (hr_clus)
        call    hub_gget
        or      a
        jr      z, hrr_bad              ; free group
        cp      080h
        jr      nc, hrr_bad             ; final, but
        ld      (hr_clus), a            ; data remains
        xor     a
        ld      (hr_secin), a
        ld      a, (hr_clus)
        call    hub_gused
        ld      (hr_gsec), a
hrr_ok:
        or      a
        ret
hrr_eof:
        ld      bc, 0
        scf
        ret
hrr_err:
        ret                             ; carry from
hrr_bad:                                ; C_DREAD
        scf
        ret

; hub_create: HUBNAME/HUBEXT + (hw_type) /
; (hw_load) / (hw_exec) set by the caller.
; Prepares a write: an existing file of the same
; name loses its chain and keeps its slot (the
; entry itself is rewritten by hub_close);
; otherwise the first free slot is claimed.
; carry = directory full / a directory of that
; name exists / bad structure / I/O error.
hub_create:
        call    hub_load_fat
        ret     c
        call    hub_find
        jr      c, hc_new
        ld      a, (FENTBUF)
        and     080h
        jr      nz, hc_bad
        call    hub_ent_start
        jr      c, hc_bad
        call    hub_gfree
        ld      de, (hub_esec)
        ld      (hw_esec), de
        ld      a, (hub_eoff)
        ld      (hw_eoff), a
        jr      hc_state
hc_new:
        call    hub_find_slot
        ret     c
        ld      de, (hub_esec)
        ld      (hw_esec), de
        ld      a, (hub_eoff)
        ld      (hw_eoff), a
hc_state:
        xor     a
        ld      (hw_first), a
        ld      (hw_clus), a
        ld      (hw_secin), a
        ld      hl, 0
        ld      (hw_size), hl
        or      a
        ret
hc_bad:
        scf
        ret

; hub_write_rec: hl = buffer, bc = valid bytes.
; Writes the full 256 B record at hl (the caller
; pads the tail of the final record); bc counts
; toward (hw_size). Same contract as fat_write_rec.
; carry = disk full / I/O error.
hub_write_rec:
        ld      (hw_buf), hl
        ld      (hw_bc), bc
        ld      a, (hw_clus)
        or      a
        jr      z, hwr_alloc            ; no group yet
        ld      a, (hw_secin)
        cp      16
        jr      c, hwr_have
hwr_alloc:
        call    hub_galloc
        ret     c
        ld      (hw_newg), a
        ld      a, (hw_first)
        or      a
        jr      z, hwr_first
        ld      a, (hw_newg)
        ld      b, a
        ld      a, (hw_clus)
        call    hub_gset                ; link old->new
        jr      hwr_setg
hwr_first:
        ld      a, (hw_newg)
        ld      (hw_first), a
hwr_setg:
        ld      a, (hw_newg)
        ld      (hw_clus), a
        xor     a
        ld      (hw_secin), a
hwr_have:
        ld      a, (hw_clus)
        ld      l, a
        ld      h, 0
        add     hl, hl
        add     hl, hl
        add     hl, hl
        add     hl, hl                  ; group * 16
        ld      a, (hw_secin)
        ld      e, a
        ld      d, 0
        add     hl, de
        ex      de, hl                  ; de = record
        ld      hl, (hw_buf)
        call    sec_write
        ret     c
        ld      a, (hw_secin)
        inc     a
        ld      (hw_secin), a
        add     a, 07fh                 ; end code =
        ld      b, a                    ; 80h+secin-1
        ld      a, (hw_clus)
        call    hub_gset
        ld      hl, (hw_size)
        ld      bc, (hw_bc)
        add     hl, bc
        ld      (hw_size), hl
        or      a
        ret

; hub_close: finalize a write. For Asc files the
; 1Ah terminator is ensured first (hub_term); a
; file that got no data still receives its single
; group. The entry is then written at
; (hw_esec)/(hw_eoff) and the group table saved.
; carry = I/O error / disk full.
hub_close:
        ld      a, (hw_type)
        cp      2
        jr      nz, hcl_noterm
        call    hub_term
        ret     c
hcl_noterm:
        ld      a, (hw_first)
        or      a
        jr      nz, hcl_ent
        call    hub_galloc
        ret     c
        ld      (hw_first), a
        ld      b, 080h                 ; 1 sector used
        call    hub_gset
hcl_ent:
        ld      hl, FENTBUF
        ld      b, 32
        xor     a
hcl_z:
        ld      (hl), a
        inc     hl
        djnz    hcl_z
        ld      a, (hw_type)
        or      a
        jr      z, hcl_t0
        cp      1
        jr      z, hcl_t1
        ld      a, 004h                 ; Asc
        jr      hcl_tm
hcl_t0:
        ld      a, 001h                 ; Bin
        jr      hcl_tm
hcl_t1:
        ld      a, 002h                 ; Bas
hcl_tm:
        ld      (FENTBUF), a
        ld      hl, HUBNAME
        ld      de, FENTBUF + 1
        ld      bc, 16
        ldir                            ; name + ext
        ld      a, 020h
        ld      (FENTBUF + 17), a       ; no password
        ld      a, (hw_type)
        cp      2
        jr      z, hcl_sz               ; Asc: size 0
        ld      hl, (hw_size)
        ld      (FENTBUF + 18), hl
hcl_sz:
        ld      hl, (hw_load)
        ld      (FENTBUF + 20), hl
        ld      hl, (hw_exec)
        ld      (FENTBUF + 22), hl
        call    hub_datetime
        ld      hl, HUBDATE
        ld      de, FENTBUF + 24
        ld      bc, 5
        ldir
        ld      a, (hw_first)
        ld      (FENTBUF + 30), a       ; +29/+31 stay 0
        ld      de, (hw_esec)
        ld      hl, SECBUF
        call    sec_read
        ret     c
        ld      a, (hw_eoff)
        ld      e, a
        ld      d, 0
        ld      hl, SECBUF
        add     hl, de
        ex      de, hl
        ld      hl, FENTBUF
        ld      bc, 32
        ldir
        ld      de, (hw_esec)
        ld      hl, SECBUF
        call    sec_write
        ret     c
        jp      hub_save_fat

; hub_term: ensure the Asc data ends with 1Ah.
; The last data byte is peeked: if it is already
; 1Ah, nothing happens. Otherwise the terminator
; is appended in place when the last sector has
; room, or in a fresh sector (written through
; hub_write_rec with bc = 0: the byte is format,
; not data, so (hw_size) does not grow) when it
; does not. A terminator appended by an earlier
; chunk's hub_close sits at a sector start and is
; simply overwritten by the next chunk's data
; after hub_open_append, so only the final close
; leaves one standing.
hub_term:
        ld      hl, (hw_size)
        ld      a, h
        or      l
        jr      z, hct_fresh            ; empty file
        dec     hl                      ; size - 1
        ld      a, l
        ld      (hct_off), a            ; offset in its
        ; the last written sector is (hw_clus, hw_secin-1)
        ld      a, (hw_clus)            ; sector
        ld      l, a
        ld      h, 0
        add     hl, hl
        add     hl, hl
        add     hl, hl
        add     hl, hl
        ld      a, (hw_secin)
        dec     a
        ld      e, a
        ld      d, 0
        add     hl, de
        ld      (hct_rec), hl
        ex      de, hl
        ld      hl, SECBUF2
        call    sec_read
        ret     c
        ld      a, (hct_off)
        ld      e, a
        ld      d, 0
        ld      hl, SECBUF2
        add     hl, de
        ld      a, (hl)
        cp      01ah
        ret     z                       ; terminated
        ld      a, (hct_off)
        cp      0ffh
        jr      z, hct_fresh            ; sector full
        inc     a
        ld      e, a                    ; d is still 0
        ld      hl, SECBUF2
        add     hl, de
        ld      (hl), 01ah
        inc     hl
        ; zero-fill the rest of the sector
        ld      a, (hct_off)
        ld      b, a
        ld      a, 0feh
        sub     b                       ; 254 - off
        jr      z, hct_wr
        ld      b, a
hct_z:
        ld      (hl), 0
        inc     hl
        djnz    hct_z
hct_wr:
        ld      de, (hct_rec)
        ld      hl, SECBUF2
        jp      sec_write
hct_fresh:
        ld      hl, SECBUF2
        ld      bc, 256
hct_fz:
        ld      (hl), 0
        inc     hl
        dec     bc
        ld      a, b
        or      c
        jr      nz, hct_fz
        ld      a, 01ah
        ld      (SECBUF2), a
        ld      hl, SECBUF2
        ld      bc, 0
        jp      hub_write_rec

        IF      NOT DEFINED FMT_MINIMAL
; hub_open_append: HUBNAME/HUBEXT -> the write
; state set to append at the file's current size
; (the entry written by hub_close carries it: the
; size field for Bin/Bas, the terminator scan for
; Asc). Type / load / exec are preserved from the
; entry. The append position is sector-aligned in
; every state hub_close can leave. carry = absent
; / a directory / bad structure / I/O error.
hub_open_append:
        call    hub_load_fat
        ret     c
        call    hub_find
        ret     c
        ld      a, (FENTBUF)
        call    hub_classify
        jp      c, hoa_bad
        ld      (hw_type), a
        ld      hl, (FENTBUF + 20)
        ld      (hw_load), hl
        ld      hl, (FENTBUF + 22)
        ld      (hw_exec), hl
        ld      de, (hub_esec)
        ld      (hw_esec), de
        ld      a, (hub_eoff)
        ld      (hw_eoff), a
        call    hub_ent_start
        jp      c, hoa_bad
        ld      (hw_first), a
        ld      (hw_clus), a
        ld      a, (hw_type)
        cp      2
        jr      z, hoa_asc
        ld      hl, (FENTBUF + 18)
        jr      hoa_sz
hoa_asc:
        ld      a, (hw_first)
        call    hub_scan_asc
        ret     c
hoa_sz:
        ld      (hw_size), hl
        ld      (hoa_pos), hl
hoa_w:
        ld      hl, (hoa_pos)
        ld      de, 4096
        or      a
        sbc     hl, de
        jr      c, hoa_pos2             ; pos < 4096
        jr      z, hoa_eq               ; pos == 4096
        ld      (hoa_pos), hl           ; pos -= 4096
        ld      a, (hw_clus)
        call    hub_gget
        or      a
        jr      z, hoa_bad
        cp      080h
        jr      nc, hoa_bad             ; chain short
        ld      (hw_clus), a
        jr      hoa_w
hoa_eq:
        ; exactly one full group here: step into the
        ; linked group if there is one, else this
        ; group is the full last one (secin = 16)
        ld      a, (hw_clus)
        call    hub_gget
        or      a
        jr      z, hoa_full
        cp      080h
        jr      nc, hoa_full
        ld      (hw_clus), a
        ld      hl, 0
        ld      (hoa_pos), hl
        jr      hoa_pos2
hoa_full:
        ld      a, 16
        ld      (hw_secin), a
        or      a
        ret
hoa_pos2:
        ld      a, (hoa_pos + 1)        ; pos / 256
        ld      (hw_secin), a
        or      a
        ret
hoa_bad:
        scf
        ret

; hub_delete: HUBNAME/HUBEXT -> free the chain in
; the table and mark the entry deleted (type byte
; 00h), then save the table. carry = absent / a
; directory / I/O error.
hub_delete:
        call    hub_load_fat
        ret     c
        call    hub_find
        ret     c
        ld      a, (FENTBUF)
        and     080h
        jr      nz, hdel_bad
        call    hub_ent_start
        jr      c, hdel_bad
        call    hub_gfree
        ld      de, (hub_esec)
        ld      hl, SECBUF
        call    sec_read
        ret     c
        ld      a, (hub_eoff)
        ld      e, a
        ld      d, 0
        ld      hl, SECBUF
        add     hl, de
        ld      (hl), 0
        ld      de, (hub_esec)
        ld      hl, SECBUF
        call    sec_write
        ret     c
        jp      hub_save_fat
hdel_bad:
        scf
        ret

        ENDIF
; hub_datetime: -> HUBDATE (5 bytes: year BCD,
; (month<<4)|weekday, day BCD, hour BCD, minute
; BCD) from RTGET; on a clock error or an implaus-
; ible date, the 1980-01-01 (Tuesday) default.
; The weekday is computed from the date: days
; since 1980-01-01 (a Tuesday) mod 7. Within
; 1980..2079 the only century year is 2000, which
; is a leap year, so leap years are exactly the
; years divisible by 4.
hub_datetime:
        ld      hl, RTBUF
        call    C_RTGET
        jp      c, hdt_def
        ld      a, (RTBUF + 1)          ; month 1..12
        or      a
        jp      z, hdt_def
        cp      13
        jp      nc, hdt_def
        ld      a, (RTBUF + 2)          ; day 1..31
        or      a
        jp      z, hdt_def
        cp      32
        jp      nc, hdt_def
        ld      a, (RTBUF)
        call    hub_bcd
        ld      (HUBDATE), a
        ld      a, (RTBUF + 2)
        call    hub_bcd
        ld      (HUBDATE + 2), a
        ld      a, (RTBUF + 3)
        call    hub_bcd
        ld      (HUBDATE + 3), a
        ld      a, (RTBUF + 4)
        call    hub_bcd
        ld      (HUBDATE + 4), a
        ; n = years since 1980 (0..99)
        ld      a, (RTBUF)
        cp      80
        jr      nc, hdt_19
        add     a, 20                   ; 2000+yy-1980
        jr      hdt_n
hdt_19:
        sub     80                      ; 1900+yy-1980
hdt_n:
        ld      (hdt_nv), a
        ; days = n * 365
        ld      b, a
        ld      hl, 0
        ld      de, 365
        or      a
        jr      z, hdt_m0
hdt_m1:
        add     hl, de
        djnz    hdt_m1
hdt_m0:
        ; days += (n + 3) / 4 (leap days before Y)
        ld      a, (hdt_nv)
        add     a, 3
        rrca
        rrca
        and     03fh
        ld      e, a
        ld      d, 0
        add     hl, de
        ; days += cum[month - 1]
        ld      a, (RTBUF + 1)
        dec     a
        ld      e, a
        push    hl
        ld      hl, hdt_cum
        add     hl, de                  ; d is 0
        ld      e, (hl)
        pop     hl
        add     hl, de
        ; days += day - 1
        ld      a, (RTBUF + 2)
        dec     a
        ld      e, a
        add     hl, de                  ; d is 0
        ; leap adjust: Y leap (n mod 4 = 0) and
        ; month >= 3 -> +1
        ld      a, (RTBUF + 1)
        cp      3
        jr      c, hdt_wk
        ld      a, (hdt_nv)
        and     003h
        jr      nz, hdt_wk
        inc     hl
hdt_wk:
        inc     hl
        inc     hl                      ; +2: 1980-01-01
        ld      de, 7                   ; was a Tuesday
        call    div16
        ld      a, (dv_rem)
        ld      (hdt_wv), a
        ld      a, (RTBUF + 1)
        add     a, a
        add     a, a
        add     a, a
        add     a, a                    ; month << 4
        ld      hl, hdt_wv
        or      (hl)
        ld      (HUBDATE + 1), a
        ret
hdt_def:
        ld      hl, hdt_defb
        ld      de, HUBDATE
        ld      bc, 5
        ldir
        ret

hdt_cum:        db      0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334
hdt_defb:       db      080h, 012h, 001h, 0, 0
hdt_nv:         db      0
hdt_wv:         db      0

; hub_bcd: a (0..99 binary) -> a = BCD.
hub_bcd:
        ld      b, 0
hb_l:
        cp      10
        jr      c, hb_d
        sub     10
        inc     b
        jr      hb_l
hb_d:
        ld      c, a
        ld      a, b
        add     a, a
        add     a, a
        add     a, a
        add     a, a
        or      c
        ret

; parse_hub_name: hl = text -> HUBNAME (13 B) /
; HUBEXT (3 B), space padded, upper-cased. The
; token ends at space, NUL or '/'; one optional
; '.' splits name and extension. Name 1..13 chars,
; ext 0..3. Characters illegal in a Hu-BASIC name
; (control codes, DEL, and " \ / : ; plus a second
; '.') make it a bad name. carry = bad name.
; hl ends past the token.
parse_hub_name:
        push    hl
        ld      hl, HUBNAME
        ld      b, 16
        ld      a, ' '
phn_fill:
        ld      (hl), a
        inc     hl
        djnz    phn_fill
        pop     hl
        ld      de, HUBNAME
        ld      c, 13
phn_nm:
        ld      a, (hl)
        or      a
        jr      z, phn_ok
        cp      ' '
        jr      z, phn_ok
        cp      '/'
        jr      z, phn_ok
        cp      '.'
        jr      z, phn_ext
        ld      a, c
        or      a
        jr      z, phn_bad              ; too long
        ld      a, (hl)
        call    hub_legal
        jr      c, phn_bad
        ld      (de), a
        inc     hl
        inc     de
        dec     c
        jr      phn_nm
phn_ext:
        inc     hl                      ; skip the dot
        ld      de, HUBEXT
        ld      c, 3
phn_xl:
        ld      a, (hl)
        or      a
        jr      z, phn_ok
        cp      ' '
        jr      z, phn_ok
        cp      '/'
        jr      z, phn_ok
        cp      '.'
        jr      z, phn_bad              ; second dot
        ld      a, c
        or      a
        jr      z, phn_bad
        ld      a, (hl)
        call    hub_legal
        jr      c, phn_bad
        ld      (de), a
        inc     hl
        inc     de
        dec     c
        jr      phn_xl
phn_ok:
        ld      a, (HUBNAME)
        cp      ' '
        jr      z, phn_bad              ; empty name
        or      a
        ret
phn_bad:
        scf
        ret

; hub_legal: a = char; returns it uppercased,
; carry if not legal in a Hu-BASIC name (the
; documented set: control codes 00h..1Fh, 7Fh,
; and " \ / : ; are illegal; '.' is the separator
; and is handled by the parser).
hub_legal:
        cp      021h
        jr      c, hlg_bad
        cp      07fh
        jr      nc, hlg_bad
        push    hl
        push    bc
        ld      hl, hub_illeg
        ld      b, 6
hlg_lp:
        cp      (hl)
        jr      z, hlg_popbad
        inc     hl
        djnz    hlg_lp
        pop     bc
        pop     hl
        call    upcase
        or      a
        ret
hlg_popbad:
        pop     bc
        pop     hl
hlg_bad:
        scf
        ret

hub_illeg:      db      '"\/:;.'

; --- layer variables ---
fmt_kind:       db      0
fmt_bps:        dw      0
fmt_spc:        db      0
fmt_res:        dw      0
fmt_nfats:      db      0
fmt_rootent:    dw      0
fmt_total:      dw      0
fmt_fatsz:      dw      0
fmt_media:      db      0
fmt_rootsec:    dw      0
fmt_rootsecs:   dw      0
fmt_datasec:    dw      0
fmt_nclust:     dw      0
fmt_fattyp:     db      0
fmt_fat16typed: db      0
hub_res:        db      0
dv32:           ds      4
FNAME8:         ds      8
FEXT3:          ds      3
cpm_user:       db      0
cpm_free:       dw      0
cpm_next:       db      0
cpm_frecs:      dw      0
cpm_pkey:       db      0
cpm_pkey2:      db      0
cpm_bkey:       db      0
cpm_bkey2:      db      0
cpm_best:       dw      0
cpm_havep:      db      0
CPMBM:          ds      20
CPMEXT:         ds      80
cpm_w_ent:      dw      0
cpm_w_exno:     db      0
cpm_w_rc:       db      0
cpm_w_blk:      db      0
cpm_w_boff:     dw      0
cpm_w_nptr:     db      0
pd_clus:        dw      0
f_esec:         dw      0
f_eoff:         dw      0
FENTBUF:        ds      32
PATHBUF:        ds      64
RTBUF:          ds      6
fw_first:       dw      0
fw_last:        dw      0
fw_clus:        dw      0
fw_coff:        dw      0
fw_csize:       dw      0
fw_size:        ds      4
fw_esec:        dw      0
fw_eoff:        dw      0
fw_name:        ds      11
fr_first:       dw      0
fr_clus:        dw      0
fr_coff:        dw      0
fr_csize:       dw      0
fr_left:        ds      4
t_start:        dw      0
t_size:         dw      0
t_sec:          dw      0
t_entry:        dw      0
t_eblk:         db      0
t_rec:          dw      0
t_left:         dw      0
tsd_load:       dw      0
HUBNAME:        ds      13
HUBEXT:         ds      3
HUBDATE:        ds      6
hd_sec:         dw      0
hd_off:         db      0
hd_end:         db      0
hub_esec:       dw      0
hub_eoff:       db      0
hgf_g:          db      0
hgf_v:          db      0
hsa_g:          db      0
hsa_s:          db      0
hsa_n:          db      0
hsa_i:          db      0
hsa_pos:        dw      0
hr_type:        db      0
hr_first:       db      0
hr_clus:        db      0
hr_secin:       db      0
hr_gsec:        db      0
hr_size:        dw      0
hr_left:        dw      0
hr_buf:         dw      0
hw_type:        db      0
hw_first:       db      0
hw_clus:        db      0
hw_newg:        db      0
hw_secin:       db      0
hw_size:        dw      0
hw_load:        dw      0
hw_exec:        dw      0
hw_esec:        dw      0
hw_eoff:        db      0
hw_buf:         dw      0
hw_bc:          dw      0
hct_off:        db      0
hct_rec:        dw      0
hoa_pos:        dw      0

; get_line: hl = buffer, b = max chars. Reads a line
; via GETLIN and NUL-terminates it at the entered
; length. a = length.
get_line:
        call    C_GETLIN
        push    hl
        ld      e, a
        ld      d, 0
        add     hl, de
        ld      (hl), 0
        pop     hl
        ret

        IF      NOT DEFINED FMT_MINIMAL
; fat_open_append: hl = full path of an existing FAT
; file. Sets the write state (fw_*) to append at its
; current size; the entry slot is (fw_esec)/(fw_eoff)
; so fat_close can finalize it. carry = absent / a
; directory.
fat_open_append:
        call    fat_find_path
        ret     c
        ld      a, (FENTBUF + 11)
        and     10h
        jp      nz, foa_dir
        ld      de, (f_esec)
        ld      (fw_esec), de
        ld      de, (f_eoff)
        ld      (fw_eoff), de
        ld      hl, FNAME8
        ld      de, fw_name
        ld      bc, 11
        ldir
        ld      hl, (FENTBUF + 26)
        ld      (fw_first), hl
        ld      hl, (FENTBUF + 28)
        ld      (fw_size), hl
        ld      hl, (FENTBUF + 30)
        ld      (fw_size + 2), hl
        ld      a, (fmt_spc)
        ld      h, a
        ld      l, 0
        ld      (fw_csize), hl          ; cluster bytes
        ; position: k = size / csize clusters in,
        ; offset = size % csize. Compute by walking:
        ; count full clusters in (fw_size).
        ld      hl, (fw_size)
        ld      de, (fw_size + 2)
        ld      (foa_sz), hl
        ld      (foa_sz + 2), de
        ld      hl, (fw_first)
        ld      (fw_last), hl
        ld      (fw_clus), hl
        ld      hl, 0
        ld      (fw_coff), hl
        ; if size == 0: force allocation on write, but
        ; keep fw_first as-is (it is 0 for empty files)
        ld      hl, (foa_sz)
        ld      a, h
        or      l
        jr      nz, foa_walk
        ld      hl, (foa_sz + 2)
        ld      a, h
        or      l
        jr      nz, foa_walk
        ld      hl, (fw_csize)
        ld      (fw_coff), hl           ; allocate on write
        or      a
        ret
foa_walk:
        ; while (foa_sz) >= csize: subtract and advance
        ; one cluster. Invariant: (fw_clus) holds the
        ; cluster at byte offset (size - foa_sz).
        ld      hl, (foa_sz + 2)
        ld      a, h
        or      l
        jr      nz, foa_sub             ; high word: >=
        ld      hl, (foa_sz)
        ld      de, (fw_csize)
        or      a
        sbc     hl, de
        jr      c, foa_pos              ; size < csize
        jr      z, foa_exact            ; size == csize
        ld      (foa_sz), hl            ; low -= csize
        jr      foa_adv
foa_sub:
        ld      hl, (foa_sz)
        ld      de, (fw_csize)
        or      a
        sbc     hl, de
        ld      (foa_sz), hl
        ld      hl, (foa_sz + 2)
        ld      de, 0
        sbc     hl, de
        ld      (foa_sz + 2), hl
foa_adv:
        ld      hl, (fw_clus)
        call    fat_get
        ld      (fw_clus), hl
        ld      (fw_last), hl
        jr      foa_walk
foa_exact:
        ; the current cluster is exactly full; the
        ; next write allocates a fresh one after it.
        ld      hl, (fw_csize)
        ld      (fw_coff), hl
        jr      foa_done
foa_pos:
        ; fw_coff = remaining size (< csize)
        ld      hl, (foa_sz)
        ld      (fw_coff), hl
foa_done:
        or      a
        ret
foa_dir:
        scf
        ret

foa_sz:         ds      4
        ENDIF
