; fs2utl.inc - FS1 ver.1 utility-overlay entries
; (ENUM / RENAME / REBUILD, FSMOD entries 13-15,
; services 28-30, RST 08H 5Ch-5Eh).  Included only by
; fs2utl.z80 after fs2_core.inc (FS2_UTL defined):
; these are consumer-facing operations that do not fit
; the hot FS2MOD body, so they ride the utility overlay
; with the formatter (spec 3.7.2/3.7.3).  The veneer
; stashes/restores the main module around every utility
; dispatch, exactly as for FORMAT.
;
; ENUM (13): PB drive/dir (0 = root), PB_PTR = buffer,
; PB_SIZE low = buffer capacity in entries, PB_START
; low = first index.  Copies 32-byte raw entries
; ("." / ".." and free slots excluded) into the buffer.
; Out: PB_SIZE = entries returned, PB_START = next
; index (0FFFFh at the end), PB_FLAG bit0 = more
; remain, PB_MTIME = free blocks (LE32, from the TOSG
; chain).  Stateless: the caller pages by index.
; RENAME (14): PB name/dir = old, PB_PTR = new name
; (16 bytes), PB_DIR2 = new parent (0 = root).  The
; new name must be absent; directories rename only
; within their parent (no move, so no cycle check is
; needed).  mtime/attr/load/size are preserved.
; REBUILD (15): PB drive, PB_PTR = 1024-byte work
; buffer (bitmap + extent list).  Recomputes the TOSG
; free index from the directory tree (the derived-data
; repair, spec 3.7.2) and rewrites the chain, reusing
; its blocks and folding surplus blocks back into the
; free space.  Everything is validated before the
; first write; a corrupt tree fails with no writes.

; ---------------------------------------------------------------
; ENUM
; ---------------------------------------------------------------
fs2_enum:
        call    v_open
        ret     c
        call    get_dir
        ret     c
        ld      (w_head), hl
        ld      hl, (FS2PB + PB_START)
        ld      (u_skip), hl
        ld      hl, (FS2PB + PB_SIZE)
        ld      (u_cap), hl
        ld      hl, (FS2PB + PB_PTR)
        ld      (u_buf), hl
        ld      hl, 0
        ld      (u_idx), hl
        ld      (u_out), hl
        call    walk_head
ue_blk:
        call    rd_scan
        jp      c, ue_bad
ue_ent:
        ld      a, (hl)
        or      a
        jp      z, ue_nx                ; free slot
        cp      '.'
        jp      nz, ue_elig
        inc     hl
        ld      a, (hl)
        dec     hl
        cp      ' '
        jp      z, ue_nx                ; "."
        cp      '.'
        jp      nz, ue_elig
        inc     hl
        inc     hl
        ld      a, (hl)
        dec     hl
        dec     hl
        cp      ' '
        jp      z, ue_nx                ; ".." exactly
ue_elig:
        ; eligible entry: index it
        ld      de, (u_skip)
        ld      a, d
        or      e
        jp      z, ue_take
        dec     de
        ld      (u_skip), de
        jp      ue_nx                   ; skipped: not
                                        ; counted in u_idx
ue_take:
        ld      de, (u_out)
        ld      a, (u_cap)
        cp      e
        jp      nz, ue_copy
        ld      a, (u_cap + 1)
        cp      d
        jp      z, ue_count             ; buffer full:
                                        ; count only, so
                                        ; "more" is exact
ue_copy:
        push    hl
        push    bc
        ld      de, (u_buf)
        call    ldir32
        ld      (u_buf), de
        pop     bc
        pop     hl
        ld      de, (u_out)
        inc     de
        ld      (u_out), de
ue_count:
        ld      de, (u_idx)
        inc     de
        ld      (u_idx), de
ue_nx:
        ld      de, 32
        add     hl, de
        djnz    ue_ent
        call    dir_chain_next
        jp      nc, ue_blk
        or      a
        jp      nz, ue_bad
        ; done: fill outputs, then sum free blocks
        ld      hl, (u_out)
        ld      (FS2PB + PB_SIZE), hl
        ld      hl, 0
        ld      (FS2PB + PB_SIZE + 2), hl
        ld      (FS2PB + PB_START + 2), hl
        xor     a
        ld      (FS2PB + PB_FLAG), a
        ; next index = start + returned, unless the
        ; walk ended within the buffer
        ld      hl, (u_out)
        ld      de, (u_cap)
        or      a
        sbc     hl, de
        jp      nc, ue_more_chk
        ; returned < capacity: end reached
        ld      hl, 0ffffh
        ld      (FS2PB + PB_START), hl
        jp      ue_free
