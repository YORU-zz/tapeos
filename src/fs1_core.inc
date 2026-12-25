; fs1_core.inc - FS1 file layer (spec 3.7.9).
;
; On-disk form (independent of FS2, spec 3.7.2):
;   descriptor block (FD record 32 / RAMDISK block 0):
;     "TOSD", +4 generation 3, +5 = 8 root blocks,
;     +6 next-free pinned to the medium end, +8 data
;     start, +10 total, +12 free-index position,
;     +14 flags bit0+bit1+bit2 (07h), +15 = 0, then
;     root entries (15 in block 0, 16 in each of the
;     7 continuation blocks: 127 slots, TOSD 16-byte
;     entries name10/start/size/load).
;   FD: root 32..39, TOSF index 40, superblock 41,
;     reserved 42..47 zero, data 48...
;   RAMDISK: root 0..7, index 8, superblock 9, data 10...
;   superblock: "TSF1", +4 version 1, +8 total LE16,
;     +10 data start LE16, rest zero.
;   a subdirectory is a root entry with load address
;     0FFFFh (reserved: no file may record it), size
;     256/512/1024, start = its first block.  The
;     extent is contiguous: block 0 holds "TSD1", +4
;     version, +5 block count, then 15 TOSD entries
;     at +16; continuation blocks hold 16 entries
;     each.  Version 1 = 1 block / 15 entries (the
;     MKDIR form); version 2 = 2 blocks / 31 entries
;     or 4 blocks / 63 entries, reached by staged
;     growth (15 -> 31 -> 63) when a creation finds
;     the directory full: the extent relocates to a
;     fresh contiguous extent and the root entry's
;     start/size follow, so the directory head block
;     changes on growth (consumers re-resolve by
;     path; a cached head / cwd naming the old head
;     fails validation explicitly).  Deletion never
;     shrinks.  Old code checks version == 1 and
;     refuses a version-2 directory explicitly (no
;     silent truncation to the first 15 entries).
;     Subdirectories hold files only (one level).
;   live entries (root + all subdirectories) <= 127.
;   deleted / empty slot: name byte 0 = 00h (the slot
;     is zeroed on delete).  Names are 10 characters,
;     upper-case stored, space padded; sizes <= 65535.
;   allocation is the ver.0 TOSF free index (first-fit,
;     sorted extents, neighbours merged on free).
;
; Old-code safety: FS2's probe requires +5 = 0, so it
; reports "not mine" on FS1; the resident ver.0 layer
; and the standalone fs1prog layer treat flag bit2 as
; read-only; a pre-ver.0 tool sees a full disk (+6 at
; the end) and the root table only.
;
; PB contract: the generic FSMOD one (spec 3.7.3).
; Directory heads: 0 = root, otherwise the subdirectory
; block number.  FIND returns HL = a 32-byte synthetic
; entry (FS2 shape) in scratch; ENUM emits the same
; shape.  mtime is always 0 (TOSD entries carry none)
; and attributes other than the directory bit are not
; stored (ignored on write, zero on read).
PB_DRV          equ     0
PB_FLAG         equ     1
PB_NAME         equ     2
PB_DIR          equ     18
PB_START        equ     22
PB_SIZE         equ     26
PB_LOAD         equ     30
PB_MTIME        equ     32
PB_PTR          equ     36
PB_DIR2         equ     38
PB_ATTR         equ     42
PB_STATE        equ     43

C_DREAD2        equ     IOCS_BASE + 3 * 15
C_DWRITE2       equ     IOCS_BASE + 3 * 16
C_RREAD2        equ     IOCS_BASE + 3 * 24
C_RWRITE2       equ     IOCS_BASE + 3 * 25
C_MINFO2        equ     IOCS_BASE + 3 * 31
CURDRV          equ     0e904h

; scratch cells (FSMSCR, 141 bytes)
v_drv           equ     FSMSCR + 0
v_claim         equ     FSMSCR + 1
v_idx           equ     FSMSCR + 2
v_dstart        equ     FSMSCR + 4
v_cap           equ     FSMSCR + 6
w_dir           equ     FSMSCR + 8      ; 0 root / sub block
e_blk           equ     FSMSCR + 10     ; entry container blk
e_off           equ     FSMSCR + 12     ; entry offset in blk
t_blk           equ     FSMSCR + 13
t_start         equ     FSMSCR + 15
t_sec           equ     FSMSCR + 17
t_oldstart      equ     FSMSCR + 19
t_oldsec        equ     FSMSCR + 21
t_kind          equ     FSMSCR + 23
t_cnt           equ     FSMSCR + 24
t_ptr           equ     FSMSCR + 26
t_load          equ     FSMSCR + 28
t_savdrv        equ     FSMSCR + 30
t_dirflag       equ     FSMSCR + 31
ent32           equ     FSMSCR + 32     ; 32-byte synthetic
ent16           equ     FSMSCR + 64     ; 16-byte TOSD entry
namesave        equ     FSMSCR + 80     ; 16-byte name save
p_ptr           equ     FSMSCR + 96
p_trail         equ     FSMSCR + 98
p_bad           equ     FSMSCR + 99
p_cur           equ     FSMSCR + 100
t_free          equ     FSMSCR + 102
t_buf           equ     FSMSCR + 104
t_skip          equ     FSMSCR + 118
t_out           equ     FSMSCR + 120
t_cap           equ     FSMSCR + 122
t_idx           equ     FSMSCR + 124
t_tmp           equ     FSMSCR + 126
t_tmp2          equ     FSMSCR + 128
t_dirblk        equ     FSMSCR + 134 ; blocks in the
                                        ; directory last
                                        ; scanned (root 8)
t_svblk         equ     FSMSCR + 130 ; saved slot block:
f_fold          equ     FSMSCR + 133 ; 0 exact / 1 folded / 2 preset exact-only
t_svoff         equ     FSMSCR + 132 ; survives alloc /
                                        ; scan / index calls
                                        ; (t_tmp/t_tmp2 do not)

; ---- block I/O: de = block, hl = buffer ----
v_read:
        ld      a, (v_drv)
        or      a
        jp      z, C_DREAD2
        xor     a
        jr      v_rdio
v_write:
        ld      a, (v_drv)
        or      a
        jp      z, C_DWRITE2
        ld      a, 1
v_rdio:
        ld      (t_dirflag), a
        ld      a, (CURDRV)
        ld      (t_savdrv), a
        ld      a, (v_drv)
        ld      (CURDRV), a
        ld      a, (t_dirflag)
        or      a
        jr      nz, v_wr
        call    C_RREAD2
        jr      v_done
v_wr:
        call    C_RWRITE2
v_done:
        push    af
        ld      a, (t_savdrv)
        ld      (CURDRV), a
        pop     af
        ret
rd_dir:                                 ; de -> DIRBUF
        ld      hl, DIRBUF
        jr      v_read
wr_dir:
        ld      hl, DIRBUF
        jr      v_write
rd_idx:                                 ; de -> IDXBUF
        ld      hl, IDXBUF
        jr      v_read
wr_idx:
        ld      hl, IDXBUF
        jr      v_write

magic_ok:                               ; hl buf, de magic
        ld      b, 4
mg_lp:
        ld      a, (de)
        cp      (hl)
        jr      nz, mg_bad
        inc     hl
        inc     de
        djnz    mg_lp
        or      a
        ret
mg_bad:
        scf
        ret

zero_hl_b:                              ; zero b bytes at hl
        xor     a
zhb_lp:
        ld      (hl), a
        inc     hl
        djnz    zhb_lp
        ret
zero256:                                ; hl preserved
        push    hl
        ld      b, 0
        call    zero_hl_b
        pop     hl
        ret
pad_sp:                                 ; b spaces at hl
        ld      a, ' '
ps_lp:
        ld      (hl), a
        inc     hl
        djnz    ps_lp
        ret
ldir16:
        ld      bc, 16
        ldir
        ret

upcase_a:
        cp      'a'
        ret     c
        cp      'z' + 1
        ret     nc
        sub     32
        ret

; cmp_hl_de: carry set iff hl < de.  hl/de kept.
cmp_hl_de:
        push    hl
        or      a
        sbc     hl, de
        pop     hl
        ret

; ---- volume open / probe ----
; Carry set with A = 0: not FS1.  A = 1: claimed but
; broken (the descriptor claimed FS1 and a later check
; failed; the veneer turns that read-only).
f1_probe:
        call    v_open
        ret     c
        ld      hl, (v_dstart)
        ld      (FS2PB + PB_START), hl
        ld      hl, (v_cap)
        ld      (FS2PB + PB_SIZE), hl
        ld      hl, 0
        ld      (FS2PB + PB_START + 2), hl
        ld      (FS2PB + PB_SIZE + 2), hl
        or      a
        ret
vo_bad:
        ld      a, (v_claim)
        scf
        ret
v_open:
        xor     a
        ld      (v_claim), a
        ld      a, (FS2PB + PB_DRV)
        cp      3
        jp      nc, vo_bad
        ld      (v_drv), a
        or      a
        ld      de, 32
        jr      z, vo_rd
        ld      e, 0
vo_rd:
        call    rd_dir
        jp      c, vo_bad
        ld      hl, DIRBUF
        ld      de, mg_tosd
        call    magic_ok
        jp      c, vo_bad
        ld      a, (DIRBUF + 4)
        cp      3
        jp      nz, vo_bad
        ld      a, (DIRBUF + 5)
        cp      8
        jp      nz, vo_bad               ; FS2 has +5 = 0
        ld      a, (DIRBUF + 14)
        and     7
        cp      7
        jp      nz, vo_bad               ; FS2 flags = 3
        ld      a, 1
        ld      (v_claim), a             ; claimed from here
        ld      hl, (DIRBUF + 8)
        ld      (v_dstart), hl
        ld      hl, (DIRBUF + 10)
        ld      (v_cap), hl
        ld      hl, (DIRBUF + 12)
        ld      (v_idx), hl
        ; exact geometry: FD idx 40 / data 48,
        ; RAMDISK idx 8 / data 10
        ld      a, (v_drv)
        or      a
        ld      hl, 40
        jr      z, vo_geom
        ld      l, 8
vo_geom:
        ld      de, (v_idx)
        or      a
        sbc     hl, de
        jp      nz, vo_bad
        ld      a, (v_drv)
        or      a
        ld      hl, 48
        jr      z, vo_geom2
        ld      l, 10
vo_geom2:
        ld      de, (v_dstart)
        or      a
        sbc     hl, de
        jp      nz, vo_bad
        ld      hl, (v_cap)
        ld      de, (v_dstart)
        call    cmp_hl_de
        jp      c, vo_bad
        jp      z, vo_bad                ; cap <= dstart
        ; superblock at idx + 1
        ld      de, (v_idx)
        inc     de
        call    rd_idx
        jp      c, vo_bad
        ld      hl, IDXBUF
        ld      de, mg_tsf1
        call    magic_ok
        jp      c, vo_bad
        ld      a, (IDXBUF + 4)
        cp      1
        jp      nz, vo_bad
        ld      hl, (IDXBUF + 8)
        ld      de, (v_cap)
        or      a
        sbc     hl, de
        jp      nz, vo_bad
        ld      hl, (IDXBUF + 10)
        ld      de, (v_dstart)
        or      a
        sbc     hl, de
        jp      nz, vo_bad
        ; free index sanity
        call    idx_load_check
        jp      c, vo_bad
        or      a
        ret

; idx_load_check: IDXBUF <- TOSF index, validated
; (count <= 62, extents sorted, non-overlapping,
; inside [dstart, cap)).  Carry = broken.
idx_load_check:
        ld      de, (v_idx)
        call    rd_idx
        ret     c
        ld      hl, IDXBUF
        ld      de, mg_tosf
        call    magic_ok
        ret     c
        ld      a, (IDXBUF + 4)
        cp      63
        jr      c, ilc_cnt
        scf
        ret
