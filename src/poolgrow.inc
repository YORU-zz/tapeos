; poolgrow.inc - main-memory pool auto-grow / compact /
; MM0: seat mirror (TMSH TOS specification, 2026-12-21).
; Shared by the TMSH front (cmd_mem.inc), RESCTL and the
; EPOOL name service (nmpool.inc ENSURE kind 0): the
; three demand paths that may grow the pool. X1 classic
; only. The includer provides MEMDIR / MEMFAT / C_MINIT.
;
; The pool starts at size 0 (no "TMEM" directory). A
; demand (pg_ensure, A = data blocks needed) formats it
; at exactly the needed total, or extends the total of
; a live pool, up to MEMMAXB = 64 blocks (directory +
; FAT + 62 data). The total's single source of truth is
; MEMDIR + 6 (the nucleus reads it there too; the old
; mm_blocks cell at 0E91Bh overlapped rd_base and is
; gone). Growing into space the MM0: ledger has given
; to a file is refused: the .SEAT9000 reservation entry
; mirrors the pool total, its bitmap bits are the claim,
; and a set bit in the growth range that is not already
; the seat's is a conflict. Shrinking (pg_shrink, after
; a free) compacts movable images to the low blocks,
; drops the total to the highest used block + 1 (0 when
; empty, directory magic cleared) and returns the tail
; blocks to MM0: by shrinking the seat entry and
; clearing its bits. Images whose recorded load address
; lies inside the pool (ENSURE resident areas, images
; stored from a pool address) are pinned in place:
; moving them would break the resident bodies that
; point into them, so the tail above a pinned area is
; not returned until it is freed.
;
; Guards on formatting a fresh pool (the old explicit
; N I made the destruction a user decision; auto-grow
; must not silently destroy a live occupant): refuse
; while the RAMDISK rides on the pool or the GRAM
; composite (rd_back / shadow back, as MINIT does),
; while a hook seat (KEYIN / CONOUT / GETLIN operand,
; POLLVEC, cursor hook) points into the pool, or while
; a known pool-seat resident header (pool header
; version 1 at 0901Dh, spec 2.13) is present.
; ---------------------------------------------------------------

; pg_tmem: zero flag iff the pool directory is live.
; Destroys AF/DE/HL.
pg_tmem:
        ld      hl, (MEMDIR)
        ld      de, 'T' + 'M' * 256
        or      a
        sbc     hl, de
        ret     nz
        ld      hl, (MEMDIR + 2)
        ld      de, 'E' + 'M' * 256
        or      a
        sbc     hl, de
        ret

; pg_total: A = pool total blocks (0 when not live).
pg_total:
        call    pg_tmem
        jr      nz, pg_t0
        ld      a, (MEMDIR + 6)
        ret
pg_t0:
        xor     a
        ret

; pg_fat: A = block -> HL = FAT value. Destroys DE.
pg_fat:
        add     a, a
        ld      l, a
        ld      h, MEMFAT / 256
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ex      de, hl
        ret

; pg_fatset: A = block, DE = value. Destroys HL.
pg_fatset:
        add     a, a
        ld      l, a
        ld      h, MEMFAT / 256
        ld      (hl), e
        inc     hl
        ld      (hl), d
        ret

; pg_free: A = free data blocks in the live pool.
; Destroys BC/DE/HL.
pg_free:
        ld      bc, 0                   ; c = count, b = block
        ld      b, 2
pgf_lp:
        ld      a, (MEMDIR + 6)
        cp      b
        jr      z, pgf_done
        jr      c, pgf_done
        ld      a, b
        push    bc
        call    pg_fat
        pop     bc
        ld      a, h
        or      l
        jr      nz, pgf_nx
        inc     c
pgf_nx:
        inc     b
        jr      pgf_lp
pgf_done:
        ld      a, c
        ret