ue_more_chk:
        ; buffer filled: more remain iff eligible
        ; entries beyond the returned ones were counted
        ld      hl, (u_idx)
        ld      de, (u_out)
        or      a
        sbc     hl, de
        jp      z, ue_end_exact
        ld      a, 1
        ld      (FS2PB + PB_FLAG), a
        ld      hl, (FS2PB + PB_START)
        ld      de, (u_out)
        add     hl, de
        ld      (FS2PB + PB_START), hl
        jp      ue_free
ue_end_exact:
        ld      hl, 0ffffh
        ld      (FS2PB + PB_START), hl
ue_free:
        call    u_free_sum              ; hl = free blocks
        ret     c
        ld      (FS2PB + PB_MTIME), hl
        ld      hl, 0
        ld      (FS2PB + PB_MTIME + 2), hl
        or      a
        ret
ue_bad:
        ld      a, 1
        scf
        ret

; u_free_sum: hl = total free blocks in the TOSG chain.
u_free_sum:
        ld      hl, 0
        ld      (u_free), hl
        call    idx_first
        ret     c
ufs_blk:
        ld      a, (IDXBUF + 4)
        or      a
        jr      z, ufs_next
        ld      b, a
        xor     a
ufs_lp:
        push    bc
        push    af
        call    ext_ptr                 ; hl = extent
        ld      de, 4
        add     hl, de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)                 ; de = length low
        ld      hl, (u_free)
        add     hl, de
        ld      (u_free), hl
        pop     af
        inc     a
        pop     bc
        djnz    ufs_lp
ufs_next:
        call    idx_next
        jr      nc, ufs_blk
        ld      hl, (u_free)
        or      a
        ret

; ---------------------------------------------------------------
; RENAME
; ---------------------------------------------------------------
fs2_rename:
        ld      a, 1
        call    svc_open_dir            ; old name/dir
        ret     c
        call    find_in_dir
        ret     c
        ; save the entry and its location
        ld      hl, entcopy
        ld      de, u_ren_ent
        call    ldir32
        ld      hl, (e_blk)
        ld      (u_ren_blk), hl
        ld      a, (e_slot)
        ld      (u_ren_slot), a
        ld      hl, (FS2PB + PB_DIR)
        ld      (u_ren_olddir), hl
        ; new name -> PB_NAME, normalise + reserved check
        ld      hl, (FS2PB + PB_PTR)
        ld      de, FS2PB + PB_NAME
        call    ldir16
        call    norm_name
        ret     c
        call    name_reserved
        ret     c
        ; new parent head
        ld      hl, FS2PB + PB_DIR2
        ld      de, FS2PB + PB_DIR
        call    ldir4
        call    get_dir
        ret     c
        ld      (w_head), hl
        ; directory move across parents is refused
        ld      a, (u_ren_ent + 16)
        and     ATTR_DIR
        jr      z, urn_absent
        ld      hl, (FS2PB + PB_DIR)
        ld      de, (u_ren_olddir)
        or      a
        sbc     hl, de
        jp      nz, urn_bad
urn_absent:
        call    find_in_dir
        jr      nc, urn_present
        or      a
        ret     nz                      ; corrupt
        jr      urn_parent              ; absent: proceed
urn_present:
        ; case-only rename: the folded match is the
        ; entry itself (same slot) -> allow
        ld      hl, (e_blk)
        ld      de, (u_ren_blk)
        or      a
        sbc     hl, de
        jp      nz, urn_bad
        ld      a, (e_slot)
        ld      hl, u_ren_slot
        cp      (hl)
        jp      nz, urn_bad