ilc_cnt:
        ld      hl, 0
        ld      (t_tmp), hl              ; previous end
        ld      a, (IDXBUF + 4)
        or      a
        ret     z
        ld      b, a
        ld      hl, IDXBUF + 8
ilc_lp:
        push    bc
        push    hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        inc     hl
        ld      c, (hl)
        inc     hl
        ld      b, (hl)                  ; de start, bc len
        ld      a, b
        or      c
        jr      z, ilc_bad
        ld      hl, (v_dstart)
        call    cmp_hl_de               ; dstart < start?
        jr      c, ilc_s1
        jr      z, ilc_s1
        jr      ilc_bad
ilc_s1:
        ld      hl, (t_tmp)
        call    cmp_hl_de               ; prev end <= start?
        jr      c, ilc_s2
        jr      z, ilc_s2
        jr      ilc_bad
ilc_s2:
        ex      de, hl
        add     hl, bc
        jr      c, ilc_bad
        ld      (t_tmp), hl
        ld      de, (v_cap)
        call    cmp_hl_de               ; end <= cap?
        jr      c, ilc_s3
        jr      z, ilc_s3
        jr      ilc_bad
ilc_s3:
        pop     hl
        ld      de, 4
        add     hl, de
        pop     bc
        djnz    ilc_lp
        or      a
        ret
ilc_bad:
        pop     hl
        pop     bc
        scf
        ret

mg_tosd:        db      "TOSD"
mg_tsf1:        db      "TSF1"
mg_tsd1:        db      "TSD1"
mg_tosf:        db      "TOSF"

; ---- names ----
; norm_name: PB_NAME in place: case preserved, validate.
; The name is at most 10 characters; bytes 11..16 of
; the PB field must be spaces (a longer name is an
; explicit error, never truncated).  Carry = bad.
norm_name:
        ld      hl, FS2PB + PB_NAME + 10
        ld      b, 6
nn_tail:
        ld      a, (hl)
        cp      ' '
        jr      nz, nn_bad
        inc     hl
        djnz    nn_tail
        ld      hl, FS2PB + PB_NAME
        ld      b, 10
        ld      c, 0                    ; past-the-name flag
nn_lp:
        ld      a, (hl)
        cp      ' '
        jr      z, nn_sp
        ld      a, c
        or      a
        jr      nz, nn_bad
        ld      a, (hl)
        cp      021h
        jr      c, nn_bad
        cp      07fh
        jr      z, nn_bad
        cp      '/'
        jr      z, nn_bad
        cp      05ch
        jr      z, nn_bad
        cp      ':'
        jr      z, nn_bad
        jr      nn_nx
nn_sp:
        inc     c
nn_nx:
        inc     hl
        djnz    nn_lp
        ld      a, (FS2PB + PB_NAME)
        cp      ' '
        jr      z, nn_bad
        or      a
        ret
nn_bad:
        scf
        ret

; name_reserved: carry set if PB_NAME is "." or "..".
name_reserved:
        ld      hl, FS2PB + PB_NAME
        ld      a, (hl)
        cp      '.'
        jr      nz, nr_ok
        inc     hl
        ld      a, (hl)
        cp      ' '
        jr      z, nn_bad
        cp      '.'
        jr      nz, nr_ok
        inc     hl
        ld      a, (hl)
        cp      ' '
        jr      z, nn_bad
nr_ok:
        or      a
        ret

; is_dotname: z set if PB_NAME is "." (a = 1) or
; ".." (a = 2); nz otherwise.
is_dotname:
        ld      hl, FS2PB + PB_NAME
        ld      a, (hl)
        cp      '.'
        jr      nz, id_no
        inc     hl
        ld      a, (hl)
        cp      ' '
        jr      z, id_one
        cp      '.'
        jr      nz, id_no
        inc     hl
        ld      a, (hl)
        cp      ' '
        jr      nz, id_no
        ld      a, 2
        cp      2
        ret
id_one:
        ld      a, 1
        cp      1
        ret
id_no:
        ld      a, 1
        or      a
        ret

; ---- directory scanning ----
; root_base: hl = first root block (FD 32 / RD 0).
root_base:
        ld      a, (v_drv)
        or      a
        ld      hl, 32
        ret     z
        ld      l, 0
        ret

; scan_dir: walk (w_dir) entries calling the callback
; at (t_ptr) for each live entry with hl = entry in
; DIRBUF, (e_blk)/(e_off) set.  The callback returns
; carry set to stop with success (found), or carry
; clear to continue; it must preserve bc and the scan
; state in registers it uses (hl/bc are stacked by the
; caller pattern below).  Simpler concrete scans are
; used instead where the callback would be awkward;
; this walker serves find / free / count / enum.
; Entry: (t_ptr) = callback, (t_cnt) = live count out.
; Carry set = callback stopped it or corruption
; (A = 1 corruption, A = 0 stopped); carry clear =
; walked to the end.
scan_dir:
        ld      hl, 0
        ld      (t_cnt), hl
        ld      hl, (w_dir)
        ld      a, h
        or      l
        jr      nz, sd_sub
        ; root: 8 blocks
        call    root_base
        ld      (t_blk), hl
        ld      a, 8
        ld      (t_dirblk), a
        ld      a, 88h                  ; 8 blocks, first
        ld      (t_tmp2), a             ; flag in bit 7
        jr      sd_rblk
sd_sub:
        ld      de, (w_dir)
        call    rd_dir
        jr      c, sd_corrupt
        ld      hl, DIRBUF
        ld      de, mg_tsd1
        call    magic_ok
        jr      c, sd_corrupt
        ld      a, (DIRBUF + 4)
        cp      1
        jr      z, sd_v1
        cp      2
        jr      nz, sd_corrupt
        ld      a, (DIRBUF + 5)
        cp      2
        jr      z, sd_blocks
        cp      4
        jr      nz, sd_corrupt
        jr      sd_blocks
sd_v1:
        ld      a, 1
sd_blocks:
        ld      (t_dirblk), a
        ld      e, a
        ld      d, 0
        ld      hl, (w_dir)
        add     hl, de
        ld      de, (v_cap)
        call    cmp_hl_de               ; end <= cap?
        jr      c, sd_extok
        jr      z, sd_extok
        jr      sd_corrupt
sd_extok:
        ld      a, (t_dirblk)
        or      80h
        ld      (t_tmp2), a
        ld      hl, (w_dir)
        ld      (t_blk), hl
sd_rblk:
        ld      de, (t_blk)
        call    rd_dir
        jr      c, sd_corrupt
        ld      a, (t_tmp2)
        bit     7, a
        ld      hl, DIRBUF + 16
        ld      b, 15
        jr      nz, sd_ents
        ld      hl, DIRBUF
        ld      b, 16
sd_ents:
        call    sd_block
        ret     c
        ld      hl, (t_blk)
        inc     hl
        ld      (t_blk), hl
        ld      a, (t_tmp2)
        and     7fh
        dec     a
        ret     z                       ; carry clear
        ld      (t_tmp2), a
        jr      sd_rblk
sd_corrupt:
        ld      a, 1
        scf
        ret

; sd_block: hl = first entry, b = count, (t_blk) =
; container block.  Calls (t_ptr) per slot (live and
; empty: the callback decides; empty has name[0] = 0).
sd_block:
        ld      a, l
        sub     DIRBUF & 0ffh
        ld      (e_off), a
sdb_lp:
        push    bc
        push    hl
        ld      hl, (t_blk)
        ld      (e_blk), hl
        pop     hl
        push    hl
        ld      de, sd_ret
        push    de
        ld      de, (t_ptr)
        push    de
        ret                             ; call callback
sd_ret:
        pop     hl
        pop     bc
        jr      c, sdb_stop
        ld      de, 16
        add     hl, de
        ld      a, (e_off)
        add     a, 16
        ld      (e_off), a
        djnz    sdb_lp
        or      a
        ret
sdb_stop:
        xor     a                       ; A = 0: stopped
        scf
        ret

; cb_find: stop when the entry name matches PB_NAME
; (exact on pass 0, case-folded on pass 1: f_fold).
cb_find:
        ld      a, (hl)
        or      a
        ret     z                       ; empty: continue
        push    hl
        ld      de, FS2PB + PB_NAME
        ld      b, 10
cbf_cmp:
        ld      a, (de)
        cp      (hl)
        jr      z, cbf_eq
        ld      a, (f_fold)
        cp      1
        jr      nz, cbf_dif
        ld      a, (de)
        call    upcase_a
        ld      c, a
        ld      a, (hl)
        call    upcase_a
        cp      c
        jr      nz, cbf_dif
cbf_eq:
        inc     hl
        inc     de
        djnz    cbf_cmp
        pop     hl
        scf
        ret
cbf_dif:
        pop     hl
        or      a
        ret

; cb_free: stop at the first empty slot.
cb_free:
        ld      a, (hl)
        or      a
        ret     nz
        scf
        ret

; cb_count: count live entries, never stop.
cb_count:
        ld      a, (hl)
        or      a
        ret     z
        ld      hl, (t_cnt)
        inc     hl
        ld      (t_cnt), hl
        or      a
        ret

; find_in_dir: PB_NAME in (w_dir), exact match first,
; then case-folded (legacy volumes stay reachable,
; case variants coexist, exact wins).  Found: carry
; clear, ent16/ent32 + PB fields filled, (e_blk)/
; (e_off) locate the slot.  Absent: carry, A = 0.
; Corrupt: carry, A = 1.  "." / ".." resolve to the
; directory / its parent synthetically.
find_in_dir:
        call    is_dotname
        jr      nz, fid_passes
        ; synthetic dot entry
        push    af
        ld      hl, ent16
        ld      b, 16
        call    zero_hl_b
        ld      hl, FS2PB + PB_NAME
        ld      de, ent16
        ld      bc, 10
        ldir
        pop     af
        cp      2
        jr      z, fid_dotdot
        ld      hl, (w_dir)
        jr      fid_dotset
fid_dotdot:
        ld      hl, 0                   ; parent is root
fid_dotset:
        ld      (ent16 + 10), hl
        ld      hl, 256
        ld      (ent16 + 12), hl
        ld      hl, 0ffffh
        ld      (ent16 + 14), hl
        ld      hl, 0
        ld      (e_blk), hl
        xor     a
        ld      (e_off), a
        jr      ent_to_pb
fid_passes:
        ld      a, (f_fold)
        cp      2
        jr      z, fid_exact_only      ; preset: creation
        xor     a
        ld      (f_fold), a            ; pass 0: exact
        call    fid_scan
        ret     nc
        or      a
        ret     nz                     ; corrupt (A = 1)
        ld      a, 1
        ld      (f_fold), a            ; pass 1: folded
        jr      fid_scan
fid_exact_only:
        xor     a
        ld      (f_fold), a
fid_scan:
        ld      hl, cb_find
        ld      (t_ptr), hl
        call    scan_dir
        jr      c, fid_maybe
        xor     a                       ; absent
        scf
        ret
fid_maybe:
        inc     a                       ; test A keeping
        dec     a                       ; the carry (corrupt)
        ret     nz                      ; A = 1 corrupt
        ; DIRBUF holds the block; entry at e_off
        ld      a, (e_off)
        ld      e, a
        ld      d, 0
        ld      hl, DIRBUF
        add     hl, de
        ld      de, ent16
        call    ldir16
        ; fall into ent_to_pb
