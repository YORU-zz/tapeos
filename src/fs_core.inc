; fs_core.inc - TOSD file layer (service nucleus, roadmap 163)
; (common layer since M7 stage 4). The resident FS1/legacy
; file layer: directory blocks, the free-extent index,
; first-fit allocation, and the load/write services the
; shell front reaches through the service table (spec 11).
; Split out of cmd_media.inc in roadmap 163-S1: the command
; UIs (F/W/R/U/I) stay in cmd_media.inc (front) and call
; this layer only via the service table. Routines in here
; return errors in carry; they never jump to the front's
; err_exit (the caller owns the error report).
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
; spans several blocks (FD 8 = records 32..39, RAMDISK
; 8 = blocks 0..7, both 127 entries; roadmap 256 - the
; pre-256 RAMDISK form was 2 blocks / 31 entries and is
; now read-only here, see fs_setup), a free-extent index
; sector (magic "TOSF") sits right after it (FD record 40,
; RAMDISK block 8) and allocation is first-fit over the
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
;   fs_mode  0 = legacy (append), 1 = FS1 ver.0, 2 = read-only
;            (descriptor flag set but guards failed, or a
;            claimed FSMOD volume that is broken / whose
;            module is absent), >= 3 = FSMOD module format
;            (spec 3.7.3, X1 only; 3 = FS1 ver.1, 4 = test
;            format; other targets treat such a volume as
;            mode 2). ver.0/legacy stay resident in the
;            nucleus: loading a module itself needs a file
;            layer (bootstrap), so they are the fallback
;            every module load stands on (spec 3.7.3).
;   fs_nblk  directory blocks (1 / 8)
;   fs_dstart first data unit; fs_cap = total units;
;   fs_idxrec index sector position (0 = none)
;   dirblk   directory block currently held in DIRBUF
; find_entry / find_free leave the found block in DIRBUF
; with (dirblk) naming it; callers extract fields at once
; or save with dir_save_n before loading another block.
; ---------------------------------------------------------------
; (dir_load_fd removed in the roadmap 110 nucleus shrink,
; 2026-12-13: no caller in any build; the kanji FD path
; uses svc entry 6, fs_begin_fd.)
; dir_load_n / dir_save_n: DIRBUF <-> directory block
; (dirblk) of (fs_drv).  One body, direction in carry
; (FHS layout shrink 2026-12-20: the twin bodies were
; 58 bytes; DREAD/DWRITE/RREAD/RWRITE take DE/HL only,
; so A/flags at the IOCS entry are not contractual).
dir_load_n:
        or      a
        jr      dir_io_n
dir_save_n:
        scf
dir_io_n:
        push    af
        ld      a, (dirblk)
        ld      e, a
        ld      d, 0
        ld      a, (fs_drv)
        or      a
        jr      nz, dio_rd
        ld      hl, DIRREC
        add     hl, de
        ex      de, hl
        ld      hl, DIRBUF
        pop     af
        jp      nc, C_DREAD
        jp      C_DWRITE
dio_rd:
        ld      hl, DIRBUF
        pop     af
        jp      nc, C_RREAD
        jp      C_RWRITE

; dir_load0: DIRBUF <- directory block 0 of (fs_drv).
; (Roadmap 110 nucleus shrink: xor a / ld (dirblk), a /
; call dir_load_n at 4 sites, shared.)
dir_load0:
        xor     a
        ld      (dirblk), a
        jr      dir_load_n

; dir_advance: (dirblk)++ and compare with (fs_nblk).
; Carry set = a further directory block exists. Exit
; a = new (dirblk), b = (fs_nblk), flags as cp b; hl/de
; preserved. (Roadmap 110 nucleus shrink: the identical
; 15-byte progression tail of idx_check / find_entry /
; find_free, shared.)
dir_advance:
        ld      a, (fs_nblk)
        ld      b, a
        ld      a, (dirblk)
        inc     a
        ld      (dirblk), a
        cp      b
        ret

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
        ld      hl, DIRBUF
        ld      de, dir_magic
        ; fall into magic4

