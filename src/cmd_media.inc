; cmd_media.inc - TOSD file layer + F/W/R/U/I commands
; (common layer since M7 stage 4; the K command lives in
; cmd_kanji.inc, its pixel writer in kanji_<machine>.inc).
; ---------------------------------------------------------------
; FS1 (roadmap 68, 2026-12-03): the resident layer speaks
; OUROBO/DOS Filesystem ver.0 (spec 3.7) - paged directory,
; TOSF free-extent index, first-fit allocation - and keeps
; the legacy append-only format readable (a legacy FD is
; migrated in place on the first allocating write). The
; design was proven by the 2026-12-02 size spike
; (fs1/spike/, ../dosfs-ver0.md); the X1 shell body outgrew
; the FD system area and rides the two-stage boot at base
; 0x1C00 (roadmap 50, spec 5.7).
;
; File layer (M4; drive selection added in M5). Two drives
; share the TOSD directory format and the code below; the
; U command picks the current drive (cur_drv):
;   drive 0 = FD. Addressed in IPL-compatible records
;     (256 bytes): record = ((track*2 + side) << 4) |
;     (sector - 1). Records 0..31 are the boot/system area
;     (record 0 = IPL header sector, 1.. = the shell program
;     itself). Record 32 holds the first directory sector,
;     records 48..1279 are the file data area.
;   drive 1 = RAMDISK on EMM (IOCS RREAD/RWRITE). Block 0
;     holds the first directory sector, blocks 1.. are the
;     file data area. Capacity is the RINIT block count.
;
; FS1 (OUROBO/DOS Filesystem ver.0, spec 3.7): the directory
; spans several blocks (FD 8 = records 32..39, 127 entries;
; RAMDISK 2 = blocks 0..1, 31 entries), a free-extent index
; sector (magic "TOSF") sits right after it (FD record 40,
; RAMDISK block 2) and allocation is first-fit over the
; index. Legacy disks keep the append-only rule in this
; layer; the in-place migration of a legacy FD (spec 3.7)
; is performed by the maintenance disk program (DEL /
; REBUILD), not here - the resident layer has no room for
; it on PC-8801 (the spike's W-triggered migration cost
; 170 bytes; see ../dosfs-ver0.md).
;
; Directory sector (256 bytes):
;   +0..3   magic "TOSD"
;   +4      descriptor generation (2 = descriptor, 3.6)
;   +5      directory block count (0 = 1 = legacy)
;   +6..7   next free record (LE16; pinned to the medium
;           end on FS1 disks so legacy tools see "full")
;   +8..15  device descriptor (3.6)
;   +16..   entries x 16 bytes (15 in block 0, 16 in each
;           continuation block):
;             +0..9   name (space padded; byte 0 = 00h -> free)
;             +10..11 start record (LE16)
;             +12..13 size in bytes (LE16)
;             +14..15 load address (LE16)
;
; Layer state (set by fs_begin / dir_init):
;   fs_drv   drive the layer works on (= cur_drv, or 0 for
;            the kanji FD path)
;   fs_mode  0 = legacy (append), 1 = FS1, 2 = FS1 read-only
;            (descriptor flag set but index guards failed)
;   fs_nblk  directory blocks (1 / 8 / 2)
;   fs_dstart first data unit; fs_cap = total units;
;   fs_idxrec index sector position (0 = none)
;   dirblk   directory block currently held in DIRBUF
; find_entry / find_free leave the found block in DIRBUF
; with (dirblk) naming it; callers extract fields at once
; or save with dir_save_n before loading another block.
; ---------------------------------------------------------------

; dir_load_fd: DIRBUF <- FD directory block 0 (kanji font)
dir_load_fd:
        xor     a
        ld      (dirblk), a
        ld      de, DIRREC
        ld      hl, DIRBUF
        jp      C_DREAD

; dir_load_n: DIRBUF <- directory block (dirblk) of (fs_drv)
dir_load_n:
        ld      a, (dirblk)
        ld      e, a
        ld      d, 0
        ld      a, (fs_drv)
        or      a
        jr      nz, dln_rd
        ld      hl, DIRREC
        add     hl, de
        ex      de, hl
        ld      hl, DIRBUF
        jp      C_DREAD
dln_rd:
        ld      hl, DIRBUF
        jp      C_RREAD

; dir_save_n: DIRBUF -> directory block (dirblk) of (fs_drv)
dir_save_n:
        ld      a, (dirblk)
        ld      e, a
        ld      d, 0
        ld      a, (fs_drv)
        or      a
        jr      nz, dsn_rd
        ld      hl, DIRREC
        add     hl, de
        ex      de, hl
        ld      hl, DIRBUF
        jp      C_DWRITE
dsn_rd:
        ld      hl, DIRBUF
        jp      C_RWRITE