; ent_to_pb: ent16 -> ent32 + PB start/size/load/attr.
ent_to_pb:
        ld      hl, ent32
        ld      b, 32
        call    zero_hl_b
        ld      hl, ent16
        ld      de, ent32
        ld      bc, 10
        ldir
        ld      hl, ent32 + 10
        ld      b, 6
        call    pad_sp
        ld      hl, (ent16 + 14)
        ld      (ent32 + 18), hl        ; load
        ld      (FS2PB + PB_LOAD), hl
        ld      hl, (ent16 + 10)
        ld      (ent32 + 20), hl        ; start
        ld      (FS2PB + PB_START), hl
        ld      hl, (ent16 + 12)
        ld      (ent32 + 24), hl        ; size
        ld      (FS2PB + PB_SIZE), hl
        ld      hl, 0
        ld      (FS2PB + PB_START + 2), hl
        ld      (FS2PB + PB_SIZE + 2), hl
        ld      (FS2PB + PB_MTIME), hl
        ld      (FS2PB + PB_MTIME + 2), hl
        xor     a
        ld      (FS2PB + PB_ATTR), a
        ld      hl, (ent16 + 14)
        inc     hl
        ld      a, h
        or      l
        jr      nz, etp_file            ; load != 0FFFFh
        ld      a, 1
        ld      (FS2PB + PB_ATTR), a
        ld      (ent32 + 16), a
etp_file:
        or      a
        ret

; ent_isdir: nz when ent16 is a directory entry
; (load address 0FFFFh), z for a file.
ent_isdir:
        ld      hl, (ent16 + 14)
        inc     hl
        ld      a, h
        or      l
        jr      z, ei_dir
        xor     a
        ret
ei_dir:
        ld      a, 1
        or      a
        ret

; free_slot: first empty slot in (w_dir) -> (e_blk)/
; (e_off).  Carry = none / corrupt (A = 1 corrupt).
free_slot:
        ld      hl, cb_free
        ld      (t_ptr), hl
        call    scan_dir
        jr      c, fs_maybe
        xor     a
        scf
        ret
fs_maybe:
        or      a
        ret     z                       ; stopped: found
        scf                             ; corrupt, A = 1
        ret

; count_total: hl = live entries volume-wide.
; Carry = corrupt.  Clobbers DIRBUF / w_dir (saved).
        IF      DEFINED FS1_WRT
count_total:
        ld      hl, (w_dir)
        push    hl
        ld      hl, 0
        ld      (w_dir), hl
        ld      (t_free), hl            ; running total
        ld      hl, IDXBUF              ; directory heads
        ld      (t_buf), hl             ; collected here
        ld      hl, cb_countdir
        ld      (t_ptr), hl
        call    scan_dir
        jr      c, ct_bad
        ld      hl, IDXBUF
ct_lp:
        ld      de, (t_buf)
        ld      a, h
        cp      d
        jr      nz, ct_go
        ld      a, l
        cp      e
        jr      z, ct_done
ct_go:
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        inc     hl
        push    hl
        ex      de, hl
        ld      (w_dir), hl
        ld      hl, cb_count
        ld      (t_ptr), hl
        call    scan_dir
        pop     hl
        jr      c, ct_bad
        push    hl
        ld      hl, (t_free)
        ld      de, (t_cnt)
        add     hl, de
        ld      (t_free), hl
        pop     hl
        jr      ct_lp
ct_done:
        ld      hl, (t_free)
        pop     de
        ld      (w_dir), de
        or      a
        ret
ct_bad:
        pop     de
        ld      (w_dir), de
        ld      a, 1
        scf
        ret

; cb_countdir: root callback for count_total: count
; the live entry and record directory heads in IDXBUF
; (at most 127 heads = 254 bytes; the free index is
; reloaded by every alloc/free, so the buffer is
; free to borrow).
cb_countdir:
        ld      a, (hl)
        or      a
        ret     z
        push    hl
        ld      hl, (t_free)
        inc     hl
        ld      (t_free), hl
        pop     hl
        push    hl
        ld      de, 14
        add     hl, de
        ld      a, (hl)
        inc     hl
        and     (hl)
        cp      0ffh
        pop     hl
        jr      z, cbcd_dir
        or      a
        ret
cbcd_dir:
        ld      de, 10
        add     hl, de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      hl, (t_buf)
        ld      (hl), e
        inc     hl
        ld      (hl), d
        inc     hl
        ld      (t_buf), hl
        or      a
        ret

        ENDIF
; validate_dir: PB_DIR (or the LE32 at hl for
; validate_dir_at) -> (w_dir).  0 = root; otherwise
; the block must be a live subdirectory of the root.
; Carry = implausible / corrupt.
validate_dir:
        ld      hl, FS2PB + PB_DIR
validate_dir_at:
        inc     hl
        inc     hl
        ld      a, (hl)
        inc     hl
        or      (hl)
        jr      nz, vd_bad              ; high half nonzero
        dec     hl
        dec     hl
        dec     hl
        ld      a, (hl)
        inc     hl
        ld      h, (hl)
        ld      l, a
        ld      (w_dir), hl
        ld      a, h
        or      l
        ret     z                       ; root
        ; must be inside the data area
        ld      de, (v_dstart)
        call    cmp_hl_de
        jr      c, vd_bad
        ld      hl, (w_dir)
        ld      de, (v_cap)
        call    cmp_hl_de
        jr      nc, vd_bad
        ; and a live root directory entry points at it:
        ; scan root with cb_dirblk
        ld      hl, (w_dir)
        ld      (t_tmp), hl
        ld      hl, 0
        ld      (w_dir), hl
        ld      hl, cb_dirblk
        ld      (t_ptr), hl
        call    scan_dir
        jr      c, vd_maybe
        jr      vd_bad
vd_maybe:
        or      a
        jr      nz, vd_bad              ; corrupt
        ld      hl, (t_tmp)
        ld      (w_dir), hl
        or      a
        ret
vd_bad:
        ld      a, 1
        scf
        ret

; cb_dirblk: stop when a root directory entry starts
; at (t_tmp).
cb_dirblk:
        ld      a, (hl)
        or      a
        ret     z
        push    hl
        ld      de, 14
        add     hl, de
        ld      a, (hl)
        inc     hl
        and     (hl)
        cp      0ffh
        jr      nz, cbd_no
        pop     hl
        push    hl
        ld      de, 10
        add     hl, de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      hl, (t_tmp)
        or      a
        sbc     hl, de
        jr      nz, cbd_no
        pop     hl
        scf
        ret
cbd_no:
        pop     hl
        or      a
        ret

; set_pb_dir_w: PB_DIR = (w_dir) LE32.
set_pb_dir_w:
        ld      hl, (w_dir)
        ld      (FS2PB + PB_DIR), hl
        ld      hl, 0
        ld      (FS2PB + PB_DIR + 2), hl
        ret

; write_slot: ent16 -> (e_blk)/(e_off).  Carry = I/O.
; clear_slot: zero the slot instead.
clear_slot:
        ld      hl, ent16
        ld      b, 16
        call    zero_hl_b
write_slot:
        ld      de, (e_blk)
        call    rd_dir
        ret     c
        ld      a, (e_off)
        ld      e, a
        ld      d, 0
        ld      hl, DIRBUF
        add     hl, de
        ex      de, hl
        ld      hl, ent16
        call    ldir16
        ld      de, (e_blk)
        jp      wr_dir

; ---- TOSF free index ----
        IF      DEFINED FS1_UTL OR DEFINED FS1_WRT
; idx_save: IDXBUF -> index block.
idx_save:
        ld      de, (v_idx)
        jp      wr_idx

; alloc_extent: hl = sectors wanted (> 0) -> hl =
; start, first-fit over the TOSF index (split).  The
; index is saved.  Carry = no fit / broken index.
; (Common to both modules: RENAME in FS1UTL grows a
; full destination directory through grow_dir.)
alloc_extent:
        ld      (t_sec), hl
        call    idx_load_check
        ret     c
        ld      a, (IDXBUF + 4)
        or      a
        jr      z, ae_full
        ld      b, a
        ld      hl, IDXBUF + 8
ae_lp:
        ld      (t_tmp), hl             ; extent pointer
        push    bc
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        inc     hl
        ld      c, (hl)
        inc     hl
        ld      b, (hl)                  ; de start, bc len
        ld      hl, (t_sec)
        push    de
        ld      d, b
        ld      e, c
        call    cmp_hl_de               ; wanted vs len
        pop     de
        pop     bc
        jr      c, ae_fit
        jr      z, ae_fit
        ld      hl, (t_tmp)
        ld      de, 4
        add     hl, de
        djnz    ae_lp
ae_full:
        scf
        ret
ae_fit:
        ld      (t_start), de           ; result start
        ld      hl, (t_tmp)
        push    hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)                  ; de = start
        ld      hl, (t_sec)
        add     hl, de
        ex      de, hl                  ; de = new start
        pop     hl
        ld      (hl), e
        inc     hl
        ld      (hl), d
        inc     hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)                  ; de = len
        ex      de, hl
        ld      de, (t_sec)
        or      a
        sbc     hl, de                  ; hl = remaining len
        ld      a, h
        or      l
        jr      z, ae_remove
        ex      de, hl                  ; de = remaining
        ld      hl, (t_tmp)
        inc     hl
        inc     hl
        ld      (hl), e
        inc     hl
        ld      (hl), d
        jr      ae_save
ae_remove:
        call    idx_remove_tmp
ae_save:
        call    idx_save
        ret     c
        ld      hl, (t_start)
        or      a
        ret

; idx_remove_tmp: remove the extent at (t_tmp) from
; IDXBUF (shift the tail down, count--).  No save.
idx_remove_tmp:
        ld      hl, (t_tmp)
        ld      de, IDXBUF + 8
        or      a
        sbc     hl, de
        srl     h
        rr      l
        srl     h
        rr      l                       ; hl = extent index
        ld      a, (IDXBUF + 4)
        dec     a
        ld      (IDXBUF + 4), a
        sub     l                       ; entries after it
        ret     z
        ld      b, a
        ld      hl, (t_tmp)
        ld      d, h
        ld      e, l
        inc     hl
        inc     hl
        inc     hl
        inc     hl                      ; hl = next extent
irt_lp:
        push    bc
        ld      bc, 4
        ldir
        pop     bc
        djnz    irt_lp
        ret

        IF      DEFINED FS1_WRT
; alloc_largest: reserve the largest extent whole ->
; hl = start, de = sectors.  Carry = none / broken.
alloc_largest:
        call    idx_load_check
        ret     c
        ld      a, (IDXBUF + 4)
        or      a
        jr      z, ae_full
        ld      b, a
        ld      hl, IDXBUF + 8
        ld      de, 0
        ld      (t_sec), de              ; best length
al_lp:
        ld      (t_tmp2), hl
        push    bc
        inc     hl
        inc     hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)                  ; de = len
        ld      hl, (t_sec)
        call    cmp_hl_de               ; best < len?
        jr      nc, al_nx
        ld      (t_sec), de
        ld      hl, (t_tmp2)
        ld      (t_tmp), hl
al_nx:
        pop     bc
        ld      hl, (t_tmp2)
        ld      de, 4
        add     hl, de
        djnz    al_lp
        ld      hl, (t_tmp)
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      (t_start), de
        call    idx_remove_tmp
        call    idx_save
        ret     c
        ld      hl, (t_start)
        ld      de, (t_sec)
        or      a
        ret
        ENDIF

; free_extent: hl = start, de = sectors.  Insert into
; the TOSF index sorted, merging neighbours, and
; save.  A full index (62, no merge possible) leaks
; the extent until REBUILD: success is still returned
; (the entry is already gone; REBUILD recovers it).
; Carry = broken index / I/O only.
free_extent:
        ld      a, d
        or      e
        ret     z
        ld      (t_start), hl
        ld      (t_sec), de
        call    idx_load_check
        ret     c
        ; find insertion point / merge candidates
        ld      a, (IDXBUF + 4)
        ld      b, a
        ld      hl, IDXBUF + 8
        ld      (t_tmp), hl             ; insert pointer
        or      a
        jp      z, fe_insert
fe_scan:
        push    bc
        push    hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)                  ; de = ext start
        inc     hl
        ld      c, (hl)
        inc     hl
        ld      b, (hl)                  ; bc = ext len
        ; ext end = de + bc; merge-before iff
        ; ext end == new start
        push    de
        ex      de, hl
        add     hl, bc
        ld      de, (t_start)
        or      a
        sbc     hl, de
        pop     de
        jr      z, fe_merge_before
        ; insert before iff new end <= ext start
        ld      hl, (t_start)
        push    de
        ld      de, (t_sec)
        add     hl, de
        pop     de
        call    cmp_hl_de               ; new end vs start
        jr      c, fe_before
        jp      z, fe_merge_after
        pop     hl
        ld      de, 4
        add     hl, de
        ld      (t_tmp), hl
        pop     bc
        djnz    fe_scan
        jp      fe_insert