; magic4: hl = buffer, de = 4-byte magic. Carry = mismatch.
; hl/de advance past the magic on success.
magic4:
        push    bc                      ; MINFO keeps the
        ld      b, 4                    ; drive in b across us
mg4_lp:
        ld      a, (de)
        cp      (hl)
        jr      nz, mg4_bad
        inc     hl
        inc     de
        djnz    mg4_lp
        pop     bc
        or      a
        ret
mg4_bad:
        pop     bc
        scf
        ret

; idx_load / idx_save: IDXBUF <-> free index sector of
; (fs_drv) at (fs_idxrec).
idx_load:
        or      a
        jr      idx_io
idx_save:
        scf
idx_io:
        push    af                      ; direction in carry
        ld      de, (fs_idxrec)
        ld      hl, IDXBUF
        ld      a, (fs_drv)
        or      a
        jr      nz, idx_rd
        pop     af
        jp      nc, C_DREAD
        jp      C_DWRITE
idx_rd:
        pop     af
        jp      nc, C_RREAD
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
        IF      DEFINED TARGET_X1
        jr      nc, fs_setup
        ; No TOSD descriptor: a registered foreign format
        ; may still claim the volume through its module
        ; probe (spec 3.7.3). While a module load is in
        ; progress this is skipped (the loader stands on
        ; the resident ver.0/legacy layer; recursion guard).
        ld      a, (fsm_loading)
        or      a
        scf
        ret     nz
        ld      a, 1                    ; foreign gate
        jp      fsm_probe
        ELSE
        ret     c
        ENDIF
; fs_setup: DIRBUF holds the effective header (MINFO output)
fs_setup:
        ld      hl, (DIRBUF + 8)
        ld      (fs_dstart), hl
        ld      hl, (DIRBUF + 10)
        ld      (fs_cap), hl
        ld      hl, (DIRBUF + 12)
        ld      (fs_idxrec), hl
        ld      a, (DIRBUF + 5)         ; dir blocks: 1 or
                                        ; the FS1 value 8
        or      a
        jr      nz, fss_nb
        ld      a, 1                    ; 0 means 1
fss_nb:
        ld      (fs_nblk), a
        cp      1
        jr      z, fss_nb_ok
        cp      8                       ; FS1 value (the
        jr      z, fss_nb_ok            ; fs_expblk cell
                                        ; above mirrors it)
        ; +5 is neither 1 nor the FS1 value: do not write.
        ld      a, (DIRBUF + 14)
        and     1
        jr      nz, fss_ro
        ld      a, 1                    ; legacy: read as 1 block
        ld      (fs_nblk), a
fss_nb_ok:
        IF      DEFINED TARGET_X1
        ; Descriptor-claim gate of the FSMOD registry
        ; (spec 3.7.3): a row whose claim mask/value/gen
        ; match this descriptor gets its module probe
        ; called. Claimed -> fs_mode >= 3 (set there);
        ; broken claim -> read-only, never legacy; no
        ; claim -> the resident ver.0/legacy path below.
        xor     a                       ; descriptor gate
        call    fsm_probe
        ret     nc
        or      a
        jr      nz, fss_ro              ; broken claim
        ld      a, (fsm_loading)
        or      a
        jr      nz, fss_old             ; probe skipped:
                                        ; resident state is
                                        ; already fresh
        ; No claim: the probe attempt may have clobbered
        ; DIRBUF and the fs_* cells (ensuring the veneer
        ; scans the directory for .FSMVEN; on a disk
        ; without it the scan leaves the last directory
        ; block in DIRBUF, so the descriptor flags read
        ; below would be entry bytes and an FS0 volume
        ; would fall read-only, breaking every write -
        ; SCC/TBC save included). Re-establish the
        ; resident state with the probe skipped.
        ld      hl, fsm_loading
        inc     (hl)
        call    fs_begin                ; cur_drv is the
        dec     (hl)                    ; drive; DEC keeps
        ret                             ; the carry
        ELSE
        ld      a, (DIRBUF + 14)
        and     3
        cp      3
        jr      z, fss_ro               ; no module layer here
        ENDIF
