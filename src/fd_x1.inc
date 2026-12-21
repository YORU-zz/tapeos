; fd_x1.inc - X1 FD (15-16) and RAMDISK/EMM (24-26) IOCS.
; ---------------------------------------------------------------
; Floppy disk support for IOCS entries 15-16 (M4).
;
; The FDC is a uPD765-style controller at ports 0ff8h-0ffch.
; The compatible IPL disconnects itself at boot, so its disk
; READ entry (021ah) cannot be called; this re-implements the
; same programmed-I/O protocol the IPL uses (LOADFILE /
; FDC_SEEK / FDC_READ in the IPL source): select drive+side
; with the motor on, SEEK (data register = track, command
; 01eh), set the sector register, issue READ (080h) or WRITE
; (0a0h), then move bytes one at a time gated on the DRQ bit.
;
; One difference from the IPL: completion is detected by
; counting the 256 bytes of the sector, not by watching BUSY
; drop -- in this core the status BUSY bit can be held up by
; the seek-sound timer (fddmtr curevent feeds getstat), while
; the error bits in the final status are exact. Polling is
; also kept well under the core's lost-data threshold (the
; data register is touched within a few status reads).
;
; Media switching (roadmap 179): the FDC media selection
; (2D at reset; reading port 0ffeh selects 2HD, 0fffh
; selects 2D) gates every access in the core, so a true
; 2HD medium is unreachable until the guest reads 0ffeh.
; The guest cannot see the image type, so fd_xfer detects
; it by access: try the current selection, on failure
; switch the selection and retry, and on a second failure
; switch back and try once more. The third attempt covers
; a selection changed behind our back (a guest program
; that read 0ffeh/0fffh itself, desynchronising fd_media):
; the switch-back resynchronises fd_media with the FDC, so
; that attempt runs with the selection fd_media records.
; A media mismatch fails at SEEK, before any byte moves,
; so retrying a write cannot duplicate or corrupt data;
; a genuine error (no disk, write protect, CRC) simply
; fails three times and the selection ends where it
; started. On the success path nothing is read from
; 0ffeh/0fffh, so a 2D medium sees exactly the access
; sequence it saw before this change. The compatible IPL
; never reads 0ffeh, so booting from a 2HD system disk
; alone still stops in the IPL; what this enables is
; 2HD data access after a 2D boot (and swapping back).
; ---------------------------------------------------------------

; DREAD (15): read one 256-byte sector.
;   de = record number, hl = buffer. carry = error.
;   bc/de/hl preserved.
i_dread:
        ld      a, 080h
        jr      fd_io

; DWRITE (16): write one 256-byte sector.
;   de = record number, hl = buffer. carry = error.
;   bc/de/hl preserved.
i_dwrite:
        ld      a, 0a0h
fd_io:
        push    bc
        push    de
        push    hl
        ld      (fd_rec), de
        ld      (fd_buf), hl
        ld      (fd_cmd), a
        call    fd_xfer
        pop     hl
        pop     de
        pop     bc
        ret

; ---------------------------------------------------------------
; RAMDISK on EMM, IOCS entries 24-26 (M5).
;
; Storage is the X1 EMM (expansion memory) at ports
; 0d00h-0d03h, with the interface the compatible IPL uses
; for EMM boot (address L/M/H registers + a data port that
; auto-increments the address). The stock xmil core left
; those ports on dummy handlers; the M5 core patch
; implements the device (1 MB backing store, zeroed on
; reset - see README "EMM (core patch, M5)").
;
; One block is 256 bytes at EMM byte address block * 256.
; RINIT sets the size (dynamic reconfiguration). Until
; 2026-12-17 the size was capped at RDMAX = 256 blocks =
; 64 KB, the in-fiction IOCS spec shared by the X1/MZ
; common monitor (ep.19), on purpose. The cap is now
; lifted on an EMM pool extent (rd_base <> 0): the block
; number is 16-bit throughout, so the extent size is the
; only bound. The classic base-0 area stays bounded by
; RDMAX because EMM pages 0-15 are the pool's RDSK
; reservation and pages 16+ belong to other reservations
; (SCED/FRNT/...); a larger classic RAMDISK would stomp
; them. The front's numeric I form therefore routes a
; request above 256 blocks onto a pool extent (spec 2.4).
; An exhibit-A build (KCFG_RAMDISK_NOVEL64 = 1) keeps the
; 64 KB cap everywhere, as the novel form.
;
; Two units (2026-12-17): RD0 is cur_drv = 1, RD1 is
; cur_drv = 2 (X1 classic only). The rd_* shared cells
; describe the active unit; rd_ensure swaps the inactive
; unit's shadow (data_x1.inc) in at every RREAD/RWRITE/
; RINIT entry, keyed on cur_drv, so a direct R* caller
; with cur_drv 0/1 still sees RD0 exactly as before.
; GRAM-composite and main-memory backings are singletons:
; at most one unit may hold a non-EMM backing.
;
; Byte counting cannot use the b register: with bc = EMM_D,
; b is the port's high byte (0dh). The transfer loops use
; plain in/out with an e-register counter. Block I/O
; instructions are NOT used: in this core (as on a real
; Z80) OUTI decrements b BEFORE the write, so the byte
; would go to port 0c03h instead of 0d03h and be dropped
; (INI reads before decrementing, which is why the IPL's
; ini-based EMM read works). This cost a debugging round
; in M5: RWRITE silently dropped every byte while RREAD
; and the RINIT probe (plain in/out) worked fine.
; ---------------------------------------------------------------