fe_before:
        pop     hl
        ld      (t_tmp), hl
        pop     bc
        jp      fe_insert
fe_merge_before:
        ; extend this extent by t_sec, then maybe merge
        ; with the following extent too
        pop     hl
        pop     bc
        push    hl
        inc     hl
        inc     hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ex      de, hl
        ld      de, (t_sec)
        add     hl, de
        ex      de, hl
        pop     hl
        push    hl
        inc     hl
        inc     hl
        ld      (hl), e
        inc     hl
        ld      (hl), d
        pop     hl
        ; following extent starts at new end?
        ld      de, 4
        add     hl, de
        ld      (t_tmp), hl
        ld      a, (IDXBUF + 4)
        ld      b, a
        ld      hl, (t_tmp)
        ld      de, IDXBUF + 8
        or      a
        sbc     hl, de
        srl     h
        rr      l
        srl     h
        rr      l
        ld      a, b
        cp      l
        jp      z, fe_save              ; no following
        jp      c, fe_save
        ld      hl, (t_tmp)
        ld      e, (hl)
        inc     hl
        ld      d, (hl)                  ; next start
        ld      hl, (t_start)
        push    de
        ld      de, (t_sec)
        add     hl, de                  ; new end
        pop     de
        or      a
        sbc     hl, de
        jp      nz, fe_save
        ; merge next into previous: prev len += next len
        ld      hl, (t_tmp)
        inc     hl
        inc     hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)                  ; next len
        ld      hl, (t_tmp)
        dec     hl
        dec     hl
        push    de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)                  ; prev len
        ex      de, hl
        pop     de
        add     hl, de
        ex      de, hl
        ld      hl, (t_tmp)
        dec     hl
        dec     hl
        ld      (hl), e
        inc     hl
        ld      (hl), d
        call    idx_remove_tmp
        jr      fe_save
fe_merge_after:
        ; new extent touches this one: move its start
        ; down and grow it
        pop     hl
        pop     bc
        push    hl
        ld      de, (t_start)
        ld      (hl), e
        inc     hl
        ld      (hl), d
        inc     hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ex      de, hl
        ld      de, (t_sec)
        add     hl, de
        ex      de, hl
        pop     hl
        inc     hl
        inc     hl
        ld      (hl), e
        inc     hl
        ld      (hl), d
        jr      fe_save
fe_insert:
        ld      a, (IDXBUF + 4)
        cp      62
        jr      nc, fe_save             ; full: leak
        inc     a
        ld      (IDXBUF + 4), a
        ; shift tail up from (t_tmp)
        ld      hl, (t_tmp)
        ld      de, IDXBUF + 8
        or      a
        sbc     hl, de
        srl     h
        rr      l
        srl     h
        rr      l                       ; insert index
        ld      a, (IDXBUF + 4)
        dec     a
        sub     l                       ; entries to move
        jr      z, fe_put
        ld      b, a
        ; copy backwards: hl = last byte of tail
        ld      hl, (t_tmp)
        ld      a, b
        add     a, a
        add     a, a
        ld      e, a
        ld      d, 0
        add     hl, de
        dec     hl                      ; hl = tail last byte
        ld      d, h
        ld      e, l
        inc     de
        inc     de
        inc     de
        inc     de                      ; de = dest last byte
        ld      a, b
        add     a, a
        add     a, a
        ld      c, a
        ld      b, 0
        lddr
fe_put:
        ld      hl, (t_tmp)
        ld      de, (t_start)
        ld      (hl), e
        inc     hl
        ld      (hl), d
        inc     hl
        ld      de, (t_sec)
        ld      (hl), e
        inc     hl
        ld      (hl), d
fe_save:
        jp      idx_save

; free_blocks: hl = total free sectors (TOSF sum).
        IF      DEFINED FS1_UTL
free_blocks:
        call    idx_load_check
        jr      c, fb_zero
        ld      hl, 0
        ld      (t_free), hl
        ld      a, (IDXBUF + 4)
        or      a
        jr      z, fb_done
        ld      b, a
        ld      hl, IDXBUF + 8
fb_lp:
        push    bc
        inc     hl
        inc     hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        push    hl
        ld      hl, (t_free)
        add     hl, de
        ld      (t_free), hl
        pop     hl
        inc     hl
        pop     bc
        djnz    fb_lp
fb_done:
        ld      hl, (t_free)
        or      a
        ret
fb_zero:
        ld      hl, 0
        or      a
        ret

        ENDIF
; grow_dir: the subdirectory at (w_dir) is full;
; grow it 15 -> 31 -> 63 entries by relocating its
; extent to a fresh contiguous 2/4-block extent
; (header version 2, +5 = blocks; root entry start
; and size 512/1024 follow).  Success: (w_dir) = new
; head.  Carry = already 63 / corrupt / no
; contiguous extent / I/O.  Failure before the
; root-entry switch leaves the directory unchanged
; (the fresh extent may leak on an I/O error;
; REBUILD recovers it); failure freeing the old
; extent after the switch leaves a valid grown
; directory and still returns carry.  Preserves
; PB_NAME, namesave, t_svblk/t_svoff and the
; caller's t_start/t_sec reservation.
grow_dir:
        ld      hl, (t_start)
        push    hl
        ld      hl, (t_sec)
        push    hl
        ld      hl, (w_dir)
        ld      (t_out), hl             ; old head
        ld      de, (w_dir)
        call    rd_dir
        jp      c, gd_fail
        ld      hl, DIRBUF
        ld      de, mg_tsd1
        call    magic_ok
        jp      c, gd_fail
        ld      a, (DIRBUF + 4)
        cp      1
        ld      hl, 2
        jr      z, gd_new
        cp      2
        jp      nz, gd_fail
        ld      a, (DIRBUF + 5)
        cp      2
        jp      nz, gd_fail             ; 4 = full
        ld      hl, 4
gd_new:
        ld      (t_idx), hl             ; new blocks
        call    alloc_extent
        jp      c, gd_fail
        ld      (t_cap), hl             ; new start
        ld      a, (t_idx)
        srl     a
        ld      b, a                    ; current blocks
        ld      hl, (t_out)
        ld      (t_tmp), hl             ; source pointer
        ld      hl, (t_cap)
        ld      (t_skip), hl            ; dest pointer
gd_copy:
        push    bc
        ld      de, (t_tmp)
        call    rd_dir
        jp      c, gd_cfail
        ld      hl, (t_tmp)
        ld      de, (t_out)
        or      a
        sbc     hl, de
        jr      nz, gd_wr
        ld      a, 2                    ; bump the header
        ld      (DIRBUF + 4), a
        ld      a, (t_idx)
        ld      (DIRBUF + 5), a
gd_wr:
        ld      de, (t_skip)
        call    wr_dir
        jp      c, gd_cfail
        ld      hl, (t_tmp)
        inc     hl
        ld      (t_tmp), hl
        ld      hl, (t_skip)
        inc     hl
        ld      (t_skip), hl
        pop     bc
        djnz    gd_copy
        ld      a, (t_idx)
        srl     a
        ld      b, a                    ; extra blocks
        ld      hl, DIRBUF
        call    zero256
gd_zero:
        push    bc
        ld      de, (t_skip)
        call    wr_dir
        jp      c, gd_cfail
        ld      hl, (t_skip)
        inc     hl
        ld      (t_skip), hl
        pop     bc
        djnz    gd_zero
        ; patch the root entry (the switch)
        ld      hl, (t_out)
        ld      (t_tmp), hl
        ld      hl, 0
        ld      (w_dir), hl
        ld      hl, cb_dirblk
        ld      (t_ptr), hl
        call    scan_dir
        jr      c, gd_maybe
        jp      gd_fail
gd_maybe:
        or      a
        jp      nz, gd_fail
        ld      a, (e_off)
        ld      e, a
        ld      d, 0
        ld      hl, DIRBUF
        add     hl, de
        ld      de, ent16
        call    ldir16
        ld      hl, (ent16 + 12)        ; old size must
        ld      a, (t_idx)              ; match the header
        srl     a
        cp      h
        jp      nz, gd_fail
        ld      a, l
        or      a
        jp      nz, gd_fail
        ld      hl, (t_cap)
        ld      (ent16 + 10), hl
        ld      a, (t_idx)
        ld      h, a
        ld      l, 0
        ld      (ent16 + 12), hl
        call    write_slot
        jp      c, gd_fail
        ld      hl, (t_cap)
        ld      (w_dir), hl             ; switched
        ld      hl, (t_out)
        ld      a, (t_idx)
        srl     a
        ld      e, a
        ld      d, 0
        call    free_extent
        jp      c, gd_swfail
        pop     hl
        ld      (t_sec), hl
        pop     hl
        ld      (t_start), hl
        or      a
        ret
gd_cfail:
        pop     bc
gd_fail:
        ld      hl, (t_out)
        ld      (w_dir), hl
gd_swfail:
        pop     hl
        ld      (t_sec), hl
        pop     hl
        ld      (t_start), hl
        scf
        ret
        ENDIF

; ---- services ----
; svc_open: v_open + norm_name + validate PB_DIR.
; a = 1 also rejects "." / ".." (create paths).
svc_open:
        ld      (t_dirflag), a
        call    v_open
        ret     c
        call    norm_name
        ret     c
        ld      a, (t_dirflag)
        or      a
        jr      z, so_dir
        call    name_reserved
        ret     c
so_dir:
        jp      validate_dir

; share_try: dot-name absent from root -> /SHARE then
; /LIB (FHS layout).  Found: PB_DIR = holder, carry
; clear.  PB_NAME restored on failure.
        IF      NOT DEFINED FS1_UTL AND NOT DEFINED FS1_WRT
share_try:
        ld      a, (FS2PB + PB_NAME)
        cp      '.'
        jr      nz, st_no
        ld      hl, FS2PB + PB_NAME
        ld      de, namesave
        call    ldir16
        xor     a
        ld      (t_dirflag), a          ; stage 0 = SHARE
st_go:
        ld      hl, FS2PB + PB_NAME
        ld      b, 16
        call    pad_sp
        ld      a, (t_dirflag)
        or      a
        ld      hl, nm_share
        jr      z, st_name
        ld      hl, nm_lib
st_name:
        ld      de, FS2PB + PB_NAME
        ld      bc, 5
        ldir
        ld      hl, 0
        ld      (w_dir), hl
        call    find_in_dir
        jr      c, st_next
        call    ent_isdir
        jr      z, st_next0
        ld      hl, (ent16 + 10)
        ld      (w_dir), hl
        push    hl
        ld      hl, namesave
        ld      de, FS2PB + PB_NAME
        call    ldir16
        call    find_in_dir
        pop     hl
        jr      c, st_next
        ld      (w_dir), hl
        jp      set_pb_dir_w
st_next0:
        xor     a
st_next:
        or      a
        jr      nz, st_restore          ; corrupt
        ld      a, (t_dirflag)
        or      a
        jr      nz, st_absent
        inc     a
        ld      (t_dirflag), a
        jr      st_go
st_absent:
        xor     a
        scf
st_restore:
        push    af
        ld      hl, namesave
        ld      de, FS2PB + PB_NAME
        call    ldir16
        pop     af
        ret
st_no:
        xor     a
        scf
        ret
nm_share:       db      "SHARE"
nm_lib:         db      "LIB  "

; FIND: PB drive/dir/name -> PB fields, HL = ent32.
        ENDIF
        IF      NOT DEFINED FS1_UTL AND NOT DEFINED FS1_WRT