fss_old:
        ld      a, (DIRBUF + 14)
        and     5                       ; FS1 (bit0+bit2):
        jr      z, fss_legacy           ; module owns writes
        cp      1
        jr      nz, fss_ro
        ; FS1 candidate: +5 must be the FS1 value (guard 2)
        ld      a, (fs_nblk)
        cp      8
        jr      nz, fss_ro
        call    idx_load
        jr      c, fss_ro
        ld      hl, IDXBUF
        ld      de, idx_magic           ; guard 1: "TOSF"
        call    magic4
        jr      c, fss_ro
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
        call    dir_advance
        jr      c, ixc_blk
        or      a
        ret

; dir_init: format (fs_drv = cur_drv) as FS1 (spec 3.7):
; writes every directory block and the free index; DIRBUF
; ends holding block 0 and the layer state is FS1.
; carry = error (incl. RAMDISK total < 10 blocks).
dir_init:
        IF      DEFINED TARGET_X1
        ld      a, (cur_drv)            ; LO0: lock (B12):
        call    lo_lock_drv             ; never format the
        ret     c                       ; backing volume
        ENDIF
        IF      DEFINED EXTIOCS
        call    rd_ensure               ; rd_blocks = cur unit
        ENDIF
        ld      a, (cur_drv)
        ld      (fs_drv), a
        or      a
        jr      nz, di_rd
        ld      hl, DATAREC0
        ld      (fs_dstart), hl
        ld      hl, MAXREC              ; 2D total
        IF      DEFINED TARGET_X1
        ld      a, (fd_media)           ; blank-medium format:
        or      a                       ; the failed MINFO read
        jr      z, di_cap               ; settled the selection
        ld      hl, MAXREC2HD           ; 2HD total (180)
di_cap:
        ENDIF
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
        cp      10
        jr      nc, di_rd_ok
        scf
        ret                             ; below the FS1 minimum
di_rd_ok:
        ld      (fs_cap), hl
        ld      hl, 9
        ld      (fs_dstart), hl
        ld      hl, 8
        ld      (fs_idxrec), hl
        ld      a, 8
        ld      (fs_nblk), a
di_build:
        ld      hl, DIRBUF
        call    zero256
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
        call    zero256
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
        call    zero256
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
        call    dir_load0
        ld      a, 1
        ld      (fs_mode), a
        ret

; zero256: zero the 256 bytes at hl. Destroys a, b, hl.
zero256:
        xor     a
        ld      b, 0                    ; 256 iterations
z256_lp:
        ld      (hl), a
        inc     hl
        djnz    z256_lp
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

; find_entry: NAMEBUF vs the directory entries, all blocks
; (exact match first, then case-folded: legacy upper-case
; volumes stay reachable, case variants coexist).
; Requires fs_begin. -> hl = entry address (in DIRBUF) and
; (dirblk) = its block, carry clear; or carry set.
find_entry:
        IF      DEFINED TARGET_X1
        ld      a, (fs_mode)
        cp      3
        jr      c, fe_old
        ld      a, (fsm_loading)
        or      a
        jp      z, fsm_compat_find_entry ; module root (3.7.3)
fe_old:
        ; FS1 ver.1 bootstrap (2026-12-19): on a
        ; read-only volume the resident bootstub core
        ; at 0x0100 (magic "BS" at 0x010a) walks the
        ; ver.1 root chain, so the veneer/module/seat
        ; overlays and the front load before any FSMOD
        ; module is resident. Absent magic (tape boot,
        ; CP/M TPA overwrite) falls through as before.
        ld      a, (fs_mode)
        cp      2
        jr      nz, fe_scan
        ld      hl, (0010ah)
        ld      de, 05342h      ; "BS"
        or      a
        sbc     hl, de
        jr      nz, fe_scan
        ld      a, (fs_drv)
        call    00107h
        ret     nc              ; synthetic entry, DIRBUF+16