; fs_read / fs_write: one 256-byte block of the current drive.
;   de = record (FD) / block (RAMDISK), hl = buffer.
;   Register behaviour matches DREAD / DWRITE.
fs_read:
        ld      a, (cur_drv)
        or      a
        jp      z, C_DREAD
        jp      C_RREAD

fs_write:
        ld      a, (cur_drv)
        or      a
        jp      z, C_DWRITE
        jp      C_RWRITE

; dir_magic_ok: carry set if DIRBUF lacks the "TOSD" magic
dir_magic_ok:
        ld      hl, dir_magic
        ld      de, DIRBUF
        ld      b, 4
dm_lp:
        ld      a, (de)
        cp      (hl)
        jr      nz, dm_bad
        inc     hl
        inc     de
        djnz    dm_lp
        or      a
        ret
dm_bad:
        scf
        ret

; idx_load / idx_save: IDXBUF <-> free index sector of
; (fs_drv) at (fs_idxrec).
idx_load:
        ld      de, (fs_idxrec)
        ld      hl, IDXBUF
        ld      a, (fs_drv)
        or      a
        jp      z, C_DREAD
        jp      C_RREAD

idx_save:
        ld      de, (fs_idxrec)
        ld      hl, IDXBUF
        ld      a, (fs_drv)
        or      a
        jp      z, C_DWRITE
        jp      C_RWRITE

; fs_free_extent: register the free extent [hl, hl+de)
; with the FS1 free index in IDXBUF. The extent is inserted
; at its sorted position; neighbouring extents are NOT
; merged here (the index stays sorted and non-overlapping,
; which is all idx_check and first-fit rely on; the DEL
; program merges neighbours and REBUILD canonicalises).
; The index is saved. No-op unless fs_mode = 1 (FS1) and
; de > 0. carry = index full (the extent then leaks until
; REBUILD). Uses (fw_start) / (fw_rec) as scratch; touches
; IDXBUF only, DIRBUF is preserved.
fs_free_extent:
        ld      a, (fs_mode)
        cp      1
        ret     nz
        ld      a, d
        or      e
        ret     z
        ld      (fw_start), hl          ; new start
        add     hl, de
        ld      (fw_rec), hl            ; new end (scratch)
        ld      a, (IDXBUF + 4)
        ld      b, a
        ld      hl, IDXBUF + 8
        or      a
        jr      z, ffe_ins
ffe_scan:
        push    hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)                 ; de = extent start
        ld      hl, (fw_start)
        or      a
        sbc     hl, de                  ; new - extent start
        pop     hl
        jr      c, ffe_ins              ; extent starts higher
        ld      de, 4
        add     hl, de
        djnz    ffe_scan
ffe_ins:
        ; hl = insertion pointer, b = extents at/after it
        ld      a, (IDXBUF + 4)
        cp      62
        jr      nc, ffe_full
        inc     a
        ld      (IDXBUF + 4), a
        ld      a, b
        or      a
        jr      z, ffe_put
        push    hl                      ; insertion pointer
        ld      l, b
        ld      h, 0
        add     hl, hl
        add     hl, hl                  ; hl = bytes to move
        ld      b, h
        ld      c, l                    ; bc = byte count
        pop     hl
        push    hl
        add     hl, bc                  ; hl = past last source
        ld      d, h
        ld      e, l
        inc     de
        inc     de
        inc     de                      ; de = last dest byte
        dec     hl                      ; hl = last source byte
        lddr
        pop     hl
ffe_put:
        ld      de, (fw_start)
        ld      (hl), e
        inc     hl
        ld      (hl), d
        inc     hl
        push    hl
        ld      hl, (fw_rec)
        ld      de, (fw_start)
        or      a
        sbc     hl, de                  ; hl = extent length
        ex      de, hl
        pop     hl
        ld      (hl), e
        inc     hl
        ld      (hl), d
        jp      idx_save
ffe_full:
        scf
        ret

; fs_begin: establish the layer state for the current drive.
; DIRBUF <- effective header via MINFO (3.6); fs_* set; the
; FS1 index (if any) is loaded into IDXBUF and checked.
; carry = unreadable / no "TOSD" / broken descriptor.
fs_begin:
        ld      a, (cur_drv)
        ld      (fs_drv), a
        jr      fs_begin2
fs_begin_fd:                            ; kanji: FD only
        xor     a
        ld      (fs_drv), a
fs_begin2:
        ld      a, (fs_drv)
        ld      hl, DIRBUF
        call    C_MINFO
        ret     c
; fs_setup: DIRBUF holds the effective header (MINFO output)
fs_setup:
        ld      hl, (DIRBUF + 8)
        ld      (fs_dstart), hl
        ld      hl, (DIRBUF + 10)
        ld      (fs_cap), hl
        ld      hl, (DIRBUF + 12)
        ld      (fs_idxrec), hl
        ld      a, (fs_drv)
        or      a
        ld      a, 8                    ; FD: FS1 dir blocks
        jr      z, fss_exp
        ld      a, 2                    ; RAMDISK: FS1 blocks
