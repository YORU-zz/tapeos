; fs1prog.inc - FS1 file layer for standalone TOSD programs
; (the DEL / REBUILD maintenance programs). The shell's
; resident layer (cmd_media.inc) cannot be called from a
; disk program, so - like every other TOSD tool - these
; programs embed their own copy; this include is that copy,
; shared by the two maintenance programs only.
;
; The including program defines, before the include:
;   IOCS_BASE   IOCS table address (0xE400 / 0xC400)
;   DIRBUF      directory sector buffer (256 bytes)
;   IDXBUF      free-index sector buffer (256 bytes)
; and provides its own print / input code. Layer state and
; the find contract mirror cmd_media.inc: fs_begin sets
; fs_mode (0 = legacy, 1 = FS1, 2 = FS1 read-only), and
; find_entry / find_free leave the found block in DIRBUF
; with (dirblk) naming it.
;
; Unlike the resident layer, this copy DOES carry
; fs_migrate (a legacy FD is migrated in place by the
; maintenance programs; the resident W keeps the legacy
; append rule - see cmd_media.inc) and a merging
; fs_free_extent (the resident one only inserts).

C_CONOUT        equ     IOCS_BASE + 3 * 2
C_PRTMSG        equ     IOCS_BASE + 3 * 3
C_CRLF          equ     IOCS_BASE + 3 * 4
C_GETLIN        equ     IOCS_BASE + 3 * 5
C_HEX16         equ     IOCS_BASE + 3 * 9
C_DREAD         equ     IOCS_BASE + 3 * 15
C_DWRITE        equ     IOCS_BASE + 3 * 16
C_RREAD         equ     IOCS_BASE + 3 * 24
C_RWRITE        equ     IOCS_BASE + 3 * 25
C_MINFO         equ     IOCS_BASE + 3 * 31
DIRREC          equ     32
DATAREC0        equ     48
FS_CURDRV         equ     0e904h          ; kernel drive cell:
                                        ; 0 = FD0, 1 = RD0,
                                        ; 2 = RD1 (X1 classic)

; hd_rec_io is included only when the program defines
; FS1_HDIO (DIR/DEL/REN/COPY/FSUTIL/CFIO): the helper
; is ~90 bytes and several fs1prog includers sit at
; their seat caps.  Without it drive 3 fails defined
; in fs_begin and the record routes below.
        IF      DEFINED FS1_HDIO
; hd_rec_io: a = driver function (1 read /
; 2 write), de = block, hl = buffer; drive 3 =
; HD0: (spec 2.17).  Embedded SASI body
; (src/hdbody.inc, the fs2_core hd_io rule: the
; pool resident does not survive seat loads).
; Preserves bc/de/hl on success; carry + A = 1
; when no device answers.
hd_rec_io:
        jp      hb_iface
        include "src/hdbody.inc"
LO_C_DREAD      equ     C_DREAD
LO_C_DWRITE     equ     C_DWRITE
LO_C_RREAD      equ     C_RREAD
LO_C_RWRITE     equ     C_RWRITE
LO_C_MINFO      equ     C_MINFO
        include "src/lobody.inc"
        ENDIF

; rd_pre / rd_post: the kernel picks the RAMDISK unit
; from cur_drv, so select (fs_drv) around a RAMDISK
; transfer and restore the caller's drive.  rd_post
; preserves the transfer's carry (and A).
rd_pre:
        ld      a, (FS_CURDRV)
        ld      (fs_savdrv), a
        ld      a, (fs_drv)
        ld      (FS_CURDRV), a
        ret
rd_post:
        push    af
        ld      a, (fs_savdrv)
        ld      (FS_CURDRV), a
        pop     af
        ret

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
        IF      DEFINED FS1_HDIO
        cp      3
        jr      nz, dln_lo
        ld      hl, DIRBUF
        ld      a, 1
        jp      hd_rec_io
dln_lo:
        IF      NOT DEFINED FS1_LO_LEGACY_OFF
        cp      4
        jr      nz, dln_ram
        ld      hl, DIRBUF
        ld      a, 1
        jp      lo_rec_io
        ENDIF
dln_ram:
        ENDIF
        ld      hl, DIRBUF
        call    rd_pre
        call    C_RREAD
        jp      rd_post

        IF      NOT DEFINED FMT_MINIMAL
; dir_load0: DIRBUF <- directory block 0 of (fs_drv)
dir_load0:
        xor     a
        ld      (dirblk), a
        jr      dir_load_n
        ENDIF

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
        IF      DEFINED FS1_HDIO
        cp      3
        jr      nz, dsn_lo
        ld      hl, DIRBUF
        ld      a, 2
        jp      hd_rec_io