; pg_ensure: A = data blocks the caller is about to
; allocate. Carry set = cannot grow (too big, guards,
; MM0: conflict); the pool is then unchanged except
; that a seat mirror may already cover the old total.
pg_ensure:
        cp      63
        jr      nc, pg_bad              ; need > 62 data
        or      a
        jr      z, pg_bad
        ld      (pg_need), a
        call    pg_tmem
        jr      nz, pg_fresh
        call    pg_free                 ; a = free
        ld      hl, pg_need
        cp      (hl)
        jr      nc, pg_mirror           ; enough: mirror only
        ; new total = total + (need - free)
        ld      b, a
        ld      a, (pg_need)
        sub     b
        ld      b, a
        ld      a, (MEMDIR + 6)
        add     a, b
        cp      65
        jr      nc, pg_bad              ; past MEMMAXB
        ld      (pg_new), a
        call    pg_seat                 ; claim (conflict?)
        ret     c
        ld      a, (pg_new)
        ld      (MEMDIR + 6), a
        xor     a
        ld      (MEMDIR + 7), a
        ret
pg_mirror:
        ld      a, (MEMDIR + 6)
        jp      pg_seat
pg_fresh:
        call    pg_guard
        ret     c
        ld      a, (pg_need)
        add     a, 2
        ld      (pg_new), a
        call    pg_seat                 ; claim before format
        ret     c
        ld      a, (pg_new)
        ld      l, a
        ld      h, 0
        call    C_MINIT                 ; format at exact total
        ret
pg_bad:
        scf
        ret

; pg_guard: carry set when formatting a fresh pool
; would destroy a live occupant (see header).
pg_guard:
        ld      a, (0e91dh)             ; rd_back
        or      a
        jr      nz, pg_bad
        ld      a, (0e4c5h)             ; rd_shadow back
        or      a
        jr      nz, pg_bad
        ld      a, (0901dh)             ; pool header version
        dec     a
        jr      nz, pg_hooks
        ; A known resident: refuse, except HISTMOD -
        ; the history module is an evictable pool-seat
        ; cache by design (front reloads it at the next
        ; prompt unless the pool occupies the seat, and
        ; the lines live in the EMM extent), so pool
        ; formatting is its normal eviction. Without
        ; this exception the size-0 pool could never
        ; grow on a disk that preloads .HISTMOD.
        ld      hl, 09018h              ; resident ID
        ld      de, pg_hist_id
        ld      b, 4
pg_hist_lp:
        ld      a, (de)
        cp      (hl)
        jr      nz, pg_bad
        inc     hl
        inc     de
        djnz    pg_hist_lp
pg_hooks:
        ld      hl, (0e404h)            ; KEYIN operand
        call    pg_inpool
        ret     c
        ld      hl, (0e407h)            ; CONOUT operand
        call    pg_inpool
        ret     c
        ld      hl, (0e410h)            ; GETLIN operand
        call    pg_inpool
        ret     c
        ld      hl, (0e353h)            ; POLLVEC
        call    pg_inpool
        ret     c
        ld      hl, 0371ch              ; cursor hook seat
        ld      a, (hl)
        cp      0c3h
        jr      z, pg_curhook
        ld      hl, 0332ch              ; relocated form
        ld      a, (hl)
        cp      0c3h
        jr      nz, pg_ok
pg_curhook:
        inc     hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ex      de, hl
        call    pg_inpool
        ret     c
pg_ok:
        or      a
        ret
pg_hist_id:
        db      "HIST"
; pg_inpool: HL = address; carry set iff in 09000h..0CFFFh.
pg_inpool:
        ld      a, h
        cp      090h
        jr      c, pg_ok
        cp      0d0h
        jr      nc, pg_ok
        scf
        ret

; ---------------------------------------------------------------
; MM0: seat mirror. pg_seat: A = new pool total (0..64).
; No MM0: meta = nothing to mirror, carry clear. With a
; meta, the .SEAT9000 entry is created / resized to the
; total and the bitmap bits [90h, 90h+total) are the
; claim; growth over a set bit outside the old claim is
; a conflict (carry set, ledger unchanged). Total 0
; deletes the entry and clears the old claim bits.
; Meta +5 bit3 (seat claimed) and +26 (seat blocks)
; follow the total.
; ---------------------------------------------------------------
pg_seat:
        ld      (pg_new), a
        call    pg_meta
        jr      nc, pg_seatgo
        or      a                       ; no meta: nothing to
        ret                             ; mirror, carry clear