fss_exp:
        ld      (fs_expblk), a
        ld      a, (DIRBUF + 5)
        or      a
        jr      nz, fss_nb
        ld      a, 1
fss_nb:
        ld      (fs_nblk), a
        cp      1
        jr      z, fss_nb_ok
        ld      a, (fs_expblk)
        ld      b, a
        ld      a, (fs_nblk)
        cp      b
        jr      z, fss_nb_ok
        ; +5 is neither 1 nor the FS1 value: do not write.
        ld      a, (DIRBUF + 14)
        and     1
        jr      nz, fss_ro
        ld      a, 1                    ; legacy: read as 1 block
        ld      (fs_nblk), a
fss_nb_ok:
        ld      a, (DIRBUF + 14)
        and     1
        jr      z, fss_legacy
        ; FS1 candidate: +5 must be the FS1 value (guard 2)
        ld      a, (fs_nblk)
        ld      b, a
        ld      a, (fs_expblk)
        cp      b
        jr      nz, fss_ro
        call    idx_load
        jr      c, fss_ro
        ld      hl, idx_magic           ; guard 1: "TOSF"
        ld      de, IDXBUF
        ld      b, 4
fss_mg:
        ld      a, (de)
        cp      (hl)
        jr      nz, fss_ro
        inc     hl
        inc     de
        djnz    fss_mg
        call    idx_check               ; guard 3: sanity
        jr      c, fss_ro
        ld      a, 1
        ld      (fs_mode), a
        ret
fss_legacy:
        xor     a
        ld      (fs_mode), a
        ld      (fs_expblk), a          ; legacy = block 0 only
        inc     a
        ld      (fs_nblk), a
        ret
fss_ro:
        ld      a, 2
        ld      (fs_mode), a
        or      a
        ret

; idx_check: IDXBUF sanity (spec 3.7): count <= 62, every
; extent has len > 0, lies inside [fs_dstart, fs_cap), is
; ascending and non-overlapping, and no extent overlaps a
; live directory entry (paged scan). carry = insane.
; Clobbers DIRBUF. Scratch: (fw_newfree) = previous end,
; (fw_start)/(fw_rec) = entry start/end in part 2.
idx_check:
        ld      a, (IDXBUF + 4)
        cp      63
        jr      c, ixc_cnt_ok
        scf
        ret
ixc_cnt_ok:
        ld      hl, 0
        ld      (fw_newfree), hl        ; previous extent end
        ld      a, (IDXBUF + 4)
        or      a
        jr      z, ixc_entries
        ld      b, a
        ld      hl, IDXBUF + 8
ixc_lp:
        push    bc
        push    hl                      ; extent pointer
        ld      e, (hl)
        inc     hl
        ld      d, (hl)                 ; de = extent start
        inc     hl
        ld      c, (hl)
        inc     hl
        ld      b, (hl)                 ; bc = extent length
        ld      a, b
        or      c
        jr      z, ixc_bad              ; zero length
        ld      hl, (fs_dstart)
        or      a
        sbc     hl, de                  ; data start - start
        jr      z, ixc_s1
        jr      c, ixc_s1               ; start above data start
        jr      ixc_bad
ixc_s1:
        ld      hl, (fw_newfree)
        or      a
        sbc     hl, de                  ; previous end - start
        jr      z, ixc_s2
        jr      c, ixc_s2               ; start above previous end
        jr      ixc_bad
ixc_s2:
        ex      de, hl                  ; hl = start
        add     hl, bc                  ; hl = extent end
        jr      c, ixc_bad
        ld      (fw_newfree), hl
        ld      de, (fs_cap)
        or      a
        sbc     hl, de                  ; end - total
        jr      z, ixc_s3
        jr      c, ixc_s3               ; end below total
        jr      ixc_bad
ixc_s3:
        pop     hl
        ld      de, 4
        add     hl, de
        pop     bc
        djnz    ixc_lp
        jr      ixc_entries
ixc_bad:
        pop     hl
        pop     bc
        scf
        ret
ixc_entries:
        xor     a
        ld      (dirblk), a
ixc_blk:
        call    dir_load_n
        ret     c
        call    fe_ptrs                 ; hl = entries, b = count
ixc_elp:
        ld      a, (hl)
        or      a
        jr      z, ixc_enx
        push    hl
        push    bc
        ld      de, 10
        add     hl, de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)                 ; de = entry start
        ld      (fw_start), de
        inc     hl
        ld      a, (hl)
        inc     hl
        ld      h, (hl)
        ld      l, a                    ; hl = entry size
        ld      a, h
        or      l
        jr      z, ixc_enx2             ; zero size: no extent
        dec     hl
        ld      l, h
        ld      h, 0
        inc     hl                      ; hl = entry units
        add     hl, de                  ; hl = entry end
        ld      (fw_rec), hl
        ld      a, (IDXBUF + 4)
        or      a
        jr      z, ixc_enx2
        ld      b, a
        ld      hl, IDXBUF + 8