dsn_lo:
        IF      NOT DEFINED FS1_LO_LEGACY_OFF
        cp      4
        jr      nz, dsn_ram
        ld      hl, DIRBUF
        ld      a, 2
        jp      lo_rec_io
        ENDIF
dsn_ram:
        ENDIF
        ld      hl, DIRBUF
        call    rd_pre
        call    C_RWRITE
        jp      rd_post

; idx_load / idx_save: IDXBUF <-> free index sector
idx_load:
        ld      de, (fs_idxrec)
        ld      hl, IDXBUF
        ld      a, (fs_drv)
        or      a
        jp      z, C_DREAD
        IF      DEFINED FS1_HDIO
        cp      3
        jr      nz, idxl_lo
        ld      a, 1
        jp      hd_rec_io
idxl_lo:
        IF      NOT DEFINED FS1_LO_LEGACY_OFF
        cp      4
        jr      nz, idxl_ram
        ld      a, 1
        jp      lo_rec_io
        ENDIF
idxl_ram:
        ENDIF
        call    rd_pre
        call    C_RREAD
        jp      rd_post

idx_save:
        ld      de, (fs_idxrec)
        ld      hl, IDXBUF
        ld      a, (fs_drv)
        or      a
        jp      z, C_DWRITE
        IF      DEFINED FS1_HDIO
        cp      3
        jr      nz, idxs_lo
        ld      a, 2
        jp      hd_rec_io
idxs_lo:
        IF      NOT DEFINED FS1_LO_LEGACY_OFF
        cp      4
        jr      nz, idxs_ram
        ld      a, 2
        jp      lo_rec_io
        ENDIF
idxs_ram:
        ENDIF
        call    rd_pre
        call    C_RWRITE
        jp      rd_post

; fs_begin: establish the layer state for (fs_drv).
; DIRBUF <- effective header via MINFO (spec 3.6); the FS1
; index (if any) is loaded into IDXBUF and checked.
; carry = unreadable / no "TOSD" / broken descriptor.
fs_begin:
        ld      a, (fs_drv)
        cp      3
        jr      z, fsb_hd
        IF      NOT DEFINED FS1_LO_LEGACY_OFF
        cp      4
        jr      z, fsb_lo
        ENDIF
        ld      hl, DIRBUF
        call    C_MINFO
        ret     c
        jr      fs_setup
        IF      NOT DEFINED FS1_LO_LEGACY_OFF
fsb_lo:
        IF      NOT DEFINED FS1_HDIO
        scf                             ; no LO route here
        ret
        ELSE
        IF      NOT DEFINED LO_NO_CHECKVOL
        call    lo_check_vol            ; bound + medium
        ret     c                       ; fingerprint
        ENDIF
        ld      de, 0
        ld      hl, DIRBUF
        ld      a, 1
        call    lo_rec_io
        ret     c
        jr      fsb_mgchk
        ENDIF
        ENDIF
fsb_hd:
        IF      NOT DEFINED FS1_HDIO
        scf                             ; no HD route here
        ret
        ELSE
        ; HD0: MINFO has no drive 3; the raw descriptor
        ; is block 0 (spec 2.17).  A ver.1 volume lands
        ; in fs_setup's read-only mode 2 as on FD/RD;
        ; the FS2 services own its writes.
        ld      de, 0
        ld      hl, DIRBUF
        ld      a, 1
        call    hd_rec_io
        ret     c
fsb_mgchk:
        ld      hl, DIRBUF
        ld      de, dir_magic2
        ld      b, 4
fsb_mg:
        ld      a, (de)
        cp      (hl)
        jr      nz, fsb_bad
        inc     hl
        inc     de
        djnz    fsb_mg
        jr      fs_setup
fsb_bad:
        scf
        ret
        ENDIF
dir_magic2:
        db      "TOSD"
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
        ld      a, 8                    ; RAMDISK: FS1 blocks (256)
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
        and     5                       ; FS1 (bit0+bit2):
        jr      z, fss_legacy           ; module owns writes
        cp      1
        jr      nz, fss_ro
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

; fs_is_ver1: carry set when DIRBUF (the descriptor left
; by fs_begin) is an FS1 ver.1 volume (generation 3 +
; flag bit1, spec 3.7.2).  The ver.0 tools must refuse
; such a volume outright: REBUILD in particular would
; otherwise "repair" it by rewriting the index and the
; descriptor from the empty old directory area, which
; destroys the ver.1 volume.  (A pre-ver.1 REBUILD binary
; cannot be stopped by the format; that residual danger
; is documented in spec 3.7.2.)
fs_is_ver1:
        ld      a, (DIRBUF + 4)
        cp      3
        jr      nz, fsv_no
        ld      a, (DIRBUF + 14)
        and     2
        jr      z, fsv_no
        scf
        ret