pg_seatgo:
        call    pg_seatfind             ; hl = entry or carry
        jr      c, pg_seatnew
        ld      (pg_ent), hl
        ld      de, 13
        add     hl, de                  ; +13: size high =
        ld      a, (hl)                 ; old claim blocks
        ld      (pg_old), a
        ; conflict check on growth range
        ld      a, (pg_new)
        ld      hl, pg_old
        cp      (hl)
        jr      c, pg_seatset            ; shrink
        jr      z, pg_seatset           ; same
        ld      a, (pg_old)
        add     a, 090h
        ld      b, a                    ; first growth block
        ld      a, (pg_new)
        add     a, 090h
        ld      c, a                    ; end (exclusive)
        call    pg_bitsclear
        ret     c                       ; conflict
pg_seatset:
        ; clear old claim bits, set new claim bits
        ld      a, (pg_old)
        or      a
        jr      z, pg_seatbits
        ld      b, 090h
        add     a, b
        ld      c, a
        xor     a
        call    pg_bits                 ; a=0: clear [b,c)
pg_seatbits:
        ld      a, (pg_new)
        or      a
        jr      z, pg_seatdel
        ld      b, 090h
        add     a, b
        ld      c, a
        ld      a, 1
        call    pg_bits                 ; a=1: set [b,c)
        ld      hl, (pg_ent)
        ld      de, 12
        add     hl, de
        ld      (hl), 0                 ; size = total * 256
        inc     hl
        ld      a, (pg_new)
        ld      (hl), a
        jr      pg_seatflag
pg_seatdel:
        ld      hl, (pg_ent)
        ld      (hl), 0                 ; entry deleted
        jr      pg_seatflag
pg_seatnew:
        ld      a, (pg_new)
        or      a
        jr      z, pg_seatflag           ; nothing to claim
        ld      b, 090h
        add     a, b
        ld      c, a
        call    pg_bitsclear
        ret     c                       ; conflict
        ; find a free directory slot
        ld      hl, 01a60h
        ld      b, 20
pgsn_lp:
        ld      a, (hl)
        or      a
        jr      z, pgsn_have
        ld      de, 20
        add     hl, de
        djnz    pgsn_lp
        scf                             ; ledger full
        ret
pgsn_have:
        ld      (pg_ent), hl
        push    hl
        ld      d, h
        ld      e, l
        inc     de
        ld      bc, 19
        ld      (hl), 0
        ldir                            ; zero the entry
        pop     hl
        push    hl
        ex      de, hl
        ld      hl, pg_seatname
        ld      bc, 10
        ldir                            ; name; de = entry+10
        ex      de, hl
        ld      (hl), 090h               ; start block
        inc     hl
        ld      (hl), 0
        inc     hl
        ld      (hl), 0                 ; size low
        inc     hl
        ld      a, (pg_new)
        ld      (hl), a                 ; size high = blocks
        inc     hl
        ld      (hl), 1 + 16 + 32       ; pin+reservation+seat
        inc     hl
        ld      (hl), 5                 ; kind: reservation
        inc     hl                      ; refcount 0 (zeroed)
        inc     hl                      ; generation 0
        inc     hl
        ld      (hl), 0                 ; load = 09000h
        inc     hl
        ld      (hl), 090h
        pop     hl
        ld      a, (pg_new)
        ld      b, 090h
        add     a, b
        ld      c, a
        ld      a, 1
        call    pg_bits
pg_seatflag:
        ld      a, (pg_new)
        ld      (01a1ah), a             ; meta +26 seat blocks
        ld      a, (01a05h)             ; meta +5 flags
        and     0f7h
        ld      hl, pg_new
        ld      b, a
        ld      a, (hl)
        or      a
        ld      a, b
        jr      z, pg_sf_done
        or      8                       ; seat claimed
pg_sf_done:
        ld      (01a05h), a
        or      a
        ret
pg_seatname:
        db      ".SEAT9000 "

; pg_meta: carry set when no MM0: meta v3 is present.
pg_meta:
        ld      hl, 01a00h
        ld      de, pg_sig
        ld      b, 4
pgm_lp:
        ld      a, (de)
        cp      (hl)
        jr      nz, pgm_no
        inc     hl
        inc     de
        djnz    pgm_lp
        ld      a, (01a04h)
        cp      3
        jr      nz, pgm_no
        ld      a, (01a1bh)             ; block shift
        cp      8
        jr      nz, pgm_no
        or      a
        ret
pgm_no:
        scf
        ret