ixc_xlp:
        push    bc
        push    hl                      ; extent pointer
        ld      e, (hl)
        inc     hl
        ld      d, (hl)                 ; de = extent start
        inc     hl
        ld      c, (hl)
        inc     hl
        ld      b, (hl)                 ; bc = extent length
        ex      de, hl                  ; hl = extent start
        add     hl, bc                  ; hl = extent end
        ld      de, (fw_start)
        or      a
        sbc     hl, de                  ; extent end - entry start
        jr      z, ixc_xnx              ; touching: no overlap
        jr      c, ixc_xnx              ; extent ends first
        pop     hl                      ; extent pointer
        push    hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)                 ; de = extent start
        ld      hl, (fw_rec)
        or      a
        sbc     hl, de                  ; entry end - extent start
        jr      z, ixc_xnx
        jr      c, ixc_xnx
        pop     hl                      ; overlap: discard 4
        pop     bc
        pop     bc
        pop     hl
        scf
        ret
ixc_xnx:
        pop     hl
        ld      de, 4
        add     hl, de
        pop     bc
        djnz    ixc_xlp
ixc_enx2:
        pop     bc
        pop     hl
ixc_enx:
        ld      de, 16
        add     hl, de
        djnz    ixc_elp
        ld      a, (dirblk)
        inc     a
        ld      (dirblk), a
        ld      a, (fs_nblk)
        ld      b, a
        ld      a, (dirblk)
        cp      b
        jp      c, ixc_blk
        or      a
        ret

; dir_init: format (fs_drv = cur_drv) as FS1 (spec 3.7):
; writes every directory block and the free index; DIRBUF
; ends holding block 0 and the layer state is FS1.
; carry = error (incl. RAMDISK total < 4 blocks).
dir_init:
        ld      a, (cur_drv)
        ld      (fs_drv), a
        or      a
        jr      nz, di_rd
        ld      hl, DATAREC0
        ld      (fs_dstart), hl
        ld      hl, MAXREC
        ld      (fs_cap), hl
        ld      hl, 40
        ld      (fs_idxrec), hl
        ld      a, 8
        ld      (fs_nblk), a
        jr      di_build
di_rd:
        ld      hl, (rd_blocks)
        ld      a, h
        or      a
        jr      nz, di_rd_ok
        ld      a, l
        cp      4
        jr      nc, di_rd_ok
        scf
        ret                             ; below the FS1 minimum
di_rd_ok:
        ld      (fs_cap), hl
        ld      hl, 3
        ld      (fs_dstart), hl
        ld      hl, 2
        ld      (fs_idxrec), hl
        ld      a, 2
        ld      (fs_nblk), a
di_build:
        ld      hl, DIRBUF
        xor     a
        ld      b, 0                    ; 256 iterations
di_z:
        ld      (hl), a
        inc     hl
        djnz    di_z
        ld      hl, dir_magic
        ld      de, DIRBUF
        ld      bc, 4
        ldir
        ld      a, 2
        ld      (DIRBUF + 4), a         ; descriptor generation
        ld      a, (fs_nblk)
        ld      (DIRBUF + 5), a
        ld      hl, (fs_cap)
        ld      (DIRBUF + 6), hl        ; +6 pinned to the end
        ld      hl, (fs_dstart)
        ld      (DIRBUF + 8), hl        ; descriptor: data start
        ld      hl, (fs_cap)
        ld      (DIRBUF + 10), hl       ; descriptor: total
        ld      hl, (fs_idxrec)
        ld      (DIRBUF + 12), hl       ; descriptor: index pos
        ld      a, 1
        ld      (DIRBUF + 14), a        ; flag bit0: FS1 index
        xor     a
        ld      (dirblk), a
        call    dir_save_n
        ret     c
        ; zero the continuation blocks
        ld      hl, DIRBUF
        xor     a
        ld      b, 0
di_z2:
        ld      (hl), a
        inc     hl
        djnz    di_z2
        ld      a, 1
di_cl:
        ld      (dirblk), a
        push    af
        call    dir_save_n
        jr      c, di_cerr              ; carry before pop af
        pop     af
        inc     a
        ld      b, a
        ld      a, (fs_nblk)
        cp      b
        ld      a, b
        jr      nz, di_cl
        jr      di_idx
di_cerr:
        pop     af
        ret
di_idx:
        ; free index: one extent over the whole data area
        ld      hl, IDXBUF
        xor     a
        ld      b, 0