fe_scan:
        ENDIF
        ld      a, (fe_exact)           ; 0 two-pass / 2 exact
        ld      c, a
        xor     a
        ld      (fe_exact), a
fe_pass:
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
        jr      z, fe_eq
        ld      a, c
        cp      1
        jr      nz, fe_dif
        ld      a, (de)
        xor     (hl)
        cp      32
        jr      nz, fe_dif
        ld      a, (de)
        call    fe_upcase
        cp      (hl)
        jr      nz, fe_dif
fe_eq:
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
        call    dir_advance
        jr      c, fe_blk
        ld      a, c
        or      a
        jr      nz, fe_fail
        inc     c                       ; folded pass
        jr      fe_pass
fe_fail:
        scf
        ret
; find_entry_exact: creation lookup (case variants
; coexist; reads use the two-pass find_entry).
find_entry_exact:
        ld      a, 2
        ld      (fe_exact), a
        jp      find_entry
fe_exact: db    0
fe_upcase:
        cp      'a'
        ret     c
        cp      'z' + 1
        ret     nc
        sub     32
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
        call    dir_advance
        jr      c, ff_blk
ff_fail:
        scf
        ret
ff_ok:
        or      a
        ret


        IF      DEFINED TARGET_X1
        include "src/lolock.inc"

; lo_lock_drv: a = drive -> carry set when LO0:
; is bound on that drive (B12 FORMAT guard).
lo_lock_drv:
        push    de
        ld      de, (0e4d6h + 6)
        call    lo_lock_chk
        pop     de
        ret
        ENDIF
; ---------------------------------------------------------------
; Allocation-inclusive file write (roadmap 163-S1 core,
; roadmap 110 TOSW streaming entries). Service entries:
;   SVC_FS_WRITE (4): whole-buffer write. Inputs (shared
;     cells, spec 11): NAMEBUF = name (10B space padded),
;     (cur_drv) = drive, (fw_addr) = source address,
;     (fw_len) = byte length (0 allowed: empty file),
;     (fw_sec) = sectors needed (ceil(len/256)),
;     (fw_load) = load address recorded in the entry.
;   SVC_FS_ALLOC (17): reserve an extent for streaming.
;     Inputs: NAMEBUF, (cur_drv), (fw_sec) = sectors to
;     reserve (0 = as much as possible), (fw_load), and
;     A bit0 = no-reuse (always a fresh extent; the old
;     entry and its data stay readable until COMMIT frees
;     them - for read-while-rewriting producers). Returns
;     HL = start record, DE = sectors reserved. The caller
;     then writes sectors itself (DWRITE/RWRITE by drive)
;     and calls SVC_FS_COMMIT. Between ALLOC and COMMIT
;     the caller must not use other FS services nor the
;     core NAMEBUF/DIRBUF/IDXBUF/fw_* cells (fw_len and
;     fw_load are read at COMMIT).
;   SVC_FS_COMMIT (18): (fw_len) = exact byte length
;     (must fit the reservation). Fills the entry, returns
;     the unused tail to the free index (FS1) or shrinks
;     the next-free pointer (legacy fresh allocation), and
;     frees the old entry/extent of a no-reuse ALLOC.
; Establishes the layer state (formatting a blank medium),
; reuses the existing entry if the new data fits (WRITE
; and plain ALLOC), otherwise allocates afresh (legacy
; append / FS1 first-fit). Carry set on any failure.
; MZ-80K single image: ALLOC/COMMIT (entries 17/18) are
; excluded and point at i_stub (shellsvc.inc). The 80K
; body zone is 0x1000-0x2FFF (RAMDISK segment 1 starts
; at 0x3000) and the image had outgrown it, while no
; streaming consumer targets the 80K - its shared cells
; have no fixed address in the single image, so EDASR
; MZ-80K already stays on the legacy layer. WRITE (the
; shell W command) keeps the full allocation path with
; fw_op pinned to 0; the ALLOC-only branches (no-reuse,
; reserve-max, COMMIT) are assembled out.
; State aliases: the fr_* load-path cells are free while
; an allocation is open, so the streaming state reuses
; them instead of growing every machine's data block.
; ---------------------------------------------------------------
fw_op           equ     fr_full         ; 0 write, 1 alloc, 2 alloc no-reuse
fw_kind         equ     fr_rem          ; 0 reuse, 1 fresh allocation
fw_rsec         equ     fr_rec          ; sectors reserved (ALLOC)
fw_oentry       equ     fr_ptr          ; old entry (no-reuse ALLOC)
fw_osec         equ     fr_size         ; old sectors (no-reuse ALLOC)
fw_ostart       equ     fr_start        ; old start (no-reuse ALLOC)
fw_oeblk        equ     fw_newfree      ; old entry block (byte;
                                        ; fw_cnt is COMMIT scratch)