pg_sig:
        db      "DDMM"

; pg_seatfind: HL = .SEAT9000 entry, or carry set.
pg_seatfind:
        ld      hl, 01a60h
        ld      b, 20
pgsf_lp:
        ld      a, (hl)
        or      a
        jr      z, pgsf_nx
        push    hl
        push    bc
        ld      de, pg_seatname
        ld      b, 10
pgsf_cmp:
        ld      a, (de)
        cp      (hl)
        jr      nz, pgsf_dif
        inc     hl
        inc     de
        djnz    pgsf_cmp
        pop     bc
        pop     hl
        or      a
        ret
pgsf_dif:
        pop     bc
        pop     hl
pgsf_nx:
        ld      de, 20
        add     hl, de
        djnz    pgsf_lp
        scf
        ret

; pg_bitsclear: B..C-1 bitmap bits all clear? Carry set
; when any is set. Destroys AF/DE/HL.
pg_bitsclear:
        ld      a, b
        cp      c
        jr      nc, pg_ok2
        push    bc
        call    pg_bitptr               ; hl = byte, a = mask
        and     (hl)
        pop     bc
        jr      nz, pg_conflict
        inc     b
        jr      pg_bitsclear
pg_ok2:
        or      a
        ret
pg_conflict:
        scf
        ret

; pg_bits: A = 0 clear / 1 set bits B..C-1 in the MM0:
; bitmap (meta + 64). Destroys AF/DE/HL.
pg_bits:
        ld      (pg_bitval), a
pgb_lp:
        ld      a, b
        cp      c
        ret     nc
        push    bc
        ld      a, b
        call    pg_bitptr               ; hl = byte, a = mask
        ld      c, a
        ld      a, (pg_bitval)
        or      a
        jr      z, pgb_clr
        ld      a, (hl)
        or      c
        ld      (hl), a
        jr      pgb_nx
pgb_clr:
        ld      a, c
        cpl
        and     (hl)
        ld      (hl), a
pgb_nx:
        pop     bc
        inc     b
        jr      pgb_lp

; pg_bitptr: A = block -> HL = bitmap byte, A = mask.
pg_bitptr:
        ld      c, a
        srl     a
        srl     a
        srl     a
        ld      e, a
        ld      d, 0
        ld      hl, 01a40h
        add     hl, de
        ld      a, c
        and     7
        ld      b, a
        ld      a, 1
        jr      z, pg_bp_done
pg_bp_sh:
        add     a, a
        djnz    pg_bp_sh
pg_bp_done:
        ret

        IF      DEFINED PG_FULL
; ---------------------------------------------------------------
; pg_shrink: compact + shrink + return tail to MM0:.
; Called after a successful free. No-op when the pool
; is not live or the RAMDISK rides on it (its chain
; blocks must not move; the tail is returned at a later
; free once the backing is back on EMM).
; ---------------------------------------------------------------
pg_shrink:
        call    pg_tmem
        ret     nz
        ld      a, (0e91dh)             ; rd_back
        or      a
        ret     nz
        ld      a, (0e4c5h)             ; shadow back
        or      a
        ret     nz
pgc_loop:
        call    pg_lowfree              ; a = lowest free, c=none
        jr      c, pgc_shrink
        ld      (pg_dst), a
        call    pg_highmove             ; a = highest movable
                                        ; used block > dst,
                                        ; pg_ent = owner entry
        jr      c, pgc_shrink
        ld      (pg_src), a
        ; copy the block page src -> dst
        ld      h, a
        add     a, MEMBASE / 256
        ld      h, a
        ld      l, 0
        ld      a, (pg_dst)
        add     a, MEMBASE / 256
        ld      d, a
        ld      e, 0
        ld      bc, 256
        ldir
        ; FAT[dst] = FAT[src]; FAT[src] = 0
        ld      a, (pg_src)
        call    pg_fat
        ex      de, hl
        ld      a, (pg_dst)
        call    pg_fatset
        ld      de, 0
        ld      a, (pg_src)
        call    pg_fatset
        ; fix the predecessor link, or the entry start
        ld      b, 2