di_z3:
        ld      (hl), a
        inc     hl
        djnz    di_z3
        ld      hl, idx_magic
        ld      de, IDXBUF
        ld      bc, 4
        ldir
        ld      a, 1
        ld      (IDXBUF + 4), a
        ld      hl, (fs_dstart)
        ld      (IDXBUF + 8), hl
        ld      hl, (fs_cap)
        ld      de, (fs_dstart)
        or      a
        sbc     hl, de
        ld      (IDXBUF + 10), hl
        call    idx_save
        ret     c
        xor     a
        ld      (dirblk), a
        call    dir_load_n
        ld      a, 1
        ld      (fs_mode), a
        ret

; fe_ptrs: hl = first entry of block (dirblk), b = its count
fe_ptrs:
        ld      a, (dirblk)
        or      a
        jr      nz, fe_p2
        ld      hl, DIRBUF + 16
        ld      b, 15
        ret
fe_p2:
        ld      hl, DIRBUF
        ld      b, 16
        ret

; find_entry: NAMEBUF vs the directory entries, all blocks.
; Requires fs_begin. -> hl = entry address (in DIRBUF) and
; (dirblk) = its block, carry clear; or carry set.
find_entry:
        xor     a
        ld      (dirblk), a
fe_blk:
        call    dir_load_n
        jr      c, fe_fail
        call    fe_ptrs
fe_lp:
        ld      a, (hl)
        or      a
        jr      z, fe_next              ; free slot
        push    hl
        push    bc
        ld      de, NAMEBUF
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
        ret                             ; found
fe_dif:
        pop     bc
        pop     hl
fe_next:
        ld      de, 16
        add     hl, de
        djnz    fe_lp
        ld      a, (dirblk)
        inc     a
        ld      (dirblk), a
        ld      a, (fs_nblk)
        ld      b, a
        ld      a, (dirblk)
        cp      b
        jp      c, fe_blk
fe_fail:
        scf
        ret

; find_free: -> hl = first free entry (in DIRBUF) and
; (dirblk) = its block, or carry set.
find_free:
        xor     a
        ld      (dirblk), a
ff_blk:
        call    dir_load_n
        jr      c, ff_fail
        call    fe_ptrs
ff_lp:
        ld      a, (hl)
        or      a
        jr      z, ff_ok
        ld      de, 16
        add     hl, de
        djnz    ff_lp
        ld      a, (dirblk)
        inc     a
        ld      (dirblk), a
        ld      a, (fs_nblk)
        ld      b, a
        ld      a, (dirblk)
        cp      b
        jp      c, ff_blk
ff_fail:
        scf
        ret
ff_ok:
        or      a
        ret

; F - list disk files
cmd_fdlist:
        call    fs_begin
        jr      nc, fl_ok
        ld      hl, msg_nofile
        call    C_PRTMSG
        jp      shell_loop
fl_ok:
        ld      a, (cur_drv)
        or      a
        jr      z, fl_list
        ld      hl, msg_rdtag
        call    C_PRTMSG
fl_list:
        xor     a
        ld      (dirblk), a
fl_blk:
        call    dir_load_n
        jp      c, err_exit
        call    fe_ptrs
fl_lp:
        ld      a, (hl)
        or      a
        jr      z, fl_next
        push    hl
        push    bc
        ld      b, 10                   ; name (trim at space)
fl_nm:
        ld      a, (hl)
        cp      ' '
        jr      z, fl_nm_done
        inc     hl
        push    hl
        push    bc
        call    C_CONOUT
        pop     bc
        pop     hl
        djnz    fl_nm
fl_nm_done:
        ld      a, ' '
        call    C_CONOUT
        pop     bc
        pop     hl
        push    hl
        push    bc
        ld      de, 12                  ; size
        add     hl, de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ex      de, hl
        call    C_HEX16
        ld      a, ' '
        call    C_CONOUT
        pop     bc
        pop     hl
        push    hl
        push    bc
        ld      de, 14                  ; load address
        add     hl, de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ex      de, hl
        call    C_HEX16
        call    C_CRLF
        pop     bc
        pop     hl
fl_next:
        ld      de, 16
        add     hl, de
        djnz    fl_lp
        ld      a, (dirblk)
        inc     a
        ld      (dirblk), a
        ld      a, (fs_nblk)
        ld      b, a
        ld      a, (dirblk)
        cp      b
        jp      c, fl_blk
        jp      shell_loop