fw_write_core:
        xor     a
        IF      DEFINED TARGET_MZ80K
        ld      (fw_op), a              ; WRITE only (see header)
        ELSE
        jr      fw_opset
fw_alloc_core:
        and     1
        inc     a
fw_opset:
        ld      (fw_op), a
        ENDIF
        ld      c, a                    ; fw_op aliases the
        ld      b, 8                    ; fr_load scratch: a
fw_blank_lp:                            ; module load in the
        push    bc                      ; probe clobbers it
        call    fs_begin
        pop     bc
        ld      a, c
        ld      (fw_op), a
        jr      nc, fw_have0
        ; MINFO failed: blank medium (no magic) -> format;
        ; a medium with the magic but a broken descriptor
        ; must NOT be silently reformatted.  Retry first:
        ; a transient descriptor read failure after a
        ; child overlay load must not format a live disk
        ; (measured 2026-12-24, TMAKE CPP -> CC recipe).
        push    bc
        call    dir_load0
        pop     bc
        ret     c
        call    dir_magic_ok
        jp      nc, fw_fail            ; magic present: broken
        djnz    fw_blank_lp
        call    dir_init                ; FS1 format, all blocks
        ret     c
fw_have0:
        IF      DEFINED TARGET_X1
        ld      a, (fs_mode)
        cp      3
        jp      nc, fsm_compat_fw       ; module root (3.7.3)
        ENDIF
        call    find_entry_exact
        jr      nc, fw_found
        IF      NOT DEFINED TARGET_MZ80K
        ld      a, (fw_op)              ; no old file: a no-reuse
        cp      2                       ; ALLOC degrades to plain
        jp      nz, fw_allocpath        ; (nothing to keep/free)
        ld      a, 1
        ld      (fw_op), a
        ENDIF
        jp      fw_allocpath
fw_found:
        IF      DEFINED TARGET_X1
        ; LO0: lock ledger (B12): the bound backing
        ; file must not be rewritten / reallocated
        push    hl
        ld      de, 10
        add     hl, de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)                 ; de = old start
        ld      a, (fs_drv)
        call    lo_lock_chk
        pop     hl
        jp      c, fw_fail              ; locked: refuse
        ENDIF
        ; existing file: reuse its space if the new data fits
        ld      (fw_entry), hl
        ld      a, (dirblk)
        ld      (fw_eblk), a
        ld      a, (fs_mode)
        cp      2
        jp      z, fw_fail             ; FS1 read-only medium:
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
        IF      NOT DEFINED TARGET_MZ80K
        ld      a, (fw_op)
        cp      2
        jr      z, fw_noreuse
        call    fw_resmax               ; ALLOC reserve-max never
        jr      c, fw_nofit             ; reuses: largest extent
                                        ; may be elsewhere
        ENDIF