f1_find:
        xor     a
        call    svc_open
        ret     c
        call    find_in_dir
        jr      nc, ff_ok
        inc     a                       ; test A keeping
        dec     a                       ; the carry (corrupt)
        ret     nz                      ; corrupt
        ld      hl, (FS2PB + PB_DIR)
        ld      a, h
        or      l
        jr      nz, ff_absent
        call    share_try
        ret     c
ff_ok:
        ld      hl, ent32
        or      a
        ret
ff_absent:
        xor     a
        scf
        ret

        ENDIF
        IF      DEFINED FS1_WRT
; size_to_sec: PB_SIZE -> hl = ceil(size/256).
; Carry = size over 65535.
size_to_sec:
        ld      a, (FS2PB + PB_SIZE + 2)
        ld      hl, FS2PB + PB_SIZE + 3
        or      (hl)
        jr      nz, sts_bad
        ld      a, (FS2PB + PB_SIZE)
        ld      hl, (FS2PB + PB_SIZE + 1)
        ld      h, 0
        or      a
        ret     z
        inc     hl
        or      a
        ret
sts_bad:
        scf
        ret

; ALLOC state in PB+43..57:
;  +43 state (1 = pending), +44 dir, +46 e_blk,
;  +48 e_off, +49 start, +51 reserved sectors,
;  +53 old start, +55 old sectors, +57 kind
;  kind 0 new / 1 reuse extent / 2 replace (old
;  extent freed at commit) / 3 no-reuse (old entry
;  also cleared at commit)
st_state        equ     FS2PB + PB_STATE
st_dir          equ     FS2PB + PB_STATE + 1
st_eblk         equ     FS2PB + PB_STATE + 3
st_eoff         equ     FS2PB + PB_STATE + 5
st_start        equ     FS2PB + PB_STATE + 6
st_rsec         equ     FS2PB + PB_STATE + 8
st_oldstart     equ     FS2PB + PB_STATE + 10
st_oldsec       equ     FS2PB + PB_STATE + 12
st_kind         equ     FS2PB + PB_STATE + 14

; ALLOC: PB name/dir/size/flags -> HL start, DE
; sectors reserved; PB start/size describe it.
f1_alloc:
        ld      a, 1
        call    svc_open
        ret     c
        ld      a, (FS2PB + PB_ATTR)
        and     1
        jp      nz, fa_bad              ; use MKDIR
        ; existing entry? (creation: exact only, so
        ; case variants coexist; reads fold instead)
        ld      a, 2
        ld      (f_fold), a
        call    find_in_dir
        jr      nc, fa_old
        inc     a                       ; test A keeping
        dec     a                       ; the carry (corrupt)
        ret     nz                      ; corrupt
        xor     a
        ld      (t_kind), a             ; kind 0: new
        ld      hl, 0
        ld      (t_oldstart), hl
        ld      (t_oldsec), hl
        jr      fa_size
fa_old:
        ; keep the stored case on replace
        ld      hl, ent16
        ld      de, FS2PB + PB_NAME
        ld      bc, 10
        ldir
        call    ent_isdir
        jp      nz, fa_bad              ; a directory
        ld      hl, (e_blk)
        ld      (t_svblk), hl           ; old slot block
        ld      a, (e_off)
        ld      (t_svoff), a
        ld      hl, (ent16 + 10)
        ld      (t_oldstart), hl
        ld      hl, (ent16 + 12)
        ; old sectors = ceil(size/256)
        ld      a, l
        ld      l, h
        ld      h, 0
        or      a
        jr      z, fa_oldsec
        inc     hl
fa_oldsec:
        ld      (t_oldsec), hl
        ld      a, 2
        ld      (t_kind), a             ; replace default
fa_size:
        ld      a, (FS2PB + PB_FLAG)
        and     2
        jr      nz, fa_max
        call    size_to_sec
        ret     c
        ld      (t_sec), hl             ; wanted sectors
        ld      a, (t_kind)
        or      a
        jr      z, fa_fresh
        ld      a, (FS2PB + PB_FLAG)
        and     1
        jr      nz, fa_noreuse
        ; reuse when it fits
        ld      hl, (t_sec)
        ld      de, (t_oldsec)
        call    cmp_hl_de
        jr      c, fa_reuse
        jr      z, fa_reuse
        jr      fa_fresh                ; kind 2 replace
fa_reuse:
        ld      a, 1
        ld      (t_kind), a
        ld      hl, (t_oldstart)
        ld      (t_start), hl
        jr      fa_slot_old
fa_noreuse:
        ld      a, 3
        ld      (t_kind), a
        jr      fa_fresh
fa_max:
        ld      a, (t_kind)
        or      a
        jr      z, fa_maxgo
        ld      a, 3                     ; keep old readable
        ld      (t_kind), a
fa_maxgo:
        call    alloc_largest
        ret     c
        ld      (t_start), hl
        ld      (t_sec), de
        jr      fa_slot
fa_fresh:
        ld      hl, (t_sec)
        ld      a, h
        or      l
        jr      z, fa_zero
        call    alloc_extent
        ret     c
        ld      (t_start), hl
        jr      fa_slot
fa_zero:
        ld      hl, (v_dstart)          ; zero-size: no
        ld      (t_start), hl           ; extent, start at
                                        ; the data area
                                        ; (NEWFILE rule)
fa_slot:
        ld      a, (t_kind)
        cp      2
        jr      z, fa_slot_old          ; reuse old slot
        ; new slot: total cap first
        call    count_total
        ret     c
        ld      de, 127
        call    cmp_hl_de
        jr      nc, fa_full              ; total >= 127
        call    free_slot
        jr      nc, fa_state
        or      a
        jp      nz, fa_full             ; corrupt
        ld      hl, (w_dir)
        ld      a, h
        or      l
        jp      z, fa_full              ; root full
        call    grow_dir                ; 15 -> 31 -> 63
        jp      c, fa_full
        call    set_pb_dir_w            ; PB_DIR = new head
        call    free_slot
        jp      c, fa_full
        jr      fa_state
fa_slot_old:
        ld      hl, (t_svblk)
        ld      (e_blk), hl
        ld      a, (t_svoff)
        ld      (e_off), a
fa_state:
        ld      a, 1
        ld      (st_state), a
        ld      hl, (w_dir)
        ld      (st_dir), hl
        ld      hl, (e_blk)
        ld      (st_eblk), hl
        ld      a, (e_off)
        ld      (st_eoff), a
        ld      hl, (t_start)
        ld      (st_start), hl
        ld      (FS2PB + PB_START), hl
        ld      hl, 0
        ld      (FS2PB + PB_START + 2), hl
        ld      hl, (t_sec)
        ld      (st_rsec), hl
        ; PB_SIZE = reserved bytes
        ld      (FS2PB + PB_SIZE + 1), hl
        xor     a
        ld      (FS2PB + PB_SIZE), a
        ld      (FS2PB + PB_SIZE + 3), a
        ld      hl, (t_oldstart)
        ld      (st_oldstart), hl
        ld      hl, (t_oldsec)
        ld      (st_oldsec), hl
        ld      a, (t_kind)
        ld      (st_kind), a
        ld      hl, (t_start)
        ld      de, (t_sec)
        or      a
        ret
fa_full:
        ; give the fresh extent back
        ld      hl, (t_start)
        ld      de, (t_sec)
        call    free_extent
fa_bad:
        scf
        ret

; COMMIT: PB_SIZE = exact bytes, PB_LOAD = load addr.
f1_commit:
        ld      a, (st_state)
        cp      1
        jp      nz, fa_bad
        call    v_open
        ret     c
        call    norm_name
        ret     c
        call    name_reserved
        ret     c
        ld      hl, (FS2PB + PB_LOAD)
        inc     hl
        ld      a, h
        or      l
        jp      z, fa_bad               ; load FFFF reserved
        call    size_to_sec
        ret     c
        ld      (t_sec), hl             ; used sectors
        ld      de, (st_rsec)
        call    cmp_hl_de
        jr      c, fc_fits
        jr      z, fc_fits
        jp      fa_bad                  ; over reservation
fc_fits:
        ; kind 3: locate the old entry before writing
        ld      a, (st_kind)
        cp      3
        jr      nz, fc_write
        ld      hl, (st_dir)
        ld      (w_dir), hl
        call    find_in_dir
        jr      c, fc_write             ; old already gone
        ld      hl, (e_blk)
        ld      (t_svblk), hl
        ld      a, (e_off)
        ld      (t_svoff), a
fc_write:
        ; build ent16
        ld      hl, ent16
        ld      b, 16
        call    zero_hl_b
        ld      hl, FS2PB + PB_NAME
        ld      de, ent16
        ld      bc, 10
        ldir
        ld      hl, (st_start)
        ld      (ent16 + 10), hl
        ld      hl, (FS2PB + PB_SIZE)
        ld      (ent16 + 12), hl
        ld      hl, (FS2PB + PB_LOAD)
        ld      (ent16 + 14), hl
        ld      hl, (st_eblk)
        ld      (e_blk), hl
        ld      a, (st_eoff)
        ld      (e_off), a
        call    write_slot
        ret     c
        xor     a
        ld      (st_state), a
        ; free the reservation tail
        ld      hl, (st_rsec)
        ld      de, (t_sec)
        or      a
        sbc     hl, de
        ld      a, h
        or      l
        jr      z, fc_old
        ex      de, hl                  ; de = tail sectors
        ld      hl, (st_start)
        push    de
        ld      de, (t_sec)
        add     hl, de
        pop     de
        call    free_extent
        ret     c
fc_old:
        ld      a, (st_kind)
        cp      1
        jr      z, fc_reuse_tail
        or      a
        ret     z                       ; kind 0: done
        ; kind 2/3: free the old extent whole
        ld      hl, (st_oldstart)
        ld      de, (st_oldsec)
        call    free_extent
        ret     c
        ld      a, (st_kind)
        cp      3
        ret     nz
        ; clear the old entry if it is not the new slot
        ld      hl, (t_svblk)
        ld      de, (st_eblk)
        or      a
        sbc     hl, de
        jr      nz, fc_clear_old
        ld      a, (t_svoff)
        ld      hl, st_eoff
        cp      (hl)
        ret     z
fc_clear_old:
        ld      hl, (t_svblk)
        ld      (e_blk), hl
        ld      a, (t_svoff)
        ld      (e_off), a
        jp      clear_slot
fc_reuse_tail:
        ; free from start+used to old end (the part of
        ; the old extent past the reservation tail,
        ; already freed above, is included by starting
        ; at start+rsec)
        ld      hl, (st_oldsec)
        ld      de, (st_rsec)
        or      a
        sbc     hl, de
        ld      a, h
        or      l
        ret     z
        ret     c
        ex      de, hl
        ld      hl, (st_start)
        push    de
        ld      de, (st_rsec)
        add     hl, de
        pop     de
        jp      free_extent

; DELETE: file only (directories via RMDIR).
f1_delete:
        ld      a, 1
        call    svc_open
        ret     c
        call    find_in_dir
        ret     c
        call    ent_isdir
        jp      nz, fa_bad
        ld      hl, (ent16 + 10)
        ld      (t_start), hl
        ld      hl, (ent16 + 12)
        ld      a, l
        ld      l, h
        ld      h, 0
        or      a
        jr      z, fd_sec
        inc     hl
fd_sec:
        ld      (t_sec), hl
        call    clear_slot
        ret     c
        ld      hl, (t_start)
        ld      de, (t_sec)
        jp      free_extent