urn_parent:
        ; same parent: rewrite in place; across parents
        ; (files only): write into a free slot of the new
        ; parent first, then clear the old slot
        ld      hl, (FS2PB + PB_DIR)
        ld      de, (u_ren_olddir)
        or      a
        sbc     hl, de
        jr      z, urn_inplace
        call    u_free_slot             ; (w_head) = new parent
        ret     c
        ld      hl, (e_blk)
        ld      (u_ren_nblk), hl
        ld      a, (e_slot)
        ld      (u_ren_nslot), a
        call    urn_entcopy
        ld      hl, (u_ren_nblk)
        ld      (e_blk), hl
        ld      a, (u_ren_nslot)
        ld      (e_slot), a
        xor     a
        call    write_entry
        ret     c
        ld      hl, (u_ren_blk)
        ld      (e_blk), hl
        ld      a, (u_ren_slot)
        ld      (e_slot), a
        ld      a, 1                     ; clear old slot
        jp      write_entry
urn_inplace:
        call    urn_entcopy
        ld      hl, (u_ren_blk)
        ld      (e_blk), hl
        ld      a, (u_ren_slot)
        ld      (e_slot), a
        xor     a
        jp      write_entry
urn_entcopy:
        ld      hl, u_ren_ent
        ld      de, entcopy
        call    ldir32
        ld      hl, FS2PB + PB_NAME
        ld      de, entcopy
        jp      ldir16
urn_bad:
        scf
        ret