fw_cmp2:
        ld      hl, (fw_sec)
        or      a
        sbc     hl, de                  ; newsec - oldsec
        jr      c, fw_reuse
        jr      z, fw_reuse
fw_nofit:
        ; does not fit (or reserve-max): register the old
        ; extent with the index (FS1; on a full index it
        ; leaks until REBUILD, as the entry is still
        ; freed), free the entry, and allocate afresh.
        ; (fs_mode = 2 was refused above.)
        ld      a, (fs_mode)
        or      a
        jr      z, fw_nofit2             ; legacy: no index
        push    de                      ; de = old sectors
        call    fw_oldstart             ; de = old start
        ex      de, hl                  ; hl = old start
        pop     de                      ; de = old sectors
        call    fs_free_extent
fw_nofit2:
        ld      hl, (fw_entry)
        ld      (hl), 0
        call    dir_save_n              ; entry's block
        ret     c
        jr      fw_allocpath
        IF      NOT DEFINED TARGET_MZ80K
fw_noreuse:
        ; keep the old entry readable until COMMIT
        ld      (fw_osec), de
        ld      hl, (fw_entry)
        ld      (fw_oentry), hl
        ld      a, (fw_eblk)
        ld      (fw_oeblk), a
        call    fw_oldstart
        ld      (fw_ostart), de
        jr      fw_allocpath
        ENDIF
fw_reuse:
        xor     a
        ld      (fw_kind), a
        ld      (fw_rsec), de           ; reserved = old sectors
        call    fw_oldstart
        ld      (fw_start), de
        jp      fw_allocated
fw_allocpath:
        ld      a, 1
        ld      (fw_kind), a
        ld      a, (fs_mode)
        cp      2
        jp      z, fw_fail             ; FS1 read-only medium
        or      a
        jr      nz, fw_alloc1           ; FS1: first-fit
        ; legacy: append at the next-free pointer (both
        ; drives). A legacy FD is migrated by the DEL /
        ; REBUILD maintenance program, not by W.
fw_leg:
        call    find_free
        ret     c
        ld      (fw_entry), hl
        ld      a, (dirblk)
        ld      (fw_eblk), a
        call    dir_load0               ; header block
        ret     c
        ld      hl, (DIRBUF + 6)        ; next free record
        ld      (fw_start), hl
        IF      NOT DEFINED TARGET_MZ80K
        call    fw_resmax               ; ALLOC reserve-max:
        jr      nc, fw_leg2             ; reserve to capacity
        ld      hl, (fs_cap)
        ld      de, (fw_start)
        or      a
        sbc     hl, de
        jp      z, fw_fail              ; no room at all
        jp      c, fw_fail
        ld      (fw_sec), hl
        ENDIF
fw_leg2:
        ld      hl, (fw_start)
        ld      de, (fw_sec)
        add     hl, de
        ld      (fw_newfree), hl
        ld      de, (fs_cap)
        inc     de                      ; one past the last block
        or      a
        sbc     hl, de
        jp      nc, fw_fail            ; disk full
        ld      hl, (fw_newfree)
        ld      (DIRBUF + 6), hl
        call    dir_save_n              ; header saved
        ret     c
        ld      a, (fw_eblk)            ; entry block back
        ld      (dirblk), a
        call    dir_load_n
        ret     c
        jp      fw_allocated
fw_alloc1:
        IF      NOT DEFINED TARGET_MZ80K
        ; ALLOC reserve-max: fw_sec = largest extent
        call    fw_resmax
        jr      nc, fw_ff0
        ld      hl, 0
        ld      (fw_sec), hl            ; running maximum
        ld      a, (IDXBUF + 4)
        or      a
        jp      z, fw_fail              ; no extents: full
        ld      b, a
        ld      hl, IDXBUF + 8