pgc_pred:
        ld      a, (MEMDIR + 6)
        cp      b
        jr      z, pgc_entry
        jr      c, pgc_entry
        ld      a, b
        push    bc
        call    pg_fat                  ; hl = FAT[b]
        pop     bc
        ld      a, h
        cp      080h
        jr      nz, pgc_pnx
        ld      a, (pg_src)
        cp      l
        jr      nz, pgc_pnx
        ld      a, (pg_dst)
        ld      e, a
        ld      d, 080h
        ld      a, b
        call    pg_fatset
        jr      pgc_loop
pgc_pnx:
        inc     b
        jr      pgc_pred
pgc_entry:
        ld      hl, (pg_ent)
        ld      de, 10
        add     hl, de
        ld      a, (pg_dst)
        ld      (hl), a                 ; start block
        inc     hl
        ld      (hl), 0
        jr      pgc_loop
pgc_shrink:
        ; highest used data block
        ld      a, (MEMDIR + 6)
        ld      b, a
pgc_hl:
        dec     b
        ld      a, b
        cp      2
        jr      c, pgc_empty             ; no data block used
        push    bc
        call    pg_fat
        pop     bc
        ld      a, h
        or      l
        jr      z, pgc_hl
        inc     b                       ; new total = high + 1
        ld      a, b
        ld      (MEMDIR + 6), a
        xor     a
        ld      (MEMDIR + 7), a
        ld      a, b
        jp      pg_seat                 ; return the tail
pgc_empty:
        xor     a
        ld      (MEMDIR), a             ; directory magic gone:
        ld      (MEMDIR + 6), a         ; pool back to size 0
        ld      (MEMDIR + 7), a
        jp      pg_seat                 ; a = 0: release all

; pg_lowfree: A = lowest free data block, carry = none.
pg_lowfree:
        ld      b, 2
pgl_lp:
        ld      a, (MEMDIR + 6)
        cp      b
        jr      z, pgl_none
        jr      c, pgl_none
        ld      a, b
        push    bc
        call    pg_fat
        pop     bc
        ld      a, h
        or      l
        jr      z, pgl_found
        inc     b
        jr      pgl_lp
pgl_found:
        ld      a, b
        or      a
        ret
pgl_none:
        scf
        ret

; pg_highmove: A = highest used block above (pg_dst)
; owned by a movable entry (load address outside the
; pool), (pg_ent) = that entry; carry = none.
pg_highmove:
        xor     a
        ld      (pg_best), a
        ld      hl, MEMDIR + 16
        ld      b, 8
pgh_ent:
        ld      a, (hl)
        or      a
        jr      z, pgh_enx
        push    hl
        push    bc
        ld      (pg_cur), hl
        ; movable? load address outside 09000h..0CFFFh
        ld      de, 15
        add     hl, de                  ; +15: load high
        ld      a, (hl)
        cp      090h
        jr      c, pgh_walk
        cp      0d0h
        jr      nc, pgh_walk
        jr      pgh_edone               ; pinned in place
pgh_walk:
        ld      hl, (pg_cur)
        ld      de, 10
        add     hl, de
        ld      a, (hl)                 ; start block
pgh_wlp:
        ld      (pg_blk), a
        ld      hl, pg_dst
        cp      (hl)
        jr      c, pgh_wnext            ; at/below dst: skip
        jr      z, pgh_wnext
        ld      hl, pg_best
        cp      (hl)
        jr      c, pgh_wnext
        jr      z, pgh_wnext
        ld      (pg_best), a
        ld      hl, (pg_cur)
        ld      (pg_ent), hl
pgh_wnext:
        ld      a, (pg_blk)
        call    pg_fat                  ; hl = FAT[block]
        ld      a, h
        cp      080h
        jr      nz, pgh_edone           ; end of chain
        ld      a, l
        jr      pgh_wlp
pgh_edone:
        pop     bc
        pop     hl
pgh_enx:
        ld      de, 16
        add     hl, de
        djnz    pgh_ent
        ld      a, (pg_best)
        or      a
        jr      z, pgl_none              ; carry set (shared)
        ret                             ; carry clear (or a)
        ENDIF

pg_need:        db      0
pg_new:         db      0
pg_old:         db      0
pg_bitval:      db      0
pg_ent:         dw      0
        IF      DEFINED PG_FULL
pg_dst:         db      0
pg_src:         db      0
pg_best:        db      0
pg_blk:         db      0
pg_cur:         dw      0
        ENDIF