; W name addr len - save a memory block as a disk file.
; The block's start address is recorded as the load address.
cmd_fdwrite:
        call    skip_sp
        call    parse_name
        jp      c, err_exit
        call    skip_sp
        call    parse_hex               ; de = addr
        jp      c, err_exit
        ld      (fw_addr), de
        call    skip_sp
        call    parse_hex               ; de = len
        jp      c, err_exit
        ld      (fw_len), de
        ld      a, d
        or      e
        jp      z, err_exit             ; len 0 is meaningless
        ; sectors needed = ((len - 1) >> 8) + 1 (no overflow)
        ld      hl, (fw_len)
        dec     hl
        ld      l, h
        ld      h, 0
        inc     hl
        ld      (fw_sec), hl
        ; directory: establish the layer state, or format a
        ; fresh FS1 directory on a blank medium
        call    fs_begin
        jr      nc, fw_have0
        ; MINFO failed: blank medium (no magic) -> format;
        ; a medium with the magic but a broken descriptor
        ; must NOT be silently reformatted.
        ld      a, (cur_drv)
        ld      (fs_drv), a
        xor     a
        ld      (dirblk), a
        call    dir_load_n
        jp      c, err_exit
        call    dir_magic_ok
        jp      nc, err_exit            ; magic present: broken
        call    dir_init                ; FS1 format, all blocks
        jp      c, err_exit
fw_have0:
        call    find_entry
        jr      c, fw_alloc
        ; existing file: reuse its space if the new data fits
        ld      (fw_entry), hl
        ld      a, (fs_mode)
        cp      2
        jp      z, err_exit             ; FS1 read-only medium:
                                        ; refuse BEFORE touching
                                        ; the existing entry
        push    hl
        ld      de, 12
        add     hl, de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)                 ; de = old size
        pop     hl
        ld      a, d
        or      e
        jr      z, fw_oldsec0
        dec     de
        ld      e, d
        ld      d, 0
        inc     de                      ; de = old sectors
        jr      fw_cmpsec
fw_oldsec0:
        ld      de, 0
fw_cmpsec:
        ld      hl, (fw_sec)
        or      a
        sbc     hl, de                  ; newsec - oldsec
        jr      c, fw_reuse
        jr      z, fw_reuse
        ; does not fit: register the old extent with the
        ; index (FS1; on a full index it leaks until REBUILD,
        ; as the entry is still freed), free the entry, and
        ; allocate afresh. (fs_mode = 2 was refused above.)
        ld      a, (fs_mode)
        or      a
        jr      z, fw_nofit             ; legacy: no index
        push    de                      ; de = old sectors
        ld      hl, (fw_entry)
        ld      de, 10
        add     hl, de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)                 ; de = old start
        ex      de, hl                  ; hl = old start
        pop     de                      ; de = old sectors
        call    fs_free_extent
fw_nofit:
        ld      hl, (fw_entry)
        ld      (hl), 0
        call    dir_save_n              ; entry's block
        jp      c, err_exit
        jr      fw_alloc
fw_reuse:
        ld      hl, (fw_entry)
        ld      de, 10
        add     hl, de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      (fw_start), de
        jp      fw_write
fw_alloc:
        ld      a, (fs_mode)
        cp      2
        jp      z, err_exit             ; FS1 read-only medium
        or      a
        jp      nz, fw_alloc1           ; FS1: first-fit
        ; legacy: append at the next-free pointer (both
        ; drives). A legacy FD is migrated by the DEL /
        ; REBUILD maintenance program, not by W.
fw_leg:
        call    find_free
        jp      c, err_exit
        ld      (fw_entry), hl
        ld      a, (dirblk)
        ld      (fw_eblk), a
        xor     a                       ; header block
        ld      (dirblk), a
        call    dir_load_n
        jp      c, err_exit
        ld      hl, (DIRBUF + 6)        ; next free record
        ld      (fw_start), hl
        ld      de, (fw_sec)
        add     hl, de
        ld      (fw_newfree), hl
        ld      de, (fs_cap)
        inc     de                      ; one past the last block
        or      a
        sbc     hl, de
        jp      nc, err_exit            ; disk full
        ld      hl, (fw_newfree)
        ld      (DIRBUF + 6), hl
        call    dir_save_n              ; header saved
        jp      c, err_exit
        ld      a, (fw_eblk)            ; entry block back
        ld      (dirblk), a
        call    dir_load_n
        jp      c, err_exit
        jp      fw_write
fw_alloc1:
        ; first-fit over the free index in IDXBUF
        ld      a, (IDXBUF + 4)
        or      a
        jp      z, err_exit             ; no extents: full
        ld      b, a
        ld      hl, IDXBUF + 8
fw_ff:
        push    bc
        push    hl                      ; extent pointer
        ld      e, (hl)
        inc     hl
        ld      d, (hl)                 ; de = extent start
        inc     hl
        ld      c, (hl)
        inc     hl
        ld      b, (hl)                 ; bc = extent length
        ld      hl, (fw_sec)
        or      a
        sbc     hl, bc                  ; needed - length
        jr      c, fw_fit               ; needed < length
        jr      z, fw_fitx              ; exact fit
        pop     hl
        ld      de, 4
        add     hl, de
        pop     bc
        djnz    fw_ff
        jp      err_exit                ; no fitting extent