fw_max:
        push    bc
        push    hl
        inc     hl
        inc     hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)                 ; de = extent length
        ld      hl, (fw_sec)
        or      a
        sbc     hl, de                  ; max - length
        jr      nc, fw_max2
        ld      (fw_sec), de
fw_max2:
        pop     hl
        ld      de, 4
        add     hl, de
        pop     bc
        djnz    fw_max
        ENDIF
fw_ff0:
        ; first-fit over the free index in IDXBUF
        ld      a, (IDXBUF + 4)
        or      a
        jp      z, fw_fail              ; no extents: full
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
        jp      fw_fail                ; no fitting extent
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
        ret     c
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
        ret     c
fw_newent:
        call    find_free
        ret     c
        ld      (fw_entry), hl
        ld      a, (dirblk)
        ld      (fw_eblk), a
fw_allocated:
        ld      a, (fw_kind)
        or      a
        jr      z, fw_all2              ; reuse: rsec already set
        ld      hl, (fw_sec)
        ld      (fw_rsec), hl
fw_all2:
        IF      NOT DEFINED TARGET_MZ80K
        ld      a, (fw_op)
        or      a
        jr      z, fw_write
        ld      hl, (fw_start)          ; ALLOC: hand the extent
        ld      de, (fw_rsec)           ; to the caller
        or      a
        ret
        ENDIF
fw_write:
        ld      hl, (fw_start)
        ld      (fw_rec), hl
        ld      hl, (fw_addr)
        ld      (fw_ptr), hl
        ld      hl, (fw_sec)
        ld      (fw_cnt), hl
fw_wlp:
        ld      hl, (fw_cnt)
        ld      a, h
        or      l
        jp      z, fw_fillentry         ; length 0: entry only
        dec     hl
        ld      (fw_cnt), hl
        ld      de, (fw_rec)
        ld      hl, (fw_ptr)
        call    fs_write
        ret     c
        ld      hl, (fw_rec)
        inc     hl
        ld      (fw_rec), hl
        ld      hl, (fw_ptr)
        ld      de, 256
        add     hl, de
        ld      (fw_ptr), hl
        jr      fw_wlp

        IF      NOT DEFINED TARGET_MZ80K
; fw_commit_core: SVC_FS_COMMIT (see the section header).
fw_commit_core:
        IF      DEFINED TARGET_X1
        ld      hl, (fsm_pend)          ; module ALLOC pending?
        ld      a, h
        or      l
        jp      nz, fsm_compat_commit
        ENDIF
        ld      hl, (fw_len)            ; used sectors
        ld      a, h
        or      l
        jr      z, fwc_used0
        dec     hl
        ld      l, h
        ld      h, 0
        inc     hl
        jr      fwc_used
fwc_used0:
        ld      hl, 0
fwc_used:
        ld      (fw_cnt), hl
        ld      de, (fw_rsec)
        ex      de, hl
        or      a
        sbc     hl, de                  ; reserved - used
        jp      c, fw_fail              ; streamed past reserve
        ld      a, (fw_eblk)            ; fill the entry first
        ld      (dirblk), a
        call    dir_load_n
        ret     c
        call    fw_fillentry2
        ret     c
        ; return the unused tail / free the old entry
        ld      a, (fs_mode)
        cp      1
        jr      nz, fwc_legacy
        call    idx_load
        ret     c
        ld      hl, (fw_rsec)
        ld      de, (fw_cnt)
        or      a
        sbc     hl, de                  ; tail sectors
        jr      z, fwc_old
        ex      de, hl
        ld      hl, (fw_start)
        push    de
        ld      de, (fw_cnt)
        add     hl, de                  ; tail start
        pop     de
        call    fs_free_extent          ; clobbers fw_start
fwc_old:
        ld      a, (fw_op)
        cp      2
        jp      nz, fw_flush
        ld      hl, (fw_ostart)
        ld      de, (fw_osec)
        call    fs_free_extent
        jr      fwc_freeold