fsv_no:
        or      a
        ret

; idx_check: IDXBUF sanity (spec 3.7): count <= 62, every
; extent has len > 0, lies inside [fs_dstart, fs_cap), is
; ascending and non-overlapping, and no extent overlaps a
; live directory entry (paged scan). carry = insane.
; Clobbers DIRBUF. (Same code as the resident layer.)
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
        jr      c, ixc_blk
        or      a
        ret

; flush_fd: FD flush assist - the established workaround
; for the emulator core's deferred disk write-back (the
; same read-record-0 trick SCED/MDV/CALC use): after a
; batch of saves, read record 0 into IDXBUF so pending
; writes reach the image. No-op on RAMDISK. WARNING:
; IDXBUF is clobbered - reload the index (idx_load)
; before any further FS1 allocation/free in the same
; session (DEL's migrate path does; roadmap 180).
flush_fd:
        ld      a, (fs_drv)
        or      a
        ret     nz
        ld      de, 0
        ld      hl, IDXBUF
        jp      C_DREAD

        IF      DEFINED FS1_MIGRATE
; fs_migrate: legacy FD -> FS1 in place (spec 3.7).
; (fs_drv) must be 0 and fs_begin must have run: the
; total comes from (fs_cap), i.e. MINFO's media-driven
; legacy completion (1280 on 2D, 2464 on 2HD, 180). Zeroes directory blocks 1..7, builds
; the index at record 40 with the single extent
; [old +6, (fs_cap)), rewrites the header (+4=2, +5=8,
; descriptor, +6 pinned). FS1 state set. carry = error.
; (Same code as the 2026-12-02 spike's resident version;
; the resident layer no longer carries it - see the file
; header of cmd_media.inc for why it lives here.)
fs_migrate:
        xor     a
        ld      (dirblk), a
        call    dir_load_n
        ret     c
        ld      hl, (DIRBUF + 6)
        ld      (fw_start), hl          ; old next-free
        ld      hl, IDXBUF              ; scratch: zero sector
        xor     a
        ld      b, 0
fm_z:
        ld      (hl), a
        inc     hl
        djnz    fm_z
        ld      a, 1
fm_zl:
        push    af
        ld      e, a
        ld      d, 0
        ld      hl, DIRREC
        add     hl, de
        ex      de, hl                  ; de = DIRREC + block
        ld      hl, IDXBUF
        call    C_DWRITE
        jr      c, fm_zerr              ; carry BEFORE pop af
        pop     af
        inc     a
        cp      8
        jr      c, fm_zl
        jr      fm_built
fm_zerr:
        pop     af
        scf
        ret
fm_built:
        ld      hl, idx_magic
        ld      de, IDXBUF
        ld      bc, 4
        ldir
        ld      a, 1
        ld      (IDXBUF + 4), a
        ld      hl, (fw_start)
        ld      (IDXBUF + 8), hl
        ld      hl, (fs_cap)
        ld      de, (fw_start)
        or      a
        sbc     hl, de
        ld      (IDXBUF + 10), hl
        ld      de, 40
        ld      hl, IDXBUF
        call    C_DWRITE
        ret     c
        ; header (DIRBUF still holds block 0)
        ld      a, 2
        ld      (DIRBUF + 4), a
        ld      a, 8
        ld      (DIRBUF + 5), a
        ld      hl, DATAREC0
        ld      (DIRBUF + 8), hl
        ld      hl, (fs_cap)
        ld      (DIRBUF + 10), hl
        ld      (DIRBUF + 6), hl        ; +6 pinned to the end
        ld      hl, 40
        ld      (DIRBUF + 12), hl
        ld      a, (DIRBUF + 14)
        or      1
        ld      (DIRBUF + 14), a
        xor     a
        ld      (dirblk), a
        call    dir_save_n
        ret     c
        ld      a, 1
        ld      (fs_mode), a
        ld      a, 8
        ld      (fs_nblk), a
        ld      hl, DATAREC0
        ld      (fs_dstart), hl
        ld      hl, 40
        ld      (fs_idxrec), hl
        or      a
        ret

        ENDIF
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

; find_entry: NAMEBUF vs the directory entries, all blocks,
; exact match only (creation / existence judgements: case
; variants coexist). find_entry_fold is the read-side
; form: exact match first, then case-folded, so legacy
; upper-case volumes stay reachable from a lower-case
; name and a stored lower-case name from an upper-case
; one (the nucleus find_entry semantics). Requires
; fs_begin. -> hl = entry address (in DIRBUF) and
; (dirblk) = its block, carry clear; or carry set.
; find_entry_fold is included only when the program
; defines FS1_FOLD (several includers sit at their
; seat caps; CFIO among them).
        IF      DEFINED FS1_FOLD
find_entry_fold:
        ld      a, 1
        db      001h                    ; skip next ld a,n
        ENDIF
find_entry:
        IF      DEFINED FS1_FOLD
        ld      a, 0
        ld      (fe_fold), a            ; 1 = two-pass
        xor     a
        ld      (fe_pass), a            ; pass 0: exact
        ENDIF
fe_scan:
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
        IF      DEFINED FS1_FOLD
        jr      z, fe_eq
        ld      a, (fe_pass)
        or      a
        jr      z, fe_dif               ; exact pass
        ld      a, (de)
        xor     (hl)
        cp      32
        jr      nz, fe_dif
        ld      a, (de)                 ; xor was 32: a
        and     0dfh                    ; letter either case
        cp      'A'                     ; means (hl) is the
        jr      c, fe_dif               ; opposite case
        cp      'Z' + 1
        jr      nc, fe_dif
fe_eq:
        ELSE
        jr      nz, fe_dif
        ENDIF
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
        IF      DEFINED FS1_FOLD
        ld      a, (fe_fold)
        or      a
        jr      z, fe_fail               ; exact only
        ld      a, (fe_pass)
        or      a
        jr      nz, fe_fail             ; folded pass done
        inc     a
        ld      (fe_pass), a
        jr      fe_scan
        ENDIF
fe_fail:
        scf
        ret
        IF      DEFINED FS1_FOLD
fe_fold: db     0
fe_pass: db     0
        ENDIF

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

; fs_free_extent: register the free extent [hl, hl+de)
; with the FS1 free index in IDXBUF, MERGING with touching
; neighbours (spec 3.7) and keeping the sorted order; the
; index is saved. No-op unless fs_mode = 1 and de > 0.
; carry = index full and no merge possible (the extent
; then leaks until REBUILD). Uses (fw_start) / (fw_rec)
; as scratch; touches IDXBUF only, DIRBUF is preserved.
fs_free_extent:
        ld      a, (fs_mode)
        cp      1
        ret     nz
        ld      a, d
        or      e
        ret     z
        ld      (fw_start), hl          ; new start
        add     hl, de
        ld      (fw_rec), hl            ; new end
        xor     a
        ld      (fw_next), a            ; next-merge flag
        ; scan for the insertion point: the first extent
        ; whose start is above the new start. b = extents
        ; from that one on (including it); hl = its pointer.
        ld      a, (IDXBUF + 4)
        ld      b, a
        ld      hl, IDXBUF + 8
        or      a
        jp      z, ffe_ins
ffe_scan:
        push    hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)                 ; de = extent start
        ld      hl, (fw_start)
        or      a
        sbc     hl, de                  ; new - extent start
        pop     hl
        jr      c, ffe_here             ; extent starts higher
        ld      de, 4
        add     hl, de
        djnz    ffe_scan