; emm_setblk: point the EMM address at block de (de * 256).
;   destroys af, bc.
emm_setblk:
        ld      bc, EMM_L
        xor     a
        out     (c), a                  ; address low = 0
        inc     c
        out     (c), e                  ; mid = block low byte
        inc     c
        out     (c), d                  ; high = block high byte
        ret

        IF      DEFINED EMMPOOL
; rd_setbase: point the EMM address at the RAMDISK base
; block (rd_base, roadmap 121). The I command's name form
; moves the RAMDISK onto a pool extent; every access
; below adds the base, so the classic base (rd_base = 0)
; behaves exactly as before.
rd_setbase:
        ld      de, (rd_base)
        jr      emm_setblk
        ENDIF

        IF      DEFINED EXTIOCS
; ---------------------------------------------------------------
; Main-memory pool backing (roadmap 178, X1 classic only).
;
; The backing is a chain of pool blocks (spec 2.5): RAMDISK
; block N lives in pool block chain[N], resolved by walking
; the FAT from rd_mmstart. This is the segment-synthesis
; form of the brief -- the backing is a list of segments,
; one pool block each, the same type as the MZ/PC88
; two-segment backing. GRAM is not a segment here: the X1
; GRAM is cell-addressed and cannot be a linear block store
; (established in the SCED work); the window driver that
; could make it one is a separate item (roadmap 155's
; neighbourhood, pending the user's decision).
;
; The chain is a device reservation, not a pool image: it
; has NO directory entry. The pool directory is an
; executable-image directory (N R runs entries), and a
; RAMDISK entry would be a runnable entry pointing at disk
; data. The FAT marks the blocks used, so mm_countfree and
; the N listing stay honest, and MINIT refuses while the
; RAMDISK is on this backing (its format would free the
; chain under the driver -- see extiocs_x1.inc).
; ---------------------------------------------------------------

; rd_mm_walk: de = RAMDISK block -> a = pool block.
; carry = the chain ends before the block (or there is no
; chain: rd_mmstart = 0). destroys bc, hl. The walk is at
; most MEMMAXB steps; mm_fatget preserves bc, so the
; current block rides in b and the steps left in c.
rd_mm_walk:
        ld      a, (rd_mmstart)
        or      a
        jr      z, rmw_bad              ; no chain
        ld      b, a                    ; b = current block
        ld      c, e                    ; c = steps left
rmw_lp:
        ld      a, c
        or      a
        jr      z, rmw_done             ; b = pool block
        ld      a, b
        call    mm_fatget               ; hl = FAT[b]
        ld      a, h
        cp      080h
        jr      nz, rmw_bad             ; not a link: ends
        ld      b, l                    ; next block
        dec     c
        jr      rmw_lp
rmw_done:
        ld      a, b
        or      a                       ; carry clear
        ret
rmw_bad:
        scf
        ret

; rd_mm_blkaddr: de = RAMDISK block -> hl = main-memory
; address of the block. carry = walk failed.
rd_mm_blkaddr:
        call    rd_mm_walk              ; a = pool block
        ret     c
        add     a, MEMBASE / 256        ; hl = block address
        ld      h, a
        ld      l, 0
        ret

; rd_mm_freechain: free the chain headed at (rd_mmstart)
; and clear rd_mmstart. No-op when there is no chain.
; (Head-based twin of mm_freechain, which is entry-based.)
; destroys af, bc, de, hl.
rd_mm_freechain:
        ld      a, (rd_mmstart)
        or      a
        ret     z
        ld      (mm_b), a               ; cursor
rmf_lp:
        ld      a, (mm_b)
        call    mm_fatget               ; hl = FAT[b]
        push    hl
        ld      de, 0
        ld      a, (mm_b)
        call    mm_fatset               ; FAT[b] = free
        pop     hl
        ld      a, h
        cp      080h
        jr      nz, rmf_done            ; end mark: done
        ld      a, l
        ld      (mm_b), a
        jr      rmf_lp
rmf_done:
        xor     a
        ld      (rd_mmstart), a
        ret

; rd_mm_alloc: hl = blocks (1..MEMMAXB) -> a = head block
; of a fresh chain. carry = not enough free blocks (any
; partial chain is freed, so the pool is unchanged) or the
; pool is uninitialised. destroys bc, de, hl. mm_alloc1 /
; mm_fatset preserve bc, so the head rides in b and the
; previous block in c; the countdown lives in (rd_req)
; (no transfer runs during RINIT, so the cell is idle).
rd_mm_alloc:
        ld      a, h
        or      a
        jr      nz, rma_bad             ; > 255
        ld      a, l
        or      a
        jr      z, rma_bad              ; 0 blocks
        cp      MEMMAXB + 1
        jr      nc, rma_bad             ; > 64
        ld      (rd_req), hl            ; countdown
        call    mm_tmem
        jr      nz, rma_bad             ; pool not initialised
        ld      b, 0ffh                 ; head: none yet
        ld      c, 0ffh                 ; prev: none yet
rma_lp:
        call    mm_alloc1               ; a = block (end mark)
        jr      c, rma_fail             ; pool full
        ld      e, a                    ; e = this block
        ld      a, b
        cp      0ffh
        jr      nz, rma_link
        ld      b, e                    ; first block = head
        jr      rma_next
rma_link:
        ld      a, c                    ; prev block
        ld      d, 080h
        call    mm_fatset               ; FAT[prev] = link(this)
rma_next:
        ld      c, e                    ; prev = this
        ld      hl, (rd_req)
        dec     hl
        ld      (rd_req), hl
        ld      a, h
        or      l
        jr      nz, rma_lp
        ld      a, b                    ; head
        or      a                       ; carry clear
        ret
rma_fail:
        ; free the partial chain headed at b (if any)
        ld      a, b
        cp      0ffh
        jr      z, rma_bad
        ld      (rd_mmstart), a
        call    rd_mm_freechain         ; frees + clears head
rma_bad:
        scf
        ret
        ENDIF

        IF      DEFINED EXTIOCS
; rd_ensure: make the active unit match cur_drv
; (2 = RD1, anything else = RD0). rd_sel: a = unit.
; Both preserve af/bc/de/hl. The swap exchanges the
; active rd_* cells with rd_shadow field by field.
rd_ensure:
        push    af
        ld      a, (cur_drv)
        cp      2
        ld      a, 0
        jr      nz, rd_sel_a
        inc     a
rd_sel_a:
        call    rd_sel
        pop     af
        ret
rd_sel:
        push    bc
        push    de
        push    hl
        ld      hl, rd_unit
        cp      (hl)
        jr      z, rds_done
        ld      (hl), a
        ld      hl, rd_blocks           ; blocks (2)
        ld      de, rd_shadow
        ld      b, 2
        call    rds_swap
        ld      hl, rd_base             ; base/back/mmstart/
        ld      de, rd_shadow + 2       ; reqback (5, FRONT_CELL
        ld      b, 5                    ; +27..31 contiguous)
        call    rds_swap
        ld      hl, rd_gbank            ; gbank (1)
        ld      de, rd_shadow + 7
        ld      b, 1
        call    rds_swap
rds_done:
        pop     hl
        pop     de
        pop     bc
        ret
; rds_swap: exchange b bytes at hl and de.
rds_swap:
        ld      a, (de)
        ld      c, a
        ld      a, (hl)
        ld      (de), a
        ld      a, c
        ld      (hl), a
        inc     hl
        inc     de
        djnz    rds_swap
        ret
        ENDIF

; rd_check: carry set if block de is not usable (RAMDISK
; unconfigured, or de >= configured blocks). destroys hl.
rd_check:
        ld      hl, (rd_blocks)
        ld      a, h
        or      l
        jr      z, rdc_bad              ; unconfigured
        sbc     hl, de                  ; blocks - block
                                        ; (or l cleared carry)
        jr      z, rdc_bad              ; block == blocks
        ret                             ; carry = (blocks < block)
rdc_bad:
        scf
        ret

; RREAD (24) / RWRITE (25): one 256-byte RAMDISK block.
;   de = block, hl = buffer. carry = error. bc/de/hl kept.
i_rread:
        xor     a
        jr      r_io
i_rwrite:
        ld      a, 1
r_io:
        IF      DEFINED EXTIOCS
        call    rd_ensure               ; unit from cur_drv
        ENDIF
r_io_sel:                               ; unit already selected
        ld      (rd_dir), a             ; 0 read / 1 write
        push    bc
        push    de
        push    hl
        ld      (rd_blk), de
        ld      (rd_buf), hl
        call    rd_check
        jr      c, r_exit
        IF      DEFINED EXTIOCS
        ld      a, (rd_back)
        or      a
        jr      nz, r_mm                ; main-memory backing
        ENDIF
        ld      de, (rd_blk)
        IF      DEFINED EMMPOOL
        ld      hl, (rd_base)
        add     hl, de
        ex      de, hl                  ; block += base
        ENDIF
        call    emm_setblk
        ld      hl, (rd_buf)
        ld      bc, EMM_D
        ld      e, 0                    ; 256 bytes (wraps)
        ld      a, (rd_dir)             ; direction once:
        or      a                       ; separate loops, no
        jr      nz, r_wr                ; per-byte test
r_lp:
        in      a, (c)                  ; (hl) <- EMM
        ld      (hl), a
        inc     hl
        dec     e
        jr      nz, r_lp
        or      a                       ; carry clear
        jr      r_exit
r_wr:
        ld      a, (hl)                 ; EMM <- (hl)
        out     (c), a
        inc     hl
        dec     e
        jr      nz, r_wr
        or      a                       ; carry clear
r_exit:
        pop     hl
        pop     de
        pop     bc
        ret
        IF      DEFINED EXTIOCS
; r_mm: the block lives in the pool chain (roadmap 178),
; or in the GRAM composite (roadmap 194, rd_back = 2):
; blocks 0..191 are the GRAM segment (48 KB, the whole
; storage bank in GWDRV's page/line stream order, moved
; directly at block granularity - the GWDRV window image
; cannot stay resident because its 0x9000 seat is segment
; B itself), blocks 192..255 are segment B, the whole
; main-memory pool area 0x9000..0xCFFF mapped directly
; (directory/FAT blocks included, so the segment is
; exactly 64 blocks; the pool is uninitialised while the
; composite is live - see ri2_gram). This is the
; alternative composition GRAM 48 KB + pool area 16 KB =
; 64 KB: the episode-19 split GRAM 32 KB + main 32 KB
; does not fit the X1 classic memory map (spec 2.4).
r_mm:
        ld      a, (rd_back)
        cp      2
        jr      nz, r_mm_chain
        ld      a, (rd_blk)             ; block < 256 (rd_check)
        cp      192
        jr      c, r_gram
        sub     030h                    ; segment B page:
                                        ; 90h + (block - 192)
        ld      h, a
        ld      l, 0
        jr      r_mm_dir
r_mm_chain:
        ld      de, (rd_blk)
        call    rd_mm_blkaddr           ; hl = block address
        jr      c, r_exit               ; chain broken
r_mm_dir:
        ld      a, (rd_dir)
        or      a
        jr      z, r_mm_rd
        ex      de, hl                  ; write: de = destination
        ld      hl, (rd_buf)
        jr      r_mm_cp
r_mm_rd:
        ld      de, (rd_buf)
r_mm_cp:
        ld      bc, 256
        ldir
        or      a                       ; carry clear
        jr      r_exit
; r_gram: a = GRAM segment block (0..191). Port for the
; block's first byte is ((8 + block/8) << 11) +
; (block mod 8) * 256, the GWDRV stream mapping (page =
; block/16, line pair within the page); the 256 bytes are
; consecutive ports. The storage bank chosen at setup
; (rd_gbank, from GWDRV info) is selected for the transfer
; on turbo-class machines and the caller's screen-mode
; byte restored; on a stock X1 the port is absent (0FFh)
; and the display bank is the storage bank.
r_gram:
        ld      e, a                    ; block
        ld      bc, 01fd0h              ; screen-mode port
        in      a, (c)
        ld      (rd_gsav), a
        push    bc                      ; port for restore
        cp      0ffh
        jr      z, rg_port              ; stock X1: no port
        and     0efh                    ; clear access bank
        ld      d, a
        ld      a, (rd_gbank)           ; 0 / 10h access bit
        or      d
        out     (c), a
rg_port:
        ld      a, e
        and     0f8h
        rrca
        rrca
        rrca                            ; line = block / 8
        add     a, 8                    ; j = 8 + line
        add     a, a
        add     a, a
        add     a, a                    ; j << 3
        ld      b, a
        ld      a, e
        and     7                       ; cell high byte
        add     a, b
        ld      b, a                    ; bc = first port
        ld      c, 0
        ld      hl, (rd_buf)
        ld      a, (rd_dir)             ; direction once
        or      a
        jr      nz, rg_wr
rg_lp:
        in      a, (c)                  ; (hl) <- GRAM
        ld      (hl), a
        inc     hl
        inc     c
        jr      nz, rg_lp               ; 256 ports (c wraps)
        jr      rg_fin
rg_wr:
        ld      a, (hl)                 ; GRAM <- (hl)
        out     (c), a
        inc     hl
        inc     c
        jr      nz, rg_wr
rg_fin:
        pop     bc
        ld      a, (rd_gsav)
        cp      0ffh
        jr      z, rg_done
        out     (c), a                  ; restore screen mode
rg_done:
        or      a                       ; carry clear
        jp      r_exit                  ; (jp: jr range)
        ENDIF

; RINIT (26): configure the RAMDISK size (dynamic
; reconfiguration, ep.47). hl = requested blocks (1..256,
; clamped to RDMAX); hl = 0 reports the current size
; without changing it.
;   -> hl = configured blocks. carry = error (no EMM).
;   bc/de preserved; hl is the documented exception to the
;   table's register convention.
; Configuring probes the EMM with a test pattern at block 0
; (those bytes are overwritten) so that a core without the
; M5 EMM patch fails cleanly instead of silently losing
; data. The probe is also why RINIT belongs to an init:
; it is not a read-only operation.
;
; Roadmap 178: RINIT is the reconciliation point of the
; backing switch. The I command sets rd_reqback (0 = EMM,
; 1 = main-memory pool) and calls RINIT; RINIT makes the
; live backing match it. On any failure the live
; configuration (rd_back, rd_mmstart, rd_blocks) is left
; untouched -- a failed switch never silently shrinks or
; strands the RAMDISK. Direct RINIT callers see the EMM
; behaviour (rd_reqback is 0 after boot unless the I
; command set it), so the entry's contract is unchanged.
i_rinit:
        IF      DEFINED EXTIOCS
        call    rd_ensure               ; unit from cur_drv;
                                        ; a query (hl = 0)
                                        ; also swaps, so the
                                        ; rd_* cells then
                                        ; describe that unit
        ENDIF
        push    bc
        push    de
        ld      a, h
        or      l
        jp      z, ri2_query            ; hl = 0: report only
        IF      DEFINED EXTIOCS
        ld      a, (rd_reqback)
        or      a
        jr      z, ri2_emm_req
        ld      a, (rd_shadow + 4)      ; other unit's backing:
        or      a                       ; GRAM/MM are singletons
        jp      nz, ri2_fail            ; (one plane / one pool)
        ld      a, (rd_reqback)
        cp      1
        jp      z, ri2_mm               ; MM backing requested
        cp      2
        jp      z, ri2_gram             ; GRAM composite (194)
ri2_emm_req:
        ; EMM requested: probe first. The MM chain, if any,
        ; is freed only after the probe succeeds, so a failed
        ; probe leaves the old backing intact.
        ENDIF
        IF      DEFINED EMMPOOL
        ld      de, (rd_base)
        ld      a, d
        or      e
        jr      nz, ri2_extent          ; pool extent form
        ld      a, (rd_unit)
        or      a
        jp      nz, ri2_fail            ; RD1 has no classic
                                        ; area (it would alias
                                        ; RD0's pages): extent
                                        ; or MM/GRAM only
        jr      ri2_cap256
ri2_extent:
        IF      NOT KCFG_RAMDISK_NOVEL64
        jr      ri2_probe               ; extent: no cap (the
                                        ; extent size bounds)
        ENDIF
        ENDIF
ri2_cap256:
        ld      de, RDMAX + 1
        call    ri_clamp                ; hl = min(req, 256)
ri2_probe:
        ld      (rd_req), hl
        IF      DEFINED EMMPOOL
        call    rd_setbase              ; probe at the base
        ELSE
        ld      de, 0
        call    emm_setblk
        ENDIF
        call    ri_pat_setup
ri2_pw:
        ld      a, (hl)
        out     (c), a
        inc     hl
        dec     e
        jr      nz, ri2_pw
        IF      DEFINED EMMPOOL
        call    rd_setbase
        ELSE
        ld      de, 0
        call    emm_setblk
        ENDIF
        call    ri_pat_setup
ri2_pr:
        in      a, (c)
        cp      (hl)
        jr      nz, ri2_fail
        inc     hl
        dec     e
        jr      nz, ri2_pr
        IF      DEFINED EXTIOCS
        ld      a, (rd_mmstart)
        or      a
        call    nz, rd_mm_freechain     ; leaving MM backing
        ld      a, (rd_back)
        cp      2
        jr      nz, ri2_emm_set
        ; Leaving the GRAM composite (194): release the
        ; plane here, at the RINIT reconciliation point.
        ; GRAMSV cannot be reloaded for its release entry
        ; while segment B occupies its 0x9000 seat, so the
        ; kernel clears the documented GRAMST ownership
        ; cells (owner 'R' only) and hides the plane, the
        ; same end state as GRAMSV release.
        ld      a, (0e6f0h)             ; GRAMST owner
        cp      'R'
        jr      nz, ri2_emm_set
        ld      hl, 0e6f0h
        ld      b, 3
        call    clrz                    ; owner/ref/flag = 0
        call    disp_gram               ; hide (a = 0)
ri2_emm_set:
        xor     a
        ld      (rd_back), a            ; live backing = EMM
        ENDIF
        ld      hl, (rd_req)
        ld      (rd_blocks), hl
ri2_query:
        ld      hl, (rd_blocks)
        pop     de
        pop     bc
        or      a                       ; carry clear
        ret
ri2_fail:
        pop     de
        pop     bc
        scf
        ret
ri_pat: db      0a5h, 05ah, 0c3h, 03ch
ri_pat_setup:
        ld      hl, ri_pat
        ld      bc, EMM_D
        ld      e, 4                    ; (b = port high)
        ret
; ri_clamp: de = cap + 1 -> hl = min(hl, cap).
; Destroys de/af. (2026-12-17 nucleus shrink.)
ri_clamp:
        or      a
        sbc     hl, de
        jr      nc, ric_c
        add     hl, de
        ret
ric_c:
        dec     de
        ex      de, hl
        ret
        IF      DEFINED EXTIOCS
; ---------------------------------------------------------------
; ri2_mm: RINIT on the main-memory pool backing.
;   hl = requested blocks (1..256, clamped to MEMMAXB = 64).
;   The pool itself keeps 2 blocks (directory + FAT), so a
;   64-block pool supplies at most 62; a larger request
;   fails with carry (decision 5: never silently shrunk).
;   The chain is rebuilt (free, then allocate): a resize is
;   a reconfiguration, and the contents are lost -- the same
;   as the EMM probe overwriting block 0 and the I command
;   reformatting afterwards. On allocation failure the old
;   size is re-allocated (guaranteed: the blocks just freed
;   are free, and allocation needs no contiguity), so the
;   configuration is restored; only the old contents are
;   lost. An equal-size request with a chain in place only
;   probes the first block.
; ---------------------------------------------------------------
ri2_mm:
        ld      de, MEMMAXB + 1
        call    ri_clamp                ; hl = min(req, 64)
ri2m_go:
        ld      (rd_req), hl
        ; same size as now, chain in place -> probe only
        ld      de, (rd_blocks)
        or      a
        sbc     hl, de                  ; requested - current
        jr      nz, ri2m_resize
        ld      a, (rd_mmstart)
        or      a
        jr      z, ri2m_resize          ; no chain: allocate
        ld      de, 0
        call    rd_mm_blkaddr           ; hl = first block
        jr      c, ri2_fail
        call    mm_probe                ; test byte, main RAM
        jr      c, ri2_fail
        ld      hl, (rd_blocks)
        jr      ri2_query
ri2m_resize:
        ; save the old size for the rollback below
        ld      hl, (rd_blocks)
        ld      (rd_buf), hl            ; old size (idle here)
        ld      a, (rd_mmstart)
        or      a
        call    nz, rd_mm_freechain     ; free the old chain
        ld      hl, (rd_req)
        push    hl                      ; requested size: (rd_req)
                                        ; is the alloc countdown
                                        ; and reaches 0 inside
                                        ; rd_mm_alloc, so the
                                        ; request rides on the
                                        ; stack instead
        call    rd_mm_alloc             ; a = head block
        jr      c, ri2m_rollback
        ld      (rd_mmstart), a
        ld      de, 0
        call    rd_mm_blkaddr
        jr      c, ri2m_probefail       ; cannot happen
        call    mm_probe
        jr      c, ri2m_probefail
        ld      a, 1
        ld      (rd_back), a            ; live backing = MM
        pop     hl                      ; requested size
        ld      (rd_blocks), hl
        jr      ri2_query
ri2m_probefail:
        ; the new chain is unusable: free it, then roll back
        ; to the old size (below).
        call    rd_mm_freechain         ; clears rd_mmstart
        ; fall through to the rollback
ri2m_rollback:
        ; re-allocate the old size (guaranteed, see above).
        ; The configuration is restored; the old contents
        ; are lost. When the old backing was EMM there is
        ; nothing to re-allocate: the EMM configuration was
        ; never touched (rd_blocks still holds the old size),
        ; so only the carry matters. When the RAMDISK was
        ; unconfigured (old size 0) there is likewise
        ; nothing to restore.
        ld      a, (rd_back)
        or      a
        jr      z, ri2m_rb_fail         ; old backing was EMM
        ld      hl, (rd_buf)
        ld      a, h
        or      l
        jr      z, ri2m_rb_fail         ; unconfigured
        call    rd_mm_alloc
        jr      c, ri2m_rb_fail         ; cannot happen
        ld      (rd_mmstart), a
        ld      hl, (rd_buf)
        ld      (rd_blocks), hl
ri2m_rb_fail:
        pop     hl                      ; discard requested size
        jp      ri2_fail                ; (jp: this block grew
                                        ; past jr range)
; ---------------------------------------------------------------
; ri2_gram: RINIT on the GRAM composite (roadmap 194).
; hl = requested blocks (clamped to 256). The caller must
; already hold the plane through GRAMSV with owner token
; 'R' (the I G setup does acquire + init + GWDRV probe
; and sets rd_gbank); without that ownership this is a
; defined failure and the live configuration is untouched.
; Entering the composite uninitialises the main-memory
; pool (directory magic cleared: segment B is the pool
; area, so
; MDIR/MSTORE/MFREE fail and MINIT stays refused while
; rd_back = 2) and drops any MM chain head. Leaving to
; the MM backing directly therefore fails in rd_mm_alloc
; (pool uninitialised) with the composite intact; the
; route back is I <blocks> (EMM, releases the plane),
; then I M (the pool auto-grows on demand since the
; TMSH TOS specification; I M itself needs a live pool,
; so store an image first with N S if none exists).
; ---------------------------------------------------------------
ri2_gram:
        ld      a, (0e6f0h)             ; GRAMST owner
        cp      'R'
        jp      nz, ri2_fail            ; not acquired via 193
        ld      de, RDMAX + 1
        call    ri_clamp                ; clamp to RDMAX
ri2g_req:
        ld      (rd_blocks), hl
        xor     a
        ld      (MEMDIR), a             ; pool uninitialised
        ld      (MEMDIR + 6), a
        ld      (MEMDIR + 7), a
        ld      (rd_mmstart), a         ; no MM chain
        ld      a, 2
        ld      (rd_back), a            ; live backing = GRAM
        jp      ri2_query
        ENDIF

; fd_xfer: transfer the sector named by (fd_rec) to/from
; (fd_buf) using command (fd_cmd), switching the FDC
; media selection on failure (roadmap 179, see the header
; comment). carry set on error. destroys af, bc, de, hl.
; (fd_rec)/(fd_buf)/(fd_cmd) are inputs only, so a retry
; re-runs the identical transfer.
fd_xfer:
        call    fd_xfer1
        ret     nc              ; current selection works
        call    fd_toggle       ; try the other medium
        call    fd_xfer1
        ret     nc              ; switched: keep selection
        call    fd_toggle       ; restore (and resync)
        jr      fd_xfer1        ; final attempt, carry out

; fd_toggle: flip (fd_media) and apply it to the FDC by
; reading 0ffeh (2HD) or 0fffh (2D). destroys af, bc.
fd_toggle:
        ld      a, (fd_media)
        xor     001h
        ld      (fd_media), a
        ld      bc, 00ffeh      ; 2HD select
        or      a
        jr      nz, fdt_go
        inc     c               ; 00fffh: 2D select
fdt_go:
        in      a, (c)
        ret

; fd_xfer1: one transfer attempt with the FDC media
; selection as it stands. carry set on error.
; destroys af, bc, de, hl.
fd_xfer1:
        ; --- split the record: ((track*2 + side) << 4) | sec0 ---
        ld      hl, (fd_rec)
        ld      a, l
        and     00fh
        inc     a
        ld      (fd_sec), a             ; sector (1-origin)
        ld      hl, (fd_rec)
        srl     h
        rr      l
        srl     h
        rr      l
        srl     h
        rr      l
        srl     h
        rr      l                       ; hl = record >> 4
        ld      a, l
        and     001h
        ld      (fd_side), a            ; side = bit 0
        srl     l
        ld      a, l
        ld      (fd_trk), a             ; track = record >> 5
        ; --- select drive 0 + side, motor on ---
        ld      a, (fd_side)
        add     a, a
        add     a, a
        add     a, a
        add     a, a                    ; side << 4
        or      080h                    ; motor on
        ld      bc, FDNO
        out     (c), a
        ; --- seek ---
        ld      bc, FDDR
        ld      a, (fd_trk)
        out     (c), a                  ; data register = track
        ld      bc, FDCR
        ld      a, 01eh                 ; seek command
        out     (c), a
        call    fd_wait
        jr      c, fd_fail
        in      a, (c)                  ; bc = FDCR (fd_wait keeps it)
        and     098h                    ; NOTREADY / SEEKERR / CRCERR
        jr      nz, fd_fail
        ; --- sector register, then the transfer command ---
        ld      bc, FDSR
        ld      a, (fd_sec)
        out     (c), a
        call    fd_wait
        jr      c, fd_fail
        ld      hl, (fd_buf)
        xor     a
        ld      (fd_bcnt), a            ; bytes moved (wraps at 256)
        ld      bc, FDCR
        ld      a, (fd_cmd)
        out     (c), a
fdx_byte:
        ld      de, 0                   ; DRQ wait timeout
fdx_poll:
        dec     de
        ld      a, d
        or      e
        jr      z, fd_fail
        in      a, (c)                  ; status (bc = FDCR)
        rrca
        jr      nc, fd_fail             ; BUSY gone mid-sector
        rrca
        jr      nc, fdx_poll            ; DRQ not set yet
        ld      c, 0fbh                 ; data register (bc = 0ffbh)
        ld      a, (fd_cmd)
        cp      0a0h
        jr      z, fdx_wr
        in      a, (c)                  ; read: DR -> (hl)
        ld      (hl), a
        inc     hl
        jr      fdx_next
fdx_wr:
        ld      a, (hl)                 ; write: (hl) -> DR
        inc     hl
        out     (c), a
fdx_next:
        ld      c, 0f8h                 ; command/status register
        ld      a, (fd_bcnt)
        inc     a
        ld      (fd_bcnt), a
        jr      nz, fdx_byte            ; 256 bytes -> wraps to 0
        ; --- final status: mask the error bits ---
        in      a, (c)
        ld      e, a
        ld      a, (fd_cmd)
        cp      0a0h
        ld      a, 09ch                 ; read: NRDY/LOST/CRC/RNF
        jr      nz, fdx_m2
        ld      a, 0fch                 ; write: + WRITEP/WFAULT
fdx_m2:
        and     e
        jr      nz, fd_fail
        xor     a                       ; motor off, carry = 0
        ld      bc, FDNO
        out     (c), a
        ret
fd_fail:
        xor     a                       ; motor off
        ld      bc, FDNO
        out     (c), a
        scf
        ret

; fd_wait: wait until (status & 081h) == 0 (bounded).
; bc = FDCR on exit. carry set on timeout.
fd_wait:
        ld      bc, FDCR
        ld      de, 0
fdw_lp:
        dec     de
        ld      a, d
        or      e
        jr      z, fdw_to
        in      a, (c)
        and     081h
        jr      nz, fdw_lp
        or      a
        ret
fdw_to:
        scf
        ret