fwc_legacy:
        ld      a, (fw_kind)
        or      a
        jr      z, fwc_oldleg           ; reuse: next-free stands
        ld      hl, (fw_rsec)
        ld      de, (fw_cnt)
        or      a
        sbc     hl, de
        jr      z, fwc_oldleg           ; used the whole reserve
        call    dir_load0               ; shrink next-free to
                                        ; start + used
        ret     c
        ld      hl, (fw_start)
        ld      de, (fw_cnt)
        add     hl, de
        ld      (DIRBUF + 6), hl
        call    dir_save_n
        ret     c
fwc_oldleg:
        ld      a, (fw_op)
        cp      2
        jr      z, fwc_freeold
        jr      fw_flush
fwc_freeold:
        ld      a, (fw_oeblk)
        ld      (dirblk), a
        call    dir_load_n
        ret     c
        ld      hl, (fw_oentry)
        ld      (hl), 0
        call    dir_save_n
        ret     c
        jr      fw_flush
        ENDIF

; fw_fillentry: fill (fw_entry) from NAMEBUF/fw_start/
; fw_len/fw_load, save its block (in DIRBUF), flush.
fw_fillentry:
        call    fw_fillentry2
        ret     c
        jr      fw_flush
fw_fillentry2:
        ld      hl, NAMEBUF
        ld      de, (fw_entry)
        IF      DEFINED TARGET_X1
        call    fsm_copy10
        ELSE
        ld      bc, 10
        ldir
        ENDIF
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
        ld      de, (fw_load)
        ld      (hl), e
        inc     hl
        ld      (hl), d
        jp      dir_save_n              ; the entry's block
fw_flush:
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
        or      a                       ; carry clear: success
        ret
        IF      NOT DEFINED TARGET_MZ80K
; fw_resmax: carry = ALLOC with fw_sec = 0 (reserve-max).
fw_resmax:
        ld      a, (fw_op)
        or      a
        ret     z
        ld      hl, (fw_sec)
        ld      a, h
        or      l
        ret     nz
        scf
        ret
        ENDIF
; fw_oldstart: de = start record of (fw_entry).
fw_oldstart:
        ld      hl, (fw_entry)
        ld      de, 10
        add     hl, de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ret
fw_fail:
        scf
        ret

; fr_load_byname: load the file named in NAMEBUF to its
; recorded load address, silently. carry set on any failure
; (unreadable disk, no such file, read error). Shared by the
; R command and the boot-time GTLEDIT load (roadmap 175).
fr_load_byname:
        call    fs_begin
        ret     c
        IF      DEFINED TARGET_X1
        ld      a, (fs_mode)
        cp      3
        jr      c, fr_old
        ld      a, (fsm_loading)
        or      a
        jp      z, fsm_compat_load_entry ; module root (3.7.3)
fr_old:
        ENDIF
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
        ; roadmap 83: a load-address override (R name addr)
        ; replaces the recorded address; consumed here so a
        ; later plain load is unaffected. 0 = none (the boot
        ; clear of the shared cells establishes it).
        ld      hl, (fr_ovr)
        ld      a, h
        or      l
        jr      z, fr_noovr
        ld      (fr_ptr), hl
        ld      hl, 0
        ld      (fr_ovr), hl
fr_noovr:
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
        jr      z, fr_done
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
fr_done:
        ; Restore fr_ptr to the load address (roadmap 163-S2).
        ; The read advanced it by (full records x 256), so a
        ; caller comparing it with the recorded load address
        ; (front_load) or launching from it (the minimal
        ; monitor's R) would use the wrong address. The load
        ; address is fr_ptr minus (high byte of fr_size)<<8.
        ld      hl, (fr_ptr)
        ld      a, (fr_size + 1)
        ld      b, a
        ld      a, h
        sub     b
        ld      h, a
        ld      (fr_ptr), hl
        or      a                       ; carry clear: success
        ret