ffe_here:
        ; merge with the NEXT extent (at hl) if it touches:
        ; new end == next start -> next grows downward.
        ld      a, b
        or      a
        jr      z, ffe_prev             ; no next extent
        push    hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)                 ; de = next start
        ld      hl, (fw_rec)
        or      a
        sbc     hl, de                  ; new end - next start
        pop     hl
        jr      nz, ffe_prev
        ; next merges: remember it in (fw_next) = 1 and let
        ; the combined extent end at next's end.
        push    hl
        inc     hl
        inc     hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)                 ; de = next length
        ld      hl, (fw_rec)
        add     hl, de                  ; combined end
        ld      (fw_rec), hl
        pop     hl
        ld      a, 1
        ld      (fw_next), a
ffe_prev:
        ; merge with the PREVIOUS extent (at hl-4) if it
        ; touches: prev end == new start -> prev grows to
        ; the combined end; a merged next is then removed.
        ld      de, IDXBUF + 8
        push    hl
        or      a
        sbc     hl, de
        pop     hl
        jr      z, ffe_none             ; no previous extent
        push    hl                      ; insertion pointer
        dec     hl
        dec     hl
        dec     hl
        dec     hl                      ; hl -> previous extent
        push    bc                      ; save remaining count
        push    hl                      ; previous pointer
        ld      e, (hl)
        inc     hl
        ld      d, (hl)                 ; de = prev start
        inc     hl
        ld      c, (hl)
        inc     hl
        ld      b, (hl)                 ; bc = prev length
        ex      de, hl                  ; hl = prev start
        add     hl, bc                  ; hl = prev end
        ld      de, (fw_start)
        or      a
        sbc     hl, de                  ; prev end - new start
        pop     hl                      ; hl -> previous extent
        pop     bc                      ; remaining count back
        jr      nz, ffe_pnomerge
        ; prev merges: prev length = combined end - prev
        ; start; drop the next extent if it merged too.
        ld      e, (hl)
        inc     hl
        ld      d, (hl)                 ; de = prev start
        inc     hl                      ; hl -> prev length
        push    hl
        ld      hl, (fw_rec)
        or      a
        sbc     hl, de                  ; hl = combined length
        ex      de, hl
        pop     hl
        ld      (hl), e
        inc     hl
        ld      (hl), d                 ; prev length updated
        pop     hl                      ; insertion pointer
        ld      a, (fw_next)
        or      a
        jp      z, idx_save             ; done (index saved)
        ; remove the next extent at hl (shift tail up)
        call    ffe_remove
        jp      idx_save