fw_fit:
        pop     hl                      ; extent pointer
        pop     bc
        ld      (fw_start), de          ; de = extent start
        push    hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)                 ; de = extent start
        ld      hl, (fw_sec)
        add     hl, de                  ; new extent start
        pop     de                      ; extent pointer
        ex      de, hl                  ; hl = ptr, de = new start
        ld      (hl), e
        inc     hl
        ld      (hl), d
        inc     hl
        push    hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)                 ; de = extent length
        ld      hl, (fw_sec)
        ex      de, hl
        or      a
        sbc     hl, de                  ; length - needed
        ex      de, hl
        pop     hl
        ld      (hl), e
        inc     hl
        ld      (hl), d
        call    idx_save
        jp      c, err_exit
        jr      fw_newent
fw_fitx:
        pop     hl                      ; extent pointer
        pop     bc                      ; b = extents from here
        ld      (fw_start), de
        ; remove this extent: shift the tail down by 4 and
        ; decrement the count. b counts this extent too, so
        ; (b-1)*4 bytes move.
        dec     b
        ld      a, b
        or      a
        jr      z, fw_fx1
        push    hl
        ld      l, b
        ld      h, 0
        add     hl, hl
        add     hl, hl                  ; hl = bytes to move
        ld      b, h
        ld      c, l
        pop     hl
        push    hl
        ld      d, h
        ld      e, l
        inc     de
        inc     de
        inc     de
        inc     de                      ; de = source = ptr + 4
        ex      de, hl                  ; hl = source, de = dest
        ldir
        pop     hl
fw_fx1:
        ld      a, (IDXBUF + 4)
        dec     a
        ld      (IDXBUF + 4), a
        call    idx_save
        jp      c, err_exit
fw_newent:
        call    find_free
        jp      c, err_exit
        ld      (fw_entry), hl
fw_write:
        ld      hl, (fw_start)
        ld      (fw_rec), hl
        ld      hl, (fw_addr)
        ld      (fw_ptr), hl
        ld      hl, (fw_sec)
        ld      (fw_cnt), hl
fw_wlp:
        ld      de, (fw_rec)
        ld      hl, (fw_ptr)
        call    fs_write
        jp      c, err_exit
        ld      hl, (fw_rec)
        inc     hl
        ld      (fw_rec), hl
        ld      hl, (fw_ptr)
        ld      de, 256
        add     hl, de
        ld      (fw_ptr), hl
        ld      hl, (fw_cnt)
        dec     hl
        ld      (fw_cnt), hl
        ld      a, h
        or      l
        jr      nz, fw_wlp
        ; fill in the directory entry (its block is in DIRBUF)
        ld      hl, NAMEBUF
        ld      de, (fw_entry)
        ld      bc, 10
        ldir
        ld      hl, (fw_entry)
        ld      de, 10
        add     hl, de
        ld      de, (fw_start)
        ld      (hl), e
        inc     hl
        ld      (hl), d
        inc     hl
        ld      de, (fw_len)
        ld      (hl), e
        inc     hl
        ld      (hl), d
        inc     hl
        ld      de, (fw_addr)
        ld      (hl), e
        inc     hl
        ld      (hl), d
        call    dir_save_n              ; the entry's block
        jp      c, err_exit
        ; flush assist (FD only): reading record 0 (another
        ; track) makes the core flush the dirty directory
        ; track to the file. The RAMDISK needs no flush.
        ld      a, (cur_drv)
        or      a
        jr      nz, fw_saved
        ld      de, 0
        ld      hl, DIRBUF
        call    C_DREAD                 ; result ignored
fw_saved:
        call    prt_name
        ld      hl, msg_fdsave
        call    C_PRTMSG
        jp      shell_loop

; R name - load a disk file to its recorded load address.
; The final partial sector goes through DIRBUF so exactly
; <size> bytes land in memory (same semantics as tape TDAT).
cmd_fdread:
        call    skip_sp
        call    parse_name
        jp      c, err_exit
        call    fr_load_byname
        jp      c, err_exit
        call    prt_name
        ld      hl, msg_tload           ; " LOADED"
        call    C_PRTMSG
        jp      shell_loop

; fr_load_byname: load the file named in NAMEBUF to its
; recorded load address, silently. carry set on any failure
; (unreadable disk, no such file, read error). Shared by the
; R command and the boot-time GTLEDIT load (roadmap 175).
fr_load_byname:
        call    fs_begin
        ret     c
        call    find_entry
        ret     c
        ; the entry's start / size / load address land on the
        ; consecutive fr_start / fr_size / fr_ptr block, and
        ; fr_rec / fr_full / fr_rem derive from them by word
        ; copies (fr_rem and fr_full are declared in that order
        ; so (fr_size) copies low -> rem, high -> full).
        ld      de, 10
        add     hl, de                  ; hl = entry + 10
        ld      de, fr_start
        ld      bc, 6
        ldir
        ld      hl, (fr_start)
        ld      (fr_rec), hl
        ld      hl, (fr_size)
        ld      (fr_rem), hl            ; rem = low, full = high
