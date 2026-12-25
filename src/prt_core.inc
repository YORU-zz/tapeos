; prt_core.inc - PRT: print a TOSD file on the printer
; (roadmap 62, guest-side printer driver; see ../printer-driver.md).
;
; Shared by prt.z80 (X1) and prt_pc88.z80 (PC-8801). The top
; file defines TARGET_X1 or TARGET_PC88 and includes the
; machine inc + common.inc first; the machine layer is
; prt_init / prt_byte at the bottom of this file.
;
; Usage: R PRT / G 4000, then answer the FILE? prompt.
; The file specification follows the common file
; specification (docs/file-specification.md, B14):
; an optional FD0:/RD0:/RD1: descriptor and, on an
; FS2 volume, a hierarchical path with components
; of up to 16 chars (resolved through FS2_PATH in
; that drive's cwd); on a ver.0 / legacy volume a
; root name of at most 10 chars.  A bare name
; still means the FD root, as before.  Other
; descriptors (HD0:/LO0:/SG0:/DEV) are refused
; explicitly: the sector layer here is FD/RD.
; Argument form (roadmap 172, consuming the roadmap 82
; argument service): G 4000 FILE prints FILE with no
; prompt - exactly as if the name had been typed at FILE?.
; Only argv[0] is consumed; further arguments are ignored.
; With no argument the FILE? prompt runs as before.
; Two kinds of file:
;
;   text    printed as-is, except that a lone LF is expanded
;           to CR LF (printers need the carriage return;
;           TOSD text files are not uniform about it).
;   bitmap  a level-1 tagged bitmap (wishes 33/34 tag
;           system, fixed concretely by roadmap 62):
;             +0  'B' (042h) - the bitmap kind tag
;             +1  width  in dots, LE16 (1..480)
;             +3  height in dots, LE16 (1..2048)
;             +5  data: height rows, top row first, each
;                 ceil(width/8) bytes, MSB = leftmost dot,
;                 1 = black. Total size is therefore
;                 5 + ceil(width/8) * height, exactly.
;           printed as ESC/P bit image: ESC @, ESC 3 24
;           (24/216 in = one 8-dot band), then per band
;           ESC K <count LE16> <column bytes> CR LF, with
;           column bytes MSB = top dot, and ESC 2 at the
;           end to restore 1/6 in line spacing.
;
; Byte output contract (prt_byte): a = byte -> a preserved,
; carry set = printer timeout (X1 busy wait only; the PC88
; path has no busy signal and always succeeds). Every byte
; of both print paths goes through prt_byte, so the byte
; stream a real printer would see is exactly what the
; verification harness captures at the port.

prt_main:
        ld      (prt_sp), sp
        call    prt_init
        ld      hl, msg_banner
        call    C_PRTMSG
        call    arg_fetch               ; argument? (roadmap 172)
        jr      nc, pm_name             ; yes: LINEBUF + a = len
        ld      hl, msg_fileq
        call    C_PRTMSG
        ld      hl, LINEBUF
        ld      b, 64
        call    C_GETLIN                ; a = length
pm_name:
        or      a
        ret     z                       ; empty: back to shell
        call    fopen                   ; terminal errors jump out
        call    sr_getc
        jr      c, prt_first_eof
        cp      'B'
        jp      z, prt_bmp
        jp      prt_text                ; a = first byte
prt_first_eof:
        ld      a, (sr_err)
        or      a
        jp      nz, prt_diskerr
        jp      prt_ok                  ; empty file: count 0

; ---------------------------------------------------------------
; Command-line argument (roadmap 172, consuming roadmap 82).
; ---------------------------------------------------------------
        include "src/arglib.inc"

; arg_fetch: when the shell passed an argument, copy argv[0]
; into LINEBUF (exactly what GETLIN would have left there)
; and return a = its length with carry clear. Carry set
; when there is no argument (or it is empty), so the caller
; runs the FILE? prompt as before. Only argv[0] is
; consumed; further arguments are ignored (the SCED / MCED
; / MDV convention). The copy is capped at 64 characters,
; the same cap GETLIN is called with.
arg_fetch:
        call    get_argc                ; hl = argc
        ld      a, l
        or      a
        jr      z, af_none
        xor     a
        call    arg_nth                 ; hl = argv[0]
        jr      c, af_none
        ld      de, LINEBUF
        ld      b, 64
        ld      c, 0                    ; c = copied length
af_lp:
        ld      a, (hl)
        or      a
        jr      z, af_done
        ld      (de), a
        inc     hl
        inc     de
        inc     c
        djnz    af_lp
af_done:
        xor     a
        ld      (de), a                 ; NUL terminate
        ld      a, c                    ; a = length
        or      a
        jr      z, af_none              ; empty arg = no arg
        and     a                       ; carry clear
        ret
af_none:
        scf
        ret

; ---------------------------------------------------------------
; File specification (B14): LINEBUF holds the spec
; text (argument or FILE? answer).  spec_parse
; trims it to one token, picks the drive from an
; FD0:/RD0:/RD1: descriptor (default FD, the
; historical bare-name meaning) and refuses any
; other ?D<digit>: descriptor.  (spec_ptr) keeps
; the whole token for FS2_PATH; (spec_rest) is
; past the descriptor for the ver.0 root parse.
; ---------------------------------------------------------------
F2PB            equ     0e9c0h
CURDRV_CELL     equ     0e904h          ; spec 11 cur_drv
spec_parse:
        ld      hl, LINEBUF
sp_skip:
        ld      a, (hl)
        cp      ' '
        jr      nz, sp_go
        inc     hl
        jr      sp_skip
sp_go:
        ld      (spec_ptr), hl
        ld      (spec_rest), hl
        xor     a
        ld      (prt_drv), a
        ; terminate the token at the first blank
        push    hl
sp_term:
        ld      a, (hl)
        or      a
        jr      z, sp_tdone
        cp      021h
        jr      nc, sp_tnext
        xor     a
        ld      (hl), a
        jr      sp_tdone
sp_tnext:
        inc     hl
        jr      sp_term
sp_tdone:
        pop     hl
        ; descriptor? ?D<digit>:
        ld      a, (hl)
        or      a
        jp      z, prt_nofile
        inc     hl
        ld      a, (hl)
        call    prt_upcase
        cp      'D'
        ret     nz                      ; bare name
        inc     hl
        ld      a, (hl)
        cp      '0'
        jr      c, sp_bare
        cp      '9' + 1
        jr      nc, sp_bare
        inc     hl
        ld      a, (hl)
        cp      ':'
        jr      nz, sp_bare
        ; a descriptor: FD0: / RD0: / RD1: only
        ld      hl, (spec_ptr)
        ld      a, (hl)
        call    prt_upcase
        cp      'F'
        jr      z, sp_fd
        cp      'R'
        jp      nz, prt_nofile
        ld      a, (hl)
        inc     hl
        inc     hl
        ld      a, (hl)                 ; digit
        cp      '0'
        jr      z, sp_rd0
        cp      '1'
        jp      nz, prt_nofile
        ld      a, 2                    ; RD1:
        jr      sp_set
sp_rd0:
        ld      a, 1                    ; RD0:
        jr      sp_set
sp_fd:
        inc     hl
        inc     hl
        ld      a, (hl)
        cp      '0'
        jp      nz, prt_nofile
        xor     a                       ; FD0:
sp_set:
        ld      (prt_drv), a
        ld      hl, (spec_ptr)
        ld      de, 4
        add     hl, de
        ld      (spec_rest), hl
        ret
sp_bare:
        ret

prt_upcase:
        cp      'a'
        ret     c
        cp      'z' + 1
        ret     nc
        sub     020h
        ret

; parse_name: (spec_rest) -> PRTNAME (10 bytes,
; space padded, a-z folded to A-Z).  Carry set
; when the root name is empty, over 10 chars, or
; contains a separator / colon / backslash:
; hierarchy on a ver.0 volume is refused, never
; truncated to a different file.
parse_name:
        ld      hl, (spec_rest)
        ld      a, (hl)
        cp      '/'
        jr      nz, pn_go
        inc     hl
pn_go:
        ld      de, PRTNAME
        ld      b, 10
pn_lp:
        ld      a, (hl)
        or      a
        jr      z, pn_pad
        cp      021h
        jr      c, pn_bad
        cp      '/'
        jr      z, pn_bad
        cp      05ch
        jr      z, pn_bad
        cp      ':'
        jr      z, pn_bad
        call    prt_upcase
        ld      (de), a
        inc     hl
        inc     de
        djnz    pn_lp
        ld      a, (hl)
        or      a
        jr      nz, pn_bad              ; over 10 chars
        or      a
        ret
pn_pad:
        ld      a, b
        cp      10
        jr      z, pn_bad               ; empty name
pn_plp:
        ld      a, ' '
        ld      (de), a
        inc     de
        djnz    pn_plp
        or      a
        ret
pn_bad:
        scf
        ret

; ---------------------------------------------------------------
; Read-only file layer.  On an FS2 volume the spec
; resolves through FS2_PATH (FSMOD, spec 3.7.2)
; in the drive's cwd; on ver.0 / legacy the root
; directory is paged as before (entries 16 bytes:
; name 10 / start / size / load).  Data records
; are read by sr_fill on (prt_drv).
; ---------------------------------------------------------------
fopen:
        call    spec_parse
        call    f2_is_ver1
        jr      nc, fo_fs2
        ; ver.0 / legacy root
        call    parse_name
        jp      c, prt_nofile
        call    dir_begin
        jp      c, prt_nofile
        ld      hl, PRTNAME
        ld      (fe_name), hl
        call    find_entry
        jp      c, prt_nofile
        ld      de, 10
        add     hl, de                  ; +10 start record
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      (sr_rec), de
        inc     hl                      ; +12 size
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      (sr_rem), de
        jr      fo_tail
fo_fs2:
        call    f2_path
        jp      c, prt_nofile
        ld      a, (F2PB + 1)
        and     2
        jp      nz, prt_nofile          ; directory
        ld      hl, (F2PB + 28)
        ld      a, h
        or      l
        jp      nz, prt_nofile          ; size past 64K
        ld      hl, (F2PB + 22)
        ld      (sr_rec), hl
        ld      hl, (F2PB + 26)
        ld      (sr_rem), hl
fo_tail:
        xor     a
        ld      (sr_pos), a
        ld      (sr_err), a
        ld      hl, (sr_rem)
        ld      a, h
        or      l
        ret     z                       ; empty file: no fill
        jp      sr_fill

; f2_is_ver1: carry clear when (prt_drv) claims
; FS2 (descriptor generation 3 + flag bit1).
f2_is_ver1:
        ld      a, (prt_drv)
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

; f2_path: FS2_PATH on (spec_ptr) with (prt_drv)
; and that drive's ENV cwd as the base.
f2_path:
        ld      hl, F2PB
        ld      b, 64
        xor     a
f2p_clr:
        ld      (hl), a
        inc     hl
        djnz    f2p_clr
        ld      a, (prt_drv)
        ld      (F2PB), a
        ld      b, a
        ld      a, 4                    ; ENV get cwd
        rst     008h
        db      05fh
        jr      c, f2p_go               ; no ENV: root
        ld      de, F2PB + 18
        ld      bc, 4
        ldir
f2p_go:
        ld      hl, (spec_ptr)
        ld      (F2PB + 36), hl
        rst     008h
        db      059h                    ; FS2_PATH
        ret

; ---------------------------------------------------------------
; FS1 directory layer (spec 3.6/3.7), read-only: dir_begin
; queries MINFO (the descriptor is the authority - record
; 32 is never trusted directly) and loads block 0;
; find_entry pages all directory blocks, so files past
; entry 15 are found on FS1 disks.  The drive is
; (prt_drv): FD directory records sit at DIRREC,
; RAMDISK records at the block number itself.
; ---------------------------------------------------------------
dir_load_n:
        ld      a, (dirblk)
        ld      e, a
        ld      d, 0
        ld      a, (prt_drv)
        or      a
        jr      nz, dln_rd
        ld      hl, DIRREC
        add     hl, de
        ex      de, hl
        ld      hl, DIRBUF
        jp      C_DREAD
dln_rd:
        ld      hl, DIRBUF
        jp      rd_read                 ; de = record

; rd_read: DIRBUF/SECBUF (hl) <- record de on
; (prt_drv), selecting the RAMDISK unit through
; the cur_drv cell and restoring it.  Carry =
; error, preserved across the restore.
rd_read:
        ld      a, (CURDRV_CELL)
        ld      (prt_savdrv), a
        ld      a, (prt_drv)
        ld      (CURDRV_CELL), a
        call    C_RREAD
        push    af
        ld      a, (prt_savdrv)
        ld      (CURDRV_CELL), a
        pop     af
        ret

dir_begin:
        ld      a, (prt_drv)
        ld      hl, DIRBUF
        call    C_MINFO
        ret     c
        ld      a, (DIRBUF + 5)
        ld      (fs_nblk), a
        xor     a
        ld      (dirblk), a
        jp      dir_load_n

; find_entry: (fe_name) -> hl = entry, carry clear;
; carry set when not found. Pages all directory blocks.
find_entry:
        xor     a
        ld      (dirblk), a
        call    dir_load_n
        ret     c
fe_blk:
        ld      hl, DIRBUF + 16
        ld      b, 15
fe_lp:
        ld      a, (hl)
        or      a
        jr      z, fe_nx                ; skip empty entries
        push    hl
        push    bc
        ld      de, (fe_name)
        ld      b, 10
fe_cmp:
        ld      a, (de)
        cp      (hl)
        jr      nz, fe_dif
        inc     hl
        inc     de
        djnz    fe_cmp
        pop     bc
        pop     hl
        or      a
        ret
fe_dif:
        pop     bc
        pop     hl
fe_nx:
        ld      de, 16
        add     hl, de
        djnz    fe_lp
        ld      a, (dirblk)
        inc     a
        ld      (dirblk), a
        ld      hl, fs_nblk
        cp      (hl)
        jr      nc, fe_nf
        call    dir_load_n
        ret     c
        jr      fe_blk
fe_nf:
        scf
        ret

; ---------------------------------------------------------------
; Streaming reader over the opened file, through SECBUF.
; sr_getc: -> a = byte, carry set at end of file (or on a
; disk error, with (sr_err) != 0 to tell the two apart).
; ---------------------------------------------------------------
sr_fill:
        ld      de, (sr_rec)
        ld      hl, SECBUF
        ld      a, (prt_drv)
        or      a
        jr      nz, srf_rd
        call    C_DREAD
        jr      srf_chk
srf_rd:
        call    rd_read
srf_chk:
        jr      nc, srf_ok
        ld      a, 1
        ld      (sr_err), a
srf_ok:
        xor     a
        ld      (sr_pos), a
        ret

sr_getc:
        ld      hl, (sr_rem)
        ld      a, h
        or      l
        jr      z, srg_eof
        ld      a, (sr_pos)
        ld      l, a
        ld      h, 0
        ld      de, SECBUF
        add     hl, de
        ld      a, (hl)
        push    af
        ld      hl, (sr_rem)
        dec     hl
        ld      (sr_rem), hl
        ld      a, (sr_pos)
        inc     a
        ld      (sr_pos), a
        jr      nz, srg_ok
        ; sector boundary: more bytes? then fill the next one
        ld      hl, (sr_rem)
        ld      a, h
        or      l
        jr      z, srg_ok
        ld      hl, (sr_rec)
        inc     hl
        ld      (sr_rec), hl
        call    sr_fill
srg_ok:
        pop     af
        or      a                       ; carry clear
        ret
srg_eof:
        scf
        ret

; ---------------------------------------------------------------
; emit: one byte to the printer, counted.
; a = byte -> a preserved; carry = timeout (from prt_byte).
; ---------------------------------------------------------------
emit:
        call    prt_byte
        ret     c
        push    hl
        ld      hl, (prt_cnt)
        inc     hl
        ld      (prt_cnt), hl
        pop     hl
        ret

; emit2: ESC followed by the byte in a.
emit_esc:
        push    af
        ld      a, 01bh
        call    emit
        jr      c, eme_cf
        pop     af
        jp      emit
eme_cf:
        pop     af
        ret

; ---------------------------------------------------------------
; Text path. Entered with a = first byte of the file.
; A lone LF becomes CR LF; an existing CR LF passes through.
; ---------------------------------------------------------------
prt_text:
        push    af                      ; a = first byte: keep it
        xor     a
        ld      (tx_prev), a
        pop     af
tx_lp:
        cp      00ah
        jr      nz, tx_emit
        ld      a, (tx_prev)
        cp      00dh
        ld      a, 00ah
        jr      z, tx_emit              ; CR already sent
        push    af                      ; send the CR first
        ld      a, 00dh
        call    emit
        jp      c, prt_timeout
        pop     af
tx_emit:
        call    emit
        jp      c, prt_timeout
        ld      (tx_prev), a
        call    sr_getc
        jr      nc, tx_lp
        ld      a, (sr_err)
        or      a
        jp      nz, prt_diskerr
        jp      prt_ok

; ---------------------------------------------------------------
; Bitmap path. Entered just after the 'B' tag was read.
; ---------------------------------------------------------------
prt_bmp:
        call    bmp_get16
        jp      c, prt_badbmp
        ld      (bmp_w), hl
        call    bmp_get16
        jp      c, prt_badbmp
        ld      (bmp_h), hl
        ; width must be 1..480 (the ESC K single-density cap)
        ld      hl, (bmp_w)
        ld      a, h
        or      l
        jp      z, prt_badbmp
        ld      de, 481
        or      a
        sbc     hl, de
        jp      nc, prt_badbmp
        ; height must be 1..2048
        ld      hl, (bmp_h)
        ld      a, h
        or      l
        jp      z, prt_badbmp
        ld      de, 2049
        or      a
        sbc     hl, de
        jp      nc, prt_badbmp
        ; rowbytes = (width + 7) / 8
        ld      hl, (bmp_w)
        ld      de, 7
        add     hl, de
        ld      b, 3
bmp_rbsh:
        srl     h
        rr      l
        djnz    bmp_rbsh
        ld      (bmp_rb), hl
        ; expected data bytes = rowbytes * height (add loop,
        ; overflow = bad), must equal the bytes remaining
        ld      bc, (bmp_h)
        ld      de, (bmp_rb)
        ld      hl, 0
bmp_mul:
        add     hl, de
        jp      c, prt_badbmp
        dec     bc
        ld      a, b
        or      c
        jr      nz, bmp_mul
        ld      de, (sr_rem)
        or      a
        sbc     hl, de
        jp      nz, prt_badbmp
        ; stream head: ESC @ (initialise), ESC 3 24
        ld      a, '@'
        call    emit_esc
        jp      c, prt_timeout
        ld      a, '3'
        call    emit_esc
        jp      c, prt_timeout
        ld      a, 24
        call    emit
        jp      c, prt_timeout
        ; bands of 8 rows
        ld      hl, 0
        ld      (band_y), hl
bmp_band:
        ld      hl, (bmp_h)
        ld      de, (band_y)
        or      a
        sbc     hl, de                  ; rows left
        ld      a, h
        or      a
        jr      nz, bmp_full8           ; > 255 rows left
        ld      a, l
        cp      8
        jr      nc, bmp_full8
        jr      bmp_rows
bmp_full8:
        ld      a, 8
bmp_rows:
        ld      (band_rows), a
        ; load band_rows * rowbytes bytes into BANDBUF
        ld      hl, 0
        ld      de, (bmp_rb)
        ld      b, a                    ; b = rows
bmp_ldn:
        add     hl, de
        djnz    bmp_ldn
        ld      b, h
        ld      c, l                    ; bc = bytes to load
        ld      hl, BANDBUF
bmp_ldlp:
        push    hl                      ; sr_getc clobbers hl
        call    sr_getc
        pop     hl
        jp      c, prt_badbmp           ; stream ran dry
        ld      (hl), a
        inc     hl
        dec     bc
        ld      a, b
        or      c
        jr      nz, bmp_ldlp
        ; band header: ESC K <width LE16>
        ld      a, 'K'
        call    emit_esc
        jp      c, prt_timeout
        ld      a, (bmp_w)
        call    emit
        jp      c, prt_timeout
        ld      a, (bmp_w + 1)
        call    emit
        jp      c, prt_timeout
        ; columns
        ld      hl, 0
        ld      (col_x), hl
bmp_coll:
        call    bmp_column              ; -> a = column byte
        call    emit
        jp      c, prt_timeout
        ld      hl, (col_x)
        inc     hl
        ld      (col_x), hl
        ld      de, (bmp_w)
        or      a
        sbc     hl, de
        jr      nz, bmp_coll
        ; end of band: CR LF
        ld      a, 00dh
        call    emit
        jp      c, prt_timeout
        ld      a, 00ah
        call    emit
        jp      c, prt_timeout
        ; advance y
        ld      a, (band_rows)
        ld      e, a
        ld      d, 0
        ld      hl, (band_y)
        add     hl, de
        ld      (band_y), hl
        ld      de, (bmp_h)
        or      a
        sbc     hl, de
        jp      nz, bmp_band
        ; stream tail: ESC 2 (restore 1/6 in spacing)
        ld      a, '2'
        call    emit_esc
        jp      c, prt_timeout
        jp      prt_ok

; bmp_get16: two stream bytes -> hl (LE16). Carry = ran dry.
; (sr_getc clobbers hl, so the low byte waits in bg_lo.)
bmp_get16:
        call    sr_getc
        ret     c
        ld      (bg_lo), a
        call    sr_getc
        ret     c
        ld      h, a
        ld      a, (bg_lo)
        ld      l, a
        or      a
        ret

; bmp_column: build the ESC K column byte for (col_x) from
; BANDBUF: bit (7 - r) = pixel (x, band row r), r < band_rows.
; -> a = column byte. Clobbers bc / de / hl.
bmp_column:
        ld      hl, (col_x)
        ld      a, l
        and     007h
        ld      (col_bit), a            ; x mod 8
        ld      b, 3                    ; hl = x / 8
bmc_sh:
        srl     h
        rr      l
        djnz    bmc_sh
        ld      (col_bi), hl            ; byte index in a row
        ; mask = 080h >> (x mod 8)
        ld      a, 080h
        ld      b, a
        ld      a, (col_bit)
        or      a
        jr      z, bmc_mk
        ld      b, 080h
bmc_mkl:
        srl     b
        dec     a
        jr      nz, bmc_mkl
bmc_mk:
        ld      a, b
        ld      (col_mask), a
        ; walk the band rows
        xor     a
        ld      (col_v), a
        ld      a, 080h
        ld      (col_ob), a             ; output bit, MSB first
        ld      hl, BANDBUF
        ld      a, (band_rows)
        ld      (col_r), a
bmc_rlp:
        push    hl                      ; hl = this row's start
        ld      de, (col_bi)
        add     hl, de
        ld      a, (col_mask)
        and     (hl)
        pop     hl
        jr      z, bmc_nx
        ld      a, (col_v)
        ld      e, a
        ld      a, (col_ob)
        or      e
        ld      (col_v), a
bmc_nx:
        ld      de, (bmp_rb)
        add     hl, de                  ; next row's start
        ld      a, (col_ob)
        srl     a
        ld      (col_ob), a
        ld      a, (col_r)
        dec     a
        ld      (col_r), a
        jr      nz, bmc_rlp
        ld      a, (col_v)
        ret

; ---------------------------------------------------------------
; Terminal paths. All reset the stack to the entry value, so
; they can be jumped to from any depth.
; ---------------------------------------------------------------
prt_ok:
        ld      sp, (prt_sp)
        ld      hl, msg_ok
        call    C_PRTMSG
        ld      hl, (prt_cnt)
        call    C_HEX16
        call    C_CRLF
        ret

prt_timeout:
        ld      sp, (prt_sp)
        ld      hl, msg_timeout
        call    C_PRTMSG
        ret

prt_diskerr:
        ld      sp, (prt_sp)
        ld      hl, msg_diskerr
        call    C_PRTMSG
        ret

prt_nofile:
        ld      sp, (prt_sp)
        ld      hl, msg_nofile
        call    C_PRTMSG
        ret

prt_badbmp:
        ld      sp, (prt_sp)
        ld      a, (sr_err)
        or      a
        jr      nz, prt_diskerr
        ld      hl, msg_badbmp
        call    C_PRTMSG
        ret

msg_banner:
        db      "PRT - PRINTER DRIVER", 0dh, 0ah, 0
msg_fileq:
        db      "FILE? ", 0
msg_ok:
        db      "OK ", 0
msg_timeout:
        db      "PRINTER TIMEOUT", 0dh, 0ah, 0
msg_diskerr:
        db      "DISK ERR", 0dh, 0ah, 0
msg_nofile:
        db      "NO FILE", 0dh, 0ah, 0
msg_badbmp:
        db      "BAD BITMAP", 0dh, 0ah, 0

; ---------------------------------------------------------------
; Machine layer.
; ---------------------------------------------------------------
        IF      DEFINED TARGET_PC88
; PC-8801: byte output is IOCS 19 PRTOUT itself (prt_pc88.inc
; in the shell). Its contract already matches prt_byte.
C_PRTOUT        equ     IOCS_BASE + 3 * 19
prt_init:
        ret
prt_byte:
        jp      C_PRTOUT
        ELSE
; X1: the printer is the mainboard 8255 (PPI) Centronics
; port. Port A (1a00h) = data out, port B (1a01h) bit 3 =
; BUSY in (active high at the connector), port C (1a02h)
; bit 7 = strobe out (active low), driven through the
; control port (1a03h) BSR so the other port C bits (tape
; out, i/o mode, width) are never disturbed. The PPI mode
; word is NOT written: the port group is already configured
; (A out / B in / C out) by the IPL / core, as the shell's
; own tape and keyboard paths rely on.
PPIA            equ     01a00h
PPICTL          equ     01a03h
prt_init:
        ld      bc, PPICTL
        ld      a, 00fh                 ; BSR: PC7 set
        out     (c), a                  ; strobe idles high
        ret
prt_byte:
        ld      (prt_b), a
        xor     a
        ld      (prt_st), a
        push    bc
        push    de
        push    hl
        ld      de, 0                   ; busy timeout, ~0.8 s
        ld      bc, PPIB
pb_wait:
        in      a, (c)
        and     008h                    ; BUSY
        jr      z, pb_rdy
        dec     de
        ld      a, d
        or      e
        jr      nz, pb_wait
        ld      a, 1
        ld      (prt_st), a
        jr      pb_out
pb_rdy:
        ld      a, (prt_b)
        ld      bc, PPIA
        out     (c), a                  ; data out
        ld      bc, PPICTL
        ld      a, 00eh                 ; BSR: PC7 reset
        out     (c), a                  ; strobe falls
        ld      b, 0                    ; pulse width ~0.85 ms
pb_pw:
        djnz    pb_pw
        ld      bc, PPICTL
        ld      a, 00fh                 ; BSR: PC7 set
        out     (c), a                  ; strobe rises
pb_out:
        pop     hl
        pop     de
        pop     bc
        ld      a, (prt_st)
        or      a
        jr      nz, pb_cf
        ld      a, (prt_b)
        or      a                       ; carry clear
        ret
pb_cf:
        ld      a, (prt_b)
        scf
        ret
        ENDIF

; ---------------------------------------------------------------
; Work areas.
; ---------------------------------------------------------------
prt_sp:
        dw      0
prt_cnt:
        dw      0
prt_b:
        db      0
prt_st:
        db      0
tx_prev:
        db      0
dirblk:
        db      0
fs_nblk:
        db      1
fe_name:
        dw      0
spec_ptr:
        dw      0
spec_rest:
        dw      0
prt_drv:
        db      0
prt_savdrv:
        db      0
fe_ptr:
        dw      0
sr_rec:
        dw      0
sr_rem:
        dw      0
sr_pos:
        db      0
sr_err:
        db      0
bmp_w:
        dw      0
bmp_h:
        dw      0
bmp_rb:
        dw      0
band_y:
        dw      0
band_rows:
        db      0
col_x:
        dw      0
col_bi:
        dw      0
col_bit:
        db      0
col_mask:
        db      0
col_ob:
        db      0
col_r:
        db      0
col_v:
        db      0
bg_lo:
        db      0
PRTNAME:
        ds      10
SECBUF:
        ds      256
BANDBUF:
        ds      480                     ; 8 rows x 60 bytes max