; MKDIR: parent must be the root (one level only; a
; second level is an explicit error).
f1_mkdir:
        ld      a, 1
        call    svc_open
        ret     c
        ld      hl, (w_dir)
        ld      a, h
        or      l
        jp      nz, fa_bad              ; second level
        ld      a, 2                   ; creation: exact only
        ld      (f_fold), a
        call    find_in_dir
        jp      nc, fa_bad              ; exists
        inc     a                       ; test A keeping
        dec     a                       ; the carry (corrupt)
        ret     nz
        call    count_total
        ret     c
        ld      de, 127
        call    cmp_hl_de
        jp      nc, fa_bad
        call    free_slot
        ret     c
        ld      hl, (e_blk)
        ld      (t_svblk), hl
        ld      a, (e_off)
        ld      (t_svoff), a
        ld      hl, 1
        call    alloc_extent
        ret     c
        ld      (t_start), hl
        ; subdirectory block: header + empty entries
        ld      hl, DIRBUF
        call    zero256
        ld      hl, mg_tsd1
        ld      de, DIRBUF
        ld      bc, 4
        ldir
        ld      a, 1
        ld      (DIRBUF + 4), a
        ld      de, (t_start)
        call    wr_dir
        jr      c, fm_rollback
        ; root entry
        ld      hl, ent16
        ld      b, 16
        call    zero_hl_b
        ld      hl, FS2PB + PB_NAME
        ld      de, ent16
        ld      bc, 10
        ldir
        ld      hl, (t_start)
        ld      (ent16 + 10), hl
        ld      (FS2PB + PB_START), hl
        ld      hl, 256
        ld      (ent16 + 12), hl
        ld      (FS2PB + PB_SIZE), hl
        ld      hl, 0ffffh
        ld      (ent16 + 14), hl
        ld      hl, 0
        ld      (FS2PB + PB_START + 2), hl
        ld      (FS2PB + PB_SIZE + 2), hl
        ld      (FS2PB + PB_MTIME), hl
        ld      (FS2PB + PB_MTIME + 2), hl
        ld      (FS2PB + PB_LOAD), hl
        ld      a, 1
        ld      (FS2PB + PB_ATTR), a
        ld      hl, (t_svblk)
        ld      (e_blk), hl
        ld      a, (t_svoff)
        ld      (e_off), a
        call    write_slot
        ret     nc
fm_rollback:
        push    af
        ld      hl, (t_start)
        ld      de, 1
        call    free_extent
        pop     af
        scf
        ret

; RMDIR: empty subdirectory of the root only.
f1_rmdir:
        ld      a, 1
        call    svc_open
        ret     c
        ld      hl, (w_dir)
        ld      a, h
        or      l
        jp      nz, fa_bad
        call    find_in_dir
        ret     c
        call    ent_isdir
        jp      z, fa_bad               ; not a directory
        ld      hl, (ent16 + 10)
        ld      (t_start), hl
        ld      hl, (e_blk)
        ld      (t_svblk), hl
        ld      a, (e_off)
        ld      (t_svoff), a
        ld      hl, (t_start)
        ld      (w_dir), hl
        ld      hl, cb_count
        ld      (t_ptr), hl
        call    scan_dir
        ret     c
        ld      hl, (t_cnt)
        ld      a, h
        or      l
        jp      nz, fa_bad              ; not empty
        ld      a, (t_dirblk)           ; header blocks
        ld      hl, (ent16 + 12)        ; must match the
        cp      h                       ; root entry size
        jp      nz, fa_bad
        ld      a, l
        or      a
        jp      nz, fa_bad
        ld      hl, (t_svblk)
        ld      (e_blk), hl
        ld      a, (t_svoff)
        ld      (e_off), a
        call    clear_slot
        ret     c
        ld      hl, (t_start)
        ld      a, (t_dirblk)
        ld      e, a
        ld      d, 0
        jp      free_extent

; LINK: no hard links in FS1 (explicit refusal).
f1_link:
        scf
        ret

        ENDIF
        IF      NOT DEFINED FS1_UTL AND NOT DEFINED FS1_WRT
; ---- PATH ----
; Grammar: [FD0:|RD0:|RD1:] [/] [component [/ comp]]
; One level: at most a directory and a file.  A third
; component, a component over 10 characters, or a
; backslash separator is an explicit error (A = 1).
; PB_DIR in = cwd (0 = root), out = parent head;
; PB_NAME = last component; PB_FLAG bit0 exists /
; bit1 directory / bit2 trailing slash.  Carry set =
; absent (A = 0, PB filled for creation) or error
; (A = 1).  No component / "." names the starting
; directory itself; ".." names the parent (root).
f1_path:
        ld      hl, (FS2PB + PB_PTR)
        ld      (p_ptr), hl
        xor     a
        ld      (p_trail), a
        ; drive prefix?
        ld      hl, (p_ptr)
        ld      a, (hl)
        call    upcase_a
        ld      c, a
        inc     hl
        ld      a, (hl)
        call    upcase_a
        cp      'D'
        jr      nz, fp_nodrive
        inc     hl
        ld      a, (hl)
        sub     '0'
        cp      2
        jr      nc, fp_nodrive
        ld      e, a
        inc     hl
        ld      a, (hl)
        cp      ':'
        jr      nz, fp_nodrive
        ld      a, c
        cp      'R'
        jr      z, fp_rd
        cp      'F'
        jp      nz, fp_bad              ; HD0: no device
        ld      a, e
        or      a
        jp      nz, fp_bad              ; FD1: no device
        xor     a
        jr      fp_setdrv
fp_rd:
        ld      a, e
        inc     a
fp_setdrv:
        ld      (FS2PB + PB_DRV), a
        inc     hl
        ld      (p_ptr), hl
fp_nodrive:
        call    v_open
        ret     c
        ld      hl, (p_ptr)
        ld      a, (hl)
        cp      '/'
        jr      z, fp_root
        call    validate_dir            ; cwd
        ret     c
        jr      fp_cur
fp_root:
        ld      hl, 0
        ld      (w_dir), hl
fp_cur:
        ld      hl, (w_dir)
        ld      (p_cur), hl
        call    path_component
        jr      c, fp_nocomp
        ; more path after this component?
        ld      hl, (p_ptr)
        ld      a, (hl)
        or      a
        jr      z, fp_last
        ; intermediate component: "." / ".." / subdir
        call    is_dotname
        jr      nz, fp_inter_dir
        cp      2
        jr      nz, fp_comp2            ; "." stays
        ld      hl, 0
        ld      (p_cur), hl             ; ".." to root
        jr      fp_comp2
fp_inter_dir:
        ld      hl, (p_cur)
        ld      a, h
        or      l
        jp      nz, fp_bad              ; already in subdir
        ld      hl, 0
        ld      (w_dir), hl
        call    find_in_dir
        jp      c, fp_bad
        call    ent_isdir
        jp      z, fp_bad               ; not a directory
        ld      hl, (ent16 + 10)
        ld      (p_cur), hl
fp_comp2:
        call    path_component
        jr      c, fp_nocomp2
        ld      hl, (p_ptr)
        ld      a, (hl)
        or      a
        jp      nz, fp_bad              ; third component
        jr      fp_last
fp_nocomp:
        ld      a, (p_bad)
        or      a
        jp      nz, fp_bad
        ; target is the starting directory itself
        ld      hl, (p_cur)
        ld      (w_dir), hl
        call    set_pb_dir_w
        ld      hl, FS2PB + PB_NAME
        ld      b, 16
        call    pad_sp
        ld      a, '.'
        ld      (FS2PB + PB_NAME), a
        ld      hl, (p_cur)
        ld      (FS2PB + PB_START), hl
        ld      hl, 0
        ld      (FS2PB + PB_START + 2), hl
        ld      b, 3
        jr      fp_trailchk
fp_nocomp2:
        ld      a, (p_bad)
        or      a
        jp      nz, fp_bad
        ; "DIR/" form: the intermediate directory itself
        ld      hl, (p_cur)
        ld      a, h
        or      l
        jr      z, fp_nocomp            ; root form
        ; name it by ENUM-ing the root for its start:
        ; simpler, report "." with parent = itself;
        ; consumers resolve "." through PB_DIR
        jr      fp_nocomp
fp_last:
        ld      hl, (p_cur)
        ld      (w_dir), hl
        call    set_pb_dir_w
        call    find_in_dir
        jr      c, fp_absent
        ld      b, 1
        call    ent_isdir
        jr      z, fp_trailchk
        set     1, b
fp_trailchk:
        ld      a, (p_trail)
        or      a
        jr      z, fp_store
        set     2, b
        bit     1, b
        jr      nz, fp_store
        ld      a, b
        ld      (FS2PB + PB_FLAG), a
        ld      a, 1
        scf
        ret
fp_store:
        ld      a, b
        ld      (FS2PB + PB_FLAG), a
        or      a
        ret
fp_absent:
        or      a
        jp      nz, fp_bad              ; corrupt
        ; /SHARE fallback for a root dot-name
        ld      hl, (FS2PB + PB_DIR)
        ld      a, h
        or      l
        jr      nz, fp_absent2
        call    share_try
        jr      c, fp_absent2
        ld      b, 1
        call    ent_isdir
        jr      z, fp_trailchk
        set     1, b
        jr      fp_trailchk
fp_absent2:
        ld      a, (p_trail)
        add     a, a
        add     a, a
        ld      (FS2PB + PB_FLAG), a
        xor     a
        scf
        ret
fp_bad:
        ld      a, 1
        scf
        ret

; path_component: next component at (p_ptr) into
; PB_NAME (10 chars max, case preserved, validated);
; (p_ptr) advances past it and any slashes, (p_trail)
; records a trailing slash at end of string.  Carry
; set = no component (end) or malformed ((p_bad) = 1).
path_component:
        xor     a
        ld      (p_bad), a
        ld      hl, (p_ptr)
pc_skip:
        ld      a, (hl)
        cp      '/'
        jr      nz, pc_have
        inc     hl
        jr      pc_skip
pc_have:
        or      a
        jr      z, pc_end
        ld      (p_ptr), hl
        ld      de, FS2PB + PB_NAME
        ld      b, 10
pc_copy:
        ld      a, (hl)
        or      a
        jr      z, pc_pad
        cp      '/'
        jr      z, pc_pad
        ld      a, b
        or      a
        jr      z, pc_bad                ; over 10 chars
        ld      a, (hl)
        ld      (de), a
        inc     hl
        inc     de
        dec     b
        jr      pc_copy
pc_pad:
        ld      (p_ptr), hl
        ld      a, b
        or      a
        jr      z, pc_tail
        ex      de, hl
        call    pad_sp
        ex      de, hl
pc_tail:
        ld      hl, FS2PB + PB_NAME + 10
        ld      b, 6
        call    pad_sp
        call    norm_name
        jr      c, pc_bad
        ld      hl, (p_ptr)
        xor     a
        ld      (p_trail), a
pc_adv:
        ld      a, (hl)
        cp      '/'
        jr      nz, pc_advdone
        ld      a, 1
        ld      (p_trail), a
        inc     hl
        jr      pc_adv
pc_advdone:
        ld      (p_ptr), hl
        ld      a, (hl)
        or      a
        jr      z, pc_ret
        xor     a
        ld      (p_trail), a
pc_ret:
        or      a
        ret
pc_end:
        scf
        ret
pc_bad:
        ld      a, 1
        ld      (p_bad), a
        scf
        ret

        ENDIF
        IF      DEFINED FS1_UTL
; ---- ENUM ----
; PB dir / start index / capacity / buffer -> 32-byte
; synthetic entries; PB_SIZE = returned count,
; PB_START = next index (0FFFFh at end), PB_FLAG bit0
; = more remain, PB_MTIME = free blocks LE32.
f1_enum:
        call    v_open
        ret     c
        call    validate_dir
        ret     c
        ld      hl, (FS2PB + PB_START)
        ld      (t_skip), hl
        ld      hl, (FS2PB + PB_SIZE)
        ld      (t_cap), hl
        ld      hl, (FS2PB + PB_PTR)
        ld      (t_buf), hl
        ld      hl, 0
        ld      (t_idx), hl
        ld      (t_out), hl
        xor     a
        ld      (t_dirflag), a
        ld      hl, cb_enum
        ld      (t_ptr), hl
        call    scan_dir
        jr      c, fe_maybe
        jr      fe_done
fe_maybe:
        inc     a                       ; test A keeping
        dec     a                       ; the carry (corrupt)
        ret     nz                      ; corrupt