ffe_pnomerge:
        pop     hl                      ; insertion pointer
ffe_none:
        ; no merge with prev. If next merged, rewrite it in
        ; place: start = new start, end = combined end.
        ld      a, (fw_next)
        or      a
        jr      z, ffe_ins
        ld      de, (fw_start)
        ld      (hl), e
        inc     hl
        ld      (hl), d
        inc     hl
        push    hl
        ld      hl, (fw_rec)
        ld      de, (fw_start)
        or      a
        sbc     hl, de                  ; combined length
        ex      de, hl
        pop     hl
        ld      (hl), e
        inc     hl
        ld      (hl), d
        jp      idx_save
ffe_ins:
        ; insert at hl (b = extents at/after hl)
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

; ffe_remove: remove the extent at hl from IDXBUF (shift
; the tail up by 4, count - 1). b = extents from hl on
; (including the removed one). Clobbers the count only;
; the caller saves the index.
ffe_remove:
        dec     b
        ld      a, b
        or      a
        jr      z, ffr_done
        push    hl
        ld      l, b
        ld      h, 0
        add     hl, hl
        add     hl, hl                  ; hl = bytes to move
        ld      b, h
        ld      c, l                    ; bc = byte count
        pop     hl
        push    hl
        ld      d, h
        ld      e, l                    ; de = destination
        inc     hl
        inc     hl
        inc     hl
        inc     hl                      ; hl = source
        ldir
        pop     hl
ffr_done:
        ld      a, (IDXBUF + 4)
        dec     a
        ld      (IDXBUF + 4), a
        ret

; parse_name: hl = line text -> NAMEBUF (10 bytes, space
; padded, case preserved). Token ends at space, TAB or NUL
; (spec 3.4: TAB terminates, as in EDAS); control bytes
; and DEL inside the token are an error, as is an empty
; or over-long token. carry = error. hl ends past the
; token. (The shell's parse_name with the same rules.)
parse_name:
        push    hl
        ld      hl, NAMEBUF
        ld      b, 10
        ld      a, ' '
pn_sp:
        ld      (hl), a
        inc     hl
        djnz    pn_sp
        pop     hl
        ld      de, NAMEBUF
        ld      c, 0                    ; c = char count
pn_lp:
        ld      a, (hl)
        cp      ' '
        jr      z, pn_end
        or      a
        jr      z, pn_end
        cp      09h                     ; TAB ends the token too
        jr      z, pn_end
        cp      20h
        jr      c, pn_bad               ; control bytes banned
        cp      7fh
        jr      z, pn_bad               ; DEL banned
        ld      a, c
        cp      10
        jr      nc, pn_bad              ; token too long
        ld      a, (hl)
        ld      (de), a
        inc     hl
        inc     de
        inc     c
        jr      pn_lp
pn_end:
        ld      a, c
        or      a
        jr      z, pn_bad
        or      a                       ; carry = 0
        ret
pn_bad:
        scf
        ret

upcase:
        cp      'a'
        ret     c
        cp      'z' + 1
        ret     nc
        and     0dfh
        ret

; --- layer variables ---
dirblk:         db      0
fs_drv:         db      0
fs_savdrv:      db      0
fs_mode:        db      0
fs_nblk:        db      1
fs_expblk:      db      8
fs_dstart:      dw      0
fs_cap:         dw      0
fs_idxrec:      dw      0
fw_start:       dw      0
fw_rec:         dw      0
fw_newfree:     dw      0
fw_next:        db      0
NAMEBUF:        ds      10
idx_magic:      db      "TOSF"