fr_flp:
        ld      a, (fr_full)
        or      a
        jr      z, fr_remain
        ld      de, (fr_rec)
        ld      hl, (fr_ptr)
        call    fs_read
        ret     c
        ld      hl, (fr_rec)
        inc     hl
        ld      (fr_rec), hl
        ld      hl, (fr_ptr)
        ld      de, 256
        add     hl, de
        ld      (fr_ptr), hl
        ld      a, (fr_full)
        dec     a
        ld      (fr_full), a
        jr      fr_flp
fr_remain:
        ld      a, (fr_rem)
        or      a
        ret     z
        ld      de, (fr_rec)
        ld      hl, DIRBUF
        call    fs_read
        ret     c
        ld      hl, DIRBUF
        ld      de, (fr_ptr)
        ld      a, (fr_rem)
        ld      c, a
        ld      b, 0
        ldir
        ret

; ---------------------------------------------------------------
; U [drv] - select the current drive for F / W / R (M5).
;   0 = FD (the default at boot), 1 = RAMDISK. Without an
;   argument, prints the current selection. Selecting the
;   RAMDISK before it is configured (I command) is an error.
; ---------------------------------------------------------------
cmd_usedrv:
        call    skip_sp
        ld      a, (hl)
        or      a
        jr      z, ud_show              ; no argument: report
        call    parse_hex               ; de = drive number
        jp      c, err_exit
        ld      a, d
        or      a
        jp      nz, err_exit
        ld      a, e
        or      a
        jr      z, ud_set               ; drive 0 (a = 0)
        cp      1
        jp      nz, err_exit
        ld      hl, (rd_blocks)         ; RAMDISK configured?
        ld      a, h
        or      l
        jp      z, err_exit
        ld      a, 1
ud_set:
        ld      (cur_drv), a
ud_show:
        ld      a, (cur_drv)
        or      a
        jr      nz, ud_rd
        ld      hl, msg_drv0
        call    C_PRTMSG
        jp      shell_loop
ud_rd:
        ld      hl, msg_drv1
        call    C_PRTMSG
        jp      shell_loop

; ---------------------------------------------------------------
; I [blocks] - initialise / reconfigure the RAMDISK (M5).
;   The argument is a hex block count (1..100h; one block is
;   256 bytes, so 100h blocks = 64 KB - the in-fiction IOCS
;   spec maximum). Initialising (re)formats the RAMDISK: a
;   fresh FS1 TOSD directory is written and previous content
;   is lost (dynamic reconfiguration, ep.47, is a resize +
;   format here). Counts below 4 blocks are rejected (the
;   FS1 minimum: directory 2 + index 1 + data 1). Without an
;   argument, prints the current configuration. On success
;   "RD-OK" + the granted block count (LE16) is written to
;   RDSIG for the harness.
; ---------------------------------------------------------------
cmd_raminit:
        call    skip_sp
        ld      a, (hl)
        or      a
        jr      z, ri_show              ; no argument: report
        call    parse_hex               ; de = blocks
        jp      c, err_exit
        ld      a, d
        or      e
        jp      z, err_exit             ; 0 is the RINIT query
        ld      h, d
        ld      l, e
        call    C_RINIT                 ; hl = granted blocks
        jp      c, err_exit             ; no EMM / bad size
        ; format: dir_init follows (cur_drv), so select the
        ; RAMDISK temporarily, then restore.
        ld      a, (cur_drv)
        ld      (ri_savdrv), a
        ld      a, 1
        ld      (cur_drv), a
        call    dir_init                ; FS1: writes all blocks
        jr      c, ri_initfail
        ld      a, (ri_savdrv)
        ld      (cur_drv), a
        ; harness signature: "RD-OK" + granted blocks (LE16)
        ld      hl, rd_sigtext
        ld      de, RDSIG
        ld      bc, 5
        ldir
        ld      hl, (rd_blocks)
        ld      (RDSIG + 5), hl
        ; fall into the report
ri_show:
        ld      hl, (rd_blocks)
        ld      a, h
        or      l
        jr      nz, ri_have
        ld      hl, msg_rdnone
        call    C_PRTMSG
        jp      shell_loop
ri_have:
        ld      hl, msg_rdpre
        call    C_PRTMSG
        ld      hl, (rd_blocks)
        call    C_HEX16
        ld      hl, msg_rdsuf
        call    C_PRTMSG
        jp      shell_loop
ri_initfail:
        ld      a, (ri_savdrv)
        ld      (cur_drv), a
        jp      err_exit