fe_done:
        call    free_blocks
        ld      (FS2PB + PB_MTIME), hl
        ld      hl, 0
        ld      (FS2PB + PB_MTIME + 2), hl
        ld      hl, (t_out)
        ld      (FS2PB + PB_SIZE), hl
        ld      hl, 0
        ld      (FS2PB + PB_SIZE + 2), hl
        ; next index: t_idx when output filled the
        ; capacity and more may remain, else FFFFh.
        ; cb_enum stops the scan when capacity fills
        ; with t_idx already past the emitted entry.
        ld      a, (t_dirflag)
        or      a
        jr      z, fe_end
        ld      hl, (t_idx)
        ld      (FS2PB + PB_START), hl
        ld      a, 1
        ld      (FS2PB + PB_FLAG), a
        jr      fe_ret
fe_end:
        ld      hl, 0ffffh
        ld      (FS2PB + PB_START), hl
        xor     a
        ld      (FS2PB + PB_FLAG), a
fe_ret:
        ld      hl, 0
        ld      (FS2PB + PB_START + 2), hl
        or      a
        ret

; cb_enum: emit live entries from index (t_skip),
; up to (t_cap); stop the scan when full.
cb_enum:
        ld      a, (hl)
        or      a
        ret     z
        push    hl
        ld      hl, (t_idx)
        inc     hl
        ld      (t_idx), hl
        dec     hl
        ld      de, (t_skip)
        or      a
        sbc     hl, de
        pop     hl
        jr      nc, cbe_emit
        or      a                       ; before skip: go on
        ret
cbe_emit:
        push    hl
        ld      hl, (t_out)
        ld      de, (t_cap)
        call    cmp_hl_de
        pop     hl
        jr      nc, cbe_full
        ; copy entry to ent16, build ent32, emit
        push    hl
        ld      de, ent16
        call    ldir16
        call    ent_to_pb
        ld      hl, ent32
        ld      de, (t_buf)
        ld      bc, 32
        ldir
        ld      (t_buf), de
        ld      hl, (t_out)
        inc     hl
        ld      (t_out), hl
        pop     hl
        ; full now? stop so next index is exact, but
        ; only when the caller gave a nonzero capacity
        ld      hl, (t_out)
        ld      de, (t_cap)
        call    cmp_hl_de
        jr      nc, cbe_full
        or      a                       ; continue scan
        ret
cbe_full:
        ld      a, 1
        ld      (t_dirflag), a          ; more may remain
        scf
        ret

; ---- RENAME ----
; Old PB name/dir, new name at PB_PTR (16 bytes),
; new parent PB_DIR2.  Directories rename within the
; root only; files may move root <-> subdirectory.
f1_rename:
        ld      a, 1
        call    svc_open
        ret     c
        call    find_in_dir
        ret     c
        ld      hl, (e_blk)
        ld      (t_svblk), hl
        ld      a, (e_off)
        ld      (t_svoff), a
        ld      hl, ent16
        ld      de, namesave
        call    ldir16                  ; saved entry
        ; new name
        ld      hl, (FS2PB + PB_PTR)
        ld      de, FS2PB + PB_NAME
        call    ldir16
        call    norm_name
        ret     c
        call    name_reserved
        ret     c
        ; new parent
        ld      hl, FS2PB + PB_DIR2
        call    validate_dir_at
        ret     c
        ; directory: new parent must be root
        ld      hl, namesave + 14
        ld      a, (hl)
        inc     hl
        and     (hl)
        cp      0ffh
        jr      nz, fr_file
        ld      hl, (w_dir)
        ld      a, h
        or      l
        jp      nz, fa_bad
fr_file:
        call    find_in_dir
        jr      c, fr_absent
        ; case-only rename: folded match is itself
        ld      hl, (e_blk)
        ld      de, (t_svblk)
        or      a
        sbc     hl, de
        jp      nz, fa_bad              ; new name exists
        ld      a, (e_off)
        ld      hl, t_svoff
        cp      (hl)
        jp      nz, fa_bad
        jr      fr_destok
fr_absent:
        inc     a                       ; test A keeping
        dec     a                       ; the carry (corrupt)
        ret     nz
fr_destok:
        call    free_slot
        jr      nc, fr_write
        inc     a                       ; test A keeping
        dec     a                       ; the carry (corrupt)
        ret     nz                      ; corrupt
        ld      hl, (w_dir)
        ld      a, h
        or      l
        jp      z, fa_bad               ; root full
        call    grow_dir                ; 15 -> 31 -> 63
        ret     c
        ld      hl, (w_dir)
        ld      (FS2PB + PB_DIR2), hl    ; new dest head
        ld      hl, 0
        ld      (FS2PB + PB_DIR2 + 2), hl
        call    free_slot
        ret     c
fr_write:
        ; write saved entry under the new name
        ld      hl, namesave
        ld      de, ent16
        call    ldir16
        ld      hl, FS2PB + PB_NAME
        ld      de, ent16
        ld      bc, 10
        ldir
        call    write_slot
        ret     c
        ld      hl, (t_svblk)
        ld      (e_blk), hl
        ld      a, (t_svoff)
        ld      (e_off), a
        jp      clear_slot

; ---- REBUILD ----
; PB_PTR = 1024-byte work buffer (bitmap + extent
; table).  Recompute the TOSF index from the live
; entries (root + subdirectory blocks + files).
; All validation happens before the index write;
; corruption refuses with no write.  More than 62
; free extents: the first 62 are registered and the
; rest leaks until a delete merges (documented).
; PB_MTIME out = free blocks.
f1_rebuild:
        call    v_open
        ret     c
        ld      hl, (FS2PB + PB_PTR)
        ld      (t_buf), hl
        ld      b, 0
        call    zero_hl_b
        ld      hl, (t_buf)
        ld      de, 256
        add     hl, de
        ld      b, 0
        call    zero_hl_b
        ld      hl, (t_buf)
        ld      de, 512
        add     hl, de
        ld      b, 0
        call    zero_hl_b
        ld      hl, (t_buf)
        ld      de, 768
        add     hl, de
        ld      b, 0
        call    zero_hl_b
        ; mark live extents: root walk with cb_mark,
        ; which recurses into subdirectories
        ld      hl, 0
        ld      (w_dir), hl
        ld      (t_cnt), hl             ; total count
        xor     a
        ld      (t_dirflag), a          ; corruption flag
        ld      hl, cb_mark_root
        ld      (t_ptr), hl
        call    scan_dir
        jr      c, frb_maybe
        jr      frb_build
frb_maybe:
        inc     a                       ; test A keeping
        dec     a                       ; the carry (corrupt)
        ret     nz
        ld      a, (t_dirflag)
        or      a
        jp      nz, frb_corrupt
        jr      frb_build
frb_build:
        ; build extent list in IDXBUF from the bitmap
        ld      hl, IDXBUF
        call    zero256
        ld      hl, mg_tosf
        ld      de, IDXBUF
        ld      bc, 4
        ldir
        xor     a
        ld      (IDXBUF + 4), a
        ld      hl, (v_dstart)
        ld      (t_blk), hl             ; scan position
        ld      hl, 0
        ld      (t_free), hl
frb_scan:
        ld      hl, (t_blk)
        ld      de, (v_cap)
        call    cmp_hl_de
        jr      nc, frb_write
        call    bit_test
        jr      nz, frb_used
        ; free run start
        ld      hl, (t_blk)
        ld      (t_start), hl
frb_run:
        ld      hl, (t_blk)
        inc     hl
        ld      (t_blk), hl
        ld      de, (v_cap)
        call    cmp_hl_de
        jr      nc, frb_emit
        call    bit_test
        jr      z, frb_run
frb_emit:
        ld      hl, (t_blk)
        ld      de, (t_start)
        or      a
        sbc     hl, de                  ; run length
        push    hl
        ld      de, (t_free)
        add     hl, de
        ld      (t_free), hl
        pop     hl
        ld      a, (IDXBUF + 4)
        cp      62
        jr      nc, frb_scan            ; leak the rest
        inc     a
        ld      (IDXBUF + 4), a
        dec     a
        add     a, a
        add     a, a
        ld      e, a
        ld      d, 0
        push    hl
        ld      hl, IDXBUF + 8
        add     hl, de
        ex      de, hl
        ld      hl, (t_start)
        ex      de, hl
        ld      (hl), e
        inc     hl
        ld      (hl), d
        inc     hl
        pop     de
        ld      (hl), e
        inc     hl
        ld      (hl), d
        jr      frb_scan
frb_used:
        ld      hl, (t_blk)
        inc     hl
        ld      (t_blk), hl
        jr      frb_scan
frb_write:
        call    idx_save
        ret     c
        ld      hl, (t_free)
        ld      (FS2PB + PB_MTIME), hl
        ld      hl, 0
        ld      (FS2PB + PB_MTIME + 2), hl
        or      a
        ret

; bit_test: block (t_blk) -> nz when marked occupied.
; Bitmap at (t_buf), bit = block number.
bit_test:
        ld      hl, (t_blk)
        ld      a, l
        and     7
        ld      c, a
        srl     h
        rr      l
        srl     h
        rr      l
        srl     h
        rr      l                       ; hl = byte index
        ld      de, (t_buf)
        add     hl, de
        ld      a, (hl)
        ld      b, c
        inc     b
bt_lp:
        dec     b
        jr      z, bt_done
        srl     a
        jr      bt_lp
bt_done:
        and     1
        ret

; bit_set_range: mark [t_start, t_start+t_sec).
; Carry = overlap / out of range (corruption).
bit_set_range:
        ld      hl, (t_sec)
        ld      a, h
        or      l
        ret     z
        ld      hl, (t_start)
        ld      de, (v_dstart)
        call    cmp_hl_de
        jr      c, bsr_bad
        ld      hl, (t_start)
        ld      de, (t_sec)
        add     hl, de
        jr      c, bsr_bad
        ld      de, (v_cap)
        call    cmp_hl_de
        jr      c, bsr_ok
        jr      z, bsr_ok
        jr      bsr_bad
bsr_ok:
        ld      hl, (t_start)
        ld      (t_blk), hl
bsr_lp:
        call    bit_test
        jr      nz, bsr_bad             ; overlap
        ; set the bit
        ld      hl, (t_blk)
        ld      a, l
        and     7
        ld      c, a
        srl     h
        rr      l
        srl     h
        rr      l
        srl     h
        rr      l
        ld      de, (t_buf)
        add     hl, de
        ld      a, 1
        ld      b, c
        inc     b
bsr_sh:
        dec     b
        jr      z, bsr_or
        add     a, a
        jr      bsr_sh
bsr_or:
        or      (hl)
        ld      (hl), a
        ld      hl, (t_blk)
        inc     hl
        ld      (t_blk), hl
        ld      hl, (t_sec)
        dec     hl
        ld      (t_sec), hl
        ld      a, h
        or      l
        jr      nz, bsr_lp
        or      a
        ret
bsr_bad:
        ld      a, 1
        scf
        ret

; cb_mark_root: mark one root entry; directories
; recurse into their block.  Corruption is recorded
; in (t_dirflag) and stops the scan; f1_rebuild
; checks the flag before writing anything.
cb_mark_root:
        ld      a, (hl)
        or      a
        ret     z
        push    hl
        ld      hl, (t_cnt)
        inc     hl
        ld      (t_cnt), hl
        ld      de, 128
        call    cmp_hl_de
        pop     hl
        jp      nc, cbm_bad             ; over 127 total
        push    hl
        ld      de, 10
        add     hl, de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      (t_start), de
        inc     hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        inc     hl
        ld      a, (hl)
        inc     hl
        and     (hl)
        pop     hl
        cp      0ffh
        jr      z, cbm_dir
        ; file: sectors = ceil(size/256)
        ex      de, hl
        ld      a, l
        ld      l, h
        ld      h, 0
        or      a
        jr      z, cbm_sec
        inc     hl
cbm_sec:
        ld      (t_sec), hl
        call    bit_set_range
        jr      c, cbm_bad
        or      a
        ret