; u_free_slot: (w_head) -> (e_blk)/(e_slot) of a free
; slot in the existing chain.  The utility overlay has
; no allocator, so a full parent chain is a defined
; failure here (the main module's free_slot extends).
u_free_slot:
        call    walk_head
ufs2_blk:
        call    rd_scan
        ret     c
ufs2_lp:
        ld      a, (hl)
        or      a
        jr      z, ufs2_found
        ld      de, 32
        add     hl, de
        inc     c
        djnz    ufs2_lp
        call    dir_chain_next
        jr      nc, ufs2_blk
        scf
        ret
ufs2_found:
        ld      a, c
        ld      (e_slot), a
        ld      hl, (w_blk)
        ld      (e_blk), hl
        or      a
        ret

; ---------------------------------------------------------------
; REBUILD
; ---------------------------------------------------------------
fs2_rebuild:
        call    v_open
        ret     c
        ld      hl, (FS2PB + PB_PTR)
        ld      (u_buf), hl             ; bitmap base
        ; zero the bitmap (320 bytes) and extent area
        ld      b, 0
        call    zero_hl_b
        ld      hl, (u_buf)
        ld      de, 256
        add     hl, de
        ld      b, 64
        call    zero_hl_b
        ; collect the current TOSG chain blocks and mark
        ; all but the first occupied
        xor     a
        ld      (u_chain_n), a
        call    idx_first
        ret     c
urb_chain:
        ld      a, (u_chain_n)
        cp      16
        jp      nc, urb_bad             ; chain too long
        add     a, a
        ld      e, a
        ld      d, 0
        ld      hl, u_chain
        add     hl, de
        ld      de, (w_blk)
        ld      (hl), e
        inc     hl
        ld      (hl), d
        ld      a, (u_chain_n)
        inc     a
        ld      (u_chain_n), a
        call    idx_next
        jp      nc, urb_chain
        ; mark chain blocks beyond the first
        ld      a, (u_chain_n)
        dec     a
        jp      z, urb_walk
        ld      b, a
        ld      hl, u_chain + 2
urb_mark_chain:
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        inc     hl
        push    hl
        push    bc
        ex      de, hl
        call    u_mark_one
        pop     bc
        pop     hl
        djnz    urb_mark_chain
urb_walk:
        ; walk every directory, marking dir chain blocks
        ; and file extents; validate ranges first-hand
        xor     a
        ld      (t_viscnt), a
        ld      (t_stkcnt), a
        ld      hl, (v_root)
        ld      a, 0
        call    scan_push
        ret     c
urb_lp:
        ld      a, (t_stkcnt)
        or      a
        jp      z, urb_gen
        dec     a
        ld      (t_stkcnt), a
        call    stk_ptr
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        inc     hl
        ld      a, (hl)
        ld      (t_depth), a
        ex      de, hl
        ld      (w_head), hl
        ; visited check (cycle = corrupt, no writes yet)
        ld      a, (t_viscnt)
        or      a
        jp      z, urb_new
        ld      b, a
        ld      ix, FSMSCR
urb_vis:
        ld      e, (ix + 0)
        ld      d, (ix + 1)
        ld      hl, (w_head)
        or      a
        sbc     hl, de
        jp      z, urb_bad
        inc     ix
        inc     ix
        djnz    urb_vis
urb_new:
        ld      a, (t_viscnt)
        cp      32
        jp      nc, urb_bad
        add     a, a
        ld      e, a
        ld      d, 0
        ld      hl, FSMSCR
        add     hl, de
        ld      de, (w_head)
        ld      (hl), e
        inc     hl
        ld      (hl), d
        ld      a, (t_viscnt)
        inc     a
        ld      (t_viscnt), a
        call    walk_head
urb_blk:
        ld      hl, (w_blk)
        call    u_mark_one              ; dir chain block
        call    rd_tdir
        jp      c, urb_bad
        call    ent_scan
urb_ent:
        ld      a, (hl)
        or      a
        jp      z, urb_nx
        push    hl
        pop     ix
        ld      a, (ix + 16)
        and     ATTR_DIR
        jp      nz, urb_dir
        ; file extent: start/size -> mark range
        ld      e, (ix + 20)
        ld      d, (ix + 21)
        ld      a, (ix + 22)
        or      (ix + 23)
        jp      nz, urb_bad_pop
        ld      a, d
        or      e
        jp      z, urb_nx               ; empty file
        ld      (t_start), de
        ; sectors = ceil(size/256); size high bytes
        ld      a, (ix + 27)
        or      a
        jp      nz, urb_bad_pop         ; >= 16 MB
        ld      e, (ix + 25)
        ld      d, (ix + 26)
        ld      a, (ix + 24)
        or      a
        jp      z, urb_sec
        inc     de
urb_sec:
        ld      (t_len), de
        ; range check [dstart, cap)
        ld      hl, (t_start)
        ld      de, (v_dstart)
        or      a
        sbc     hl, de
        jp      c, urb_bad_pop
        ld      hl, (t_start)
        ld      de, (t_len)
        add     hl, de
        jp      c, urb_bad_pop
        call    cmp_cap
        jp      c, urb_mark_range
        jp      nz, urb_bad_pop
urb_mark_range:
        push    bc
        push    ix                      ; entry pointer
        ld      hl, (t_start)
        ld      bc, (t_len)
urb_mr_lp:
        ld      a, b
        or      c
        jp      z, urb_mr_done
        push    hl
        push    bc
        call    u_mark_one
        pop     bc
        pop     hl
        inc     hl
        dec     bc
        jp      urb_mr_lp
urb_mr_done:
        pop     hl                      ; entry pointer
        pop     bc
        jp      urb_nx
urb_dir:
        ld      a, (ix + 0)
        cp      '.'
        jp      nz, urb_pushdir
        ld      a, (ix + 1)
        cp      ' '
        jp      z, urb_nx
        cp      '.'
        jp      z, urb_nx
urb_pushdir:
        ld      a, (t_depth)
        inc     a
        cp      9
        jp      nc, urb_bad_pop
        push    hl
        push    bc
        ld      e, (ix + 20)
        ld      d, (ix + 21)
        ex      de, hl
        call    scan_push
        pop     bc
        pop     hl
        jp      c, urb_bad_pop
urb_nx:
        ld      de, 32
        add     hl, de
        dec     b
        jp      nz, urb_ent
        call    dir_chain_next
        jp      nc, urb_blk
        or      a
        jp      z, urb_lp
        jp      urb_bad
urb_bad_pop:
        ; (hl/bc not pushed at this point in the entry
        ; loop; fall through to the failure exit)
urb_bad:
        ld      a, 1
        scf
        ret
urb_gen:
        ; generate free extents; adjust the chain length
        ; (fold surplus / take extra blocks) and repeat
        ; until the chain exactly holds the extents
        ld      a, 4
        ld      (u_tries), a
urb_gen_lp:
        call    u_gen_extents           ; (u_ext_n)
        ; needed chain blocks = ceil(ext_n / 29), >= 1
        ld      a, (u_ext_n)
        ld      b, 0
urb_need:
        inc     b
        sub     29
        jp      nc, urb_need
        ld      a, b                    ; needed
        ld      hl, u_chain_n
        cp      (hl)
        jp      z, urb_write
        jp      c, urb_surplus
        ; need more chain blocks: take from free space
        sub     (hl)
        ld      b, a                    ; blocks to take
urb_take:
        call    u_take_free             ; hl = block
        jp      c, urb_bad              ; no free block
        push    bc
        push    hl
        call    u_mark_one
        pop     hl
        ld      a, (u_chain_n)
        cp      16
        jp      nc, urb_bad
        add     a, a
        ld      e, a
        ld      d, 0
        push    hl
        ld      hl, u_chain
        add     hl, de
        pop     de
        ld      (hl), e
        inc     hl
        ld      (hl), d
        ld      a, (u_chain_n)
        inc     a
        ld      (u_chain_n), a
        pop     bc
        djnz    urb_take
        jp      urb_retry
urb_surplus:
        ; unmark surplus chain blocks (tail) so they
        ; fold back into the free extents
        ld      a, (u_chain_n)
        sub     b                       ; surplus count
        ld      c, a
urb_unmark:
        ld      a, (u_chain_n)
        dec     a
        ld      (u_chain_n), a
        add     a, a
        ld      e, a
        ld      d, 0
        ld      hl, u_chain
        add     hl, de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ex      de, hl
        push    bc
        call    u_unmark_one
        pop     bc
        dec     c
        jp      nz, urb_unmark
urb_retry:
        ld      a, (u_tries)
        dec     a
        ld      (u_tries), a
        jp      nz, urb_gen_lp
        jp      urb_bad
urb_write:
        ; write the chain: block i holds extents
        ; [i*29, min((i+1)*29, ext_n))
        xor     a
        ld      (u_ci), a               ; chain index
        ld      (u_ei), a               ; extent index
urb_w_blk:
        ld      hl, IDXBUF
        ld      de, mg_tosg
        call    zero_stamp
        ; count for this block
        ld      a, (u_ext_n)
        ld      hl, u_ei
        sub     (hl)
        cp      29
        jp      c, urb_w_cnt
        ld      a, 29
urb_w_cnt:
        ld      (IDXBUF + 4), a
        ld      b, a
        or      a
        jp      z, urb_w_next
        xor     a
urb_w_ext:
        push    bc
        push    af
        call    ext_ptr                 ; hl = dest slot
        ex      de, hl
        ld      a, (u_ei)
        add     a, a
        add     a, a                    ; extent * 4
        ld      l, a
        ld      h, 0
        push    de
        ld      de, (u_buf)
        ld      bc, 320
        add     hl, bc
        add     hl, de                  ; hl = extent pair
        pop     de
        ld      bc, 4
        ldi                             ; start low
        ldi
        inc     de                      ; skip start high
        inc     de
        ldi                             ; length low (at +4)
        ldi
        ; high halves already zero in IDXBUF
        ld      a, (u_ei)
        inc     a
        ld      (u_ei), a
        pop     af
        inc     a
        pop     bc
        djnz    urb_w_ext
urb_w_next:
        ; next pointer
        ld      a, (u_ci)
        inc     a
        ld      hl, u_chain_n
        cp      (hl)
        jp      nc, urb_w_save
        add     a, a
        ld      e, a
        ld      d, 0
        ld      hl, u_chain
        add     hl, de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      (IDXBUF + 8), de
urb_w_save:
        ld      a, (u_ci)
        add     a, a
        ld      e, a
        ld      d, 0
        ld      hl, u_chain
        add     hl, de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ex      de, hl
        ld      (w_blk), hl
        call    save_idx
        ret     c
        ld      a, (u_ci)
        inc     a
        ld      (u_ci), a
        ld      hl, u_chain_n
        cp      (hl)
        jp      c, urb_w_blk
        ; report free blocks like ENUM
        call    u_free_sum
        ret     c
        ld      (FS2PB + PB_MTIME), hl
        ld      hl, 0
        ld      (FS2PB + PB_MTIME + 2), hl
        or      a
        ret

; u_gen_extents: scan the bitmap over [dstart, cap)
; and write (start,len) low pairs at buffer+320.
; (u_ext_n) = count (capped: > 120 is corruption).
u_gen_extents:
        xor     a
        ld      (u_ext_n), a
        ld      hl, (v_dstart)
        ld      (u_scan), hl
        ld      hl, 0
        ld      (u_run), hl             ; run start, 0=none
uge_lp:
        ld      hl, (u_scan)
        call    cmp_cap
        jr      nc, uge_end
        ld      hl, (u_scan)
        call    u_test_one              ; carry = occupied
        jr      c, uge_occ
        ld      hl, (u_run)
        ld      a, h
        or      l
        jr      nz, uge_next
        ld      hl, (u_scan)
        ld      (u_run), hl
        jr      uge_next
uge_occ:
        call    uge_flush
uge_next:
        ld      hl, (u_scan)
        inc     hl
        ld      (u_scan), hl
        jr      uge_lp
uge_end:
        call    uge_flush
        ret
uge_flush:
        ld      hl, (u_run)
        ld      a, h
        or      l
        ret     z
        ld      a, (u_ext_n)
        cp      120
        jr      nc, uge_full
        add     a, a
        add     a, a
        ld      e, a
        ld      d, 0
        ld      hl, (u_buf)
        ld      bc, 320
        add     hl, bc
        add     hl, de                  ; hl = pair slot
        ld      de, (u_run)
        ld      (hl), e
        inc     hl
        ld      (hl), d
        inc     hl
        ld      de, (u_scan)
        ld      bc, (u_run)
        ex      de, hl
        or      a
        sbc     hl, bc                  ; hl = length
        ex      de, hl
        ld      (hl), e
        inc     hl
        ld      (hl), d
        ld      a, (u_ext_n)
        inc     a
        ld      (u_ext_n), a
        ld      hl, 0
        ld      (u_run), hl
        ret
uge_full:
        ; too many extents for the work buffer: mark
        ; the count saturated; the caller fails when
        ; the chain cannot hold it either way
        ld      a, 121
        ld      (u_ext_n), a
        ld      hl, 0
        ld      (u_run), hl
        ret

; u_take_free: hl = a free block (the last block of
; the last generated extent).  Carry = none.
u_take_free:
        ld      a, (u_ext_n)
        or      a
        jr      z, utf_bad
        dec     a
        add     a, a
        add     a, a
        ld      e, a
        ld      d, 0
        ld      hl, (u_buf)
        ld      bc, 320
        add     hl, bc
        add     hl, de                  ; last pair
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        inc     hl
        ld      c, (hl)
        inc     hl
        ld      b, (hl)                 ; bc = length
        ex      de, hl                  ; hl = start
        add     hl, bc
        dec     hl                      ; last free block
        or      a
        ret
utf_bad:
        scf
        ret

; Bitmap helpers: block hl, bitmap at (u_buf), bit =
; block & 7 of byte block >> 3.  u_mark_one /
; u_unmark_one preserve hl; u_test_one carry = set.
u_bit_ptr:
        push    hl
        ld      a, l
        and     7
        ld      (u_bit), a
        srl     h
        rr      l
        srl     h
        rr      l
        srl     h
        rr      l                       ; hl = block >> 3
        ld      de, (u_buf)
        add     hl, de
        pop     de
        ret                             ; hl = byte, de = blk
u_bit_mask:
        ld      a, (u_bit)
        ld      b, a
        ld      a, 1
        inc     b
ubm_lp:
        dec     b
        ret     z
        add     a, a
        jr      ubm_lp
u_mark_one:
        push    hl
        call    u_bit_ptr
        push    hl
        call    u_bit_mask
        pop     hl
        or      (hl)
        ld      (hl), a
        pop     hl
        ret
u_unmark_one:
        push    hl
        call    u_bit_ptr
        push    hl
        call    u_bit_mask
        cpl
        pop     hl
        and     (hl)
        ld      (hl), a
        pop     hl
        ret
u_test_one:
        call    u_bit_ptr
        push    hl
        call    u_bit_mask
        pop     hl
        and     (hl)
        jr      z, uto_clear
        scf
        ret
uto_clear:
        or      a
        ret

; Utility cells (image-resident; the overlay has room).
u_skip:         dw      0
u_cap:          dw      0
u_buf:          dw      0
u_idx:          dw      0
u_out:          dw      0
u_free:         dw      0
u_ren_blk:      dw      0
u_ren_olddir:   dw      0
u_ren_slot:     db      0
u_ren_nblk:     dw      0
u_ren_nslot:    db      0
u_ren_ent:      ds      32
u_chain:        ds      32
u_chain_n:      db      0
u_ext_n:        db      0
u_tries:        db      0
u_ci:           db      0
u_ei:           db      0
u_bit:          db      0
u_scan:         dw      0
u_run:          dw      0