cbm_bad:
        ld      a, 1
        ld      (t_dirflag), a
        scf
        ret
cbm_dir:
        ld      a, e                    ; size must be
        or      a                       ; 256 / 512 / 1024
        jp      nz, cbm_bad
        ld      a, d
        cp      1
        jr      z, cbm_sz
        cp      2
        jr      z, cbm_sz
        cp      4
        jp      nz, cbm_bad
cbm_sz:
        ld      (t_sec), a
        xor     a
        ld      (t_sec + 1), a
        push    de                      ; expected blocks
        call    bit_set_range
        pop     de
        jr      c, cbm_bad
        ; recurse into the subdirectory, saving the
        ; root scan state (block, blocks-left, entry
        ; offset, callback) and reloading the root
        ; block into DIRBUF afterwards
        push    de                      ; expected blocks
        ld      hl, (t_blk)
        push    hl
        ld      a, (t_tmp2)
        push    af
        ld      a, (e_off)
        push    af
        ld      hl, (t_start)
        ld      (w_dir), hl
        ld      hl, cb_mark_sub
        ld      (t_ptr), hl
        call    scan_dir
        pop     af
        ld      (e_off), a
        pop     af
        ld      (t_tmp2), a
        pop     hl
        ld      (t_blk), hl
        pop     de
        ld      a, (t_dirblk)           ; header blocks
        cp      d                       ; must match size
        jp      nz, cbm_bad
        ld      hl, cb_mark_root
        ld      (t_ptr), hl
        ld      hl, 0
        ld      (w_dir), hl
        ld      de, (t_blk)
        call    rd_dir
        jr      c, cbm_bad
        ld      a, (t_dirflag)
        or      a
        jr      nz, cbm_stop
        or      a
        ret
cbm_stop:
        scf
        ret
cb_mark_sub:
        ld      a, (hl)
        or      a
        ret     z
        push    hl
        ld      hl, (t_cnt)
        inc     hl
        ld      (t_cnt), hl
        ld      de, 128
        call    cmp_hl_de
        pop     hl
        jp      nc, cbm_bad
        push    hl
        ld      de, 10
        add     hl, de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      (t_start), de
        inc     hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        inc     hl
        ld      a, (hl)
        inc     hl
        and     (hl)
        pop     hl
        cp      0ffh
        jp      z, cbm_bad               ; nested directory
        ex      de, hl
        ld      a, l
        ld      l, h
        ld      h, 0
        or      a
        jr      z, cbms_sec
        inc     hl
cbms_sec:
        ld      (t_sec), hl
        call    bit_set_range
        jp      c, cbm_bad
        or      a
        ret
frb_corrupt:
        ld      a, 1
        scf
        ret

        ENDIF
        IF      DEFINED FS1_UTL
; ---- FORMAT ----
; PB drive; PB_SIZE low word = total override (0 =
; MINFO total).  Writes descriptor, empty root, TOSF
; index (one extent), TSF1 superblock.  Destructive;
; the caller owns confirmation (FSUTIL / COPY -r on
; an empty destination / host tool).
f1_format:
        ld      a, (FS2PB + PB_DRV)
        cp      3
        jp      nc, fa_bad
        ld      (v_drv), a
        ld      hl, (FS2PB + PB_SIZE)
        ld      a, h
        or      l
        jr      nz, ff_total
        ld      a, (v_drv)
        ld      hl, DIRBUF
        call    C_MINFO2
        ld      hl, (DIRBUF + 10)
        ld      a, h
        or      l
        jr      nz, ff_total
        ld      a, (v_drv)
        or      a
        jp      nz, fa_bad
        ld      hl, 1280
ff_total:
        ld      (v_cap), hl
        ld      a, (v_drv)
        or      a
        ld      hl, 40
        jr      z, ff_idx
        ld      l, 8
ff_idx:
        ld      (v_idx), hl
        ld      a, (v_drv)
        or      a
        ld      hl, 48
        jr      z, ff_ds
        ld      l, 10
ff_ds:
        ld      (v_dstart), hl
        ld      de, (v_cap)
        call    cmp_hl_de               ; dstart < cap?
        jp      nc, fa_bad
        ; zero root blocks + reserved (FD 32..47,
        ; RAMDISK 0..7; index/super written below)
        call    root_base
        ld      (t_blk), hl
        ld      a, (v_drv)
        or      a
        ld      b, 16
        jr      z, ff_zlp
        ld      b, 8
ff_zlp:
        push    bc
        ld      hl, DIRBUF
        call    zero256
        ld      de, (t_blk)
        call    wr_dir
        pop     bc
        ret     c
        ld      hl, (t_blk)
        inc     hl
        ld      (t_blk), hl
        djnz    ff_zlp
        ; descriptor block
        ld      hl, DIRBUF
        call    zero256
        ld      hl, mg_tosd
        ld      de, DIRBUF
        ld      bc, 4
        ldir
        ld      a, 3
        ld      (DIRBUF + 4), a
        ld      a, 8
        ld      (DIRBUF + 5), a
        ld      hl, (v_cap)
        ld      (DIRBUF + 6), hl
        ld      (DIRBUF + 10), hl
        ld      hl, (v_dstart)
        ld      (DIRBUF + 8), hl
        ld      hl, (v_idx)
        ld      (DIRBUF + 12), hl
        ld      a, 7
        ld      (DIRBUF + 14), a
        call    root_base
        ex      de, hl
        call    wr_dir
        ret     c
        ; superblock
        ld      hl, IDXBUF
        call    zero256
        ld      hl, mg_tsf1
        ld      de, IDXBUF
        ld      bc, 4
        ldir
        ld      a, 1
        ld      (IDXBUF + 4), a
        ld      hl, (v_cap)
        ld      (IDXBUF + 8), hl
        ld      hl, (v_dstart)
        ld      (IDXBUF + 10), hl
        ld      de, (v_idx)
        inc     de
        call    wr_idx
        ret     c
        ; free index: one extent over the data area
        ld      hl, IDXBUF
        call    zero256
        ld      hl, mg_tosf
        ld      de, IDXBUF
        ld      bc, 4
        ldir
        ld      a, 1
        ld      (IDXBUF + 4), a
        ld      hl, (v_dstart)
        ld      (IDXBUF + 8), hl
        ld      hl, (v_cap)
        ld      de, (v_dstart)
        or      a
        sbc     hl, de
        ld      (IDXBUF + 10), hl
        call    idx_save
        ret     c
        ld      hl, 0
        ld      (FS2PB + PB_DIR), hl
        ld      (FS2PB + PB_DIR + 2), hl
        or      a
        ret

        ENDIF
        IF      NOT DEFINED FS1_UTL AND NOT DEFINED FS1_WRT
; ---- compatibility entries (root only) ----
; compat find: HL = synthetic 16-byte entry at
; DIRBUF+16.  Directories are refused (old interface
; has no directory concept; the entry would look like
; a 256-byte file at load FFFFh).
f1_cfind:
        xor     a
        call    svc_open
        ret     c
        call    find_in_dir
        ret     c
        call    ent_isdir
        jp      nz, fa_bad
        ld      hl, ent16
        ld      de, DIRBUF + 16
        call    ldir16
        ld      hl, DIRBUF + 16
        or      a
        ret

; compat write: retained in the entry table but not
; dispatched (the veneer synthesises compat WRITE
; from ALLOC + record stream + COMMIT, spec 3.7.3);
; explicit refusal here.
f1_cwrite:
        scf
        ret

; compat load: root file to its recorded load address
; (PB_LOAD override when PB_FLAG bit3).  A load into
; the module seat (0D000h) runs a stub from DIRBUF.
f1_cload:
        ld      hl, (FS2PB + PB_LOAD)
        ld      (t_load), hl
        xor     a
        call    svc_open
        ret     c
        call    find_in_dir
        ret     c
        call    ent_isdir
        jp      nz, fa_bad
        ld      hl, (ent16 + 10)
        ld      (t_blk), hl
        ld      bc, (ent16 + 12)
        ld      hl, (ent16 + 14)
        ld      (t_ptr), hl
        ld      a, (FS2PB + PB_FLAG)
        and     8
        jr      z, cl_go
        ld      hl, (t_load)
        ld      (t_ptr), hl
cl_go:
        ld      hl, (t_ptr)
        ld      (FS2PB + PB_LOAD), hl
        ld      a, h
        and     0f0h
        cp      0d0h
        jr      nz, cl_lp
        ; seat load: stub from DIRBUF, tail via IDXBUF
        ld      hl, cl_stub
        ld      de, DIRBUF
        ld      bc, cl_stub_end - cl_stub
        ldir
        ld      de, (t_blk)
        ld      hl, (t_ptr)
        ld      bc, (ent16 + 12)
        ld      a, (v_drv)
        jp      DIRBUF
cl_lp:
        ld      a, b
        or      a
        jr      z, cl_tail
        push    bc
        ld      de, (t_blk)
        ld      hl, (t_ptr)
        call    v_read
        pop     bc
        ret     c
        ld      hl, (t_blk)
        inc     hl
        ld      (t_blk), hl
        ld      hl, (t_ptr)
        inc     h
        ld      (t_ptr), hl
        dec     b
        jr      cl_lp
cl_tail:
        ld      a, c
        or      a
        ret     z
        ld      de, (t_blk)
        call    rd_idx
        ret     c
        ld      hl, IDXBUF
        ld      de, (t_ptr)
        ld      b, 0
        ldir
        or      a
        ret

; cl_stub: relocatable seat-load stub.  In: de =
; start block, hl = dest, bc = bytes, a = drive.
; Reads full sectors direct, tail through IDXBUF.
; IOCS seats preserve bc/de/hl; cur_drv selection for
; RAMDISK mirrors v_rdio with fixed cells.
cl_stub:
        ld      (0e933h + 30), a        ; t_savdrv slot: drv
cl_st_lp:
        ld      a, b
        or      a
        jr      z, cl_st_tail
        push    bc
        push    de
        push    hl
        call    cl_st_read
        pop     hl
        pop     de
        pop     bc
        ret     c
        inc     de
        inc     h
        dec     b
        jr      cl_st_lp
cl_st_tail:
        ld      a, c
        or      a
        ret     z
        push    bc
        push    hl
        ld      hl, 0e700h              ; IDXBUF
        call    cl_st_read
        pop     de
        pop     bc
        ret     c
        ld      hl, 0e700h
        ld      b, 0
        ldir
        or      a
        ret
cl_st_read:                             ; de blk, hl buf
        ld      a, (0e933h + 30)
        or      a
        jp      z, 0e400h + 3 * 15      ; DREAD
        ld      a, (0e904h)
        ld      (0e933h + 31), a
        ld      a, (0e933h + 30)
        ld      (0e904h), a
        call    0e400h + 3 * 24         ; RREAD
        push    af
        ld      a, (0e933h + 31)
        ld      (0e904h), a
        pop     af
        ret
cl_stub_end:
        ENDIF

; Entry stubs for the split build: each module
; refuses the entries the veneer routes elsewhere
; (main = probe/find/path/compat, FS1WRT = the
; write classes, FS1UTL = enum/rename/rebuild/
; format).
        IF      DEFINED FS1_UTL
f1_find:
f1_alloc:
f1_commit:
f1_delete:
f1_mkdir:
f1_rmdir:
f1_link:
f1_path:
f1_cfind:
f1_cwrite:
f1_cload:
fa_bad:
        scf
        ret
        ELSE
        IF      DEFINED FS1_WRT
f1_find:
f1_path:
f1_cfind:
f1_cwrite:
f1_cload:
f1_enum:
f1_rename:
f1_rebuild:
f1_format:
        scf
        ret
        ELSE
f1_alloc:
f1_commit:
f1_delete:
f1_mkdir:
f1_rmdir:
f1_link:
f1_enum:
f1_rename:
f1_rebuild:
f1_format:
fa_bad:
        scf
        ret
        ENDIF
        ENDIF
