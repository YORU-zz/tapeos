; cmd_pin.inc - TMSH built-in PIN / UNPIN / M (dd-mmap,
; spec 3.7.8).  X1 classic only (EMMPOOL front). M is
; the TMSH TOS specification MM0: index delete.
; ---------------------------------------------------------------
;   PIN            list MM0: files with pin state
;   PIN [MM0:]NAME swap-prohibit an MM0: file and pack
;                  it to the high-zone top (long-life
;                  zone, downward packing)
;   UNPIN [MM0:]NAME release the swap prohibition;
;                  the file stays where it is (placement
;                  after release is the allocator's
;                  business: swap-out / compaction)
; The MM0: meta lives in RAM at 01A00h (blocks
; 0x1A-0x1B of the whole-memory ledger), so the
; built-in edits the ledger in place; no DDMAP load
; is needed.  Meta format v3: superblock 64B
; ("DDMM", version at +4), allocation bitmap at +64
; (LSB first, 256 blocks), directory at +96, twenty
; 20B entries (name 10, start +10, size +12, flags
; +14, kind +15, refcount +16).  Block = page
; number.  Reservation / SYS
; ledger entries refuse the toggle, as in DDMAP.
; Resident / zombie / ref-held entries pin in place.
; Setting form is silent on success (82 convention);
; state is shown by bare PIN.
; ---------------------------------------------------------------

; pin_dispatch: hl = line start.  Carry set = not a
; PIN/UNPIN word (hl preserved); carry clear = handled.
pin_dispatch:
        ld      (pin_line), hl
        ld      de, pin_w_pin
        call    pin_word
        jr      nc, pin_go1
        ld      hl, (pin_line)
        ld      de, pin_w_unpin
        call    pin_word
        jr      c, pin_not
        xor     a
        jr      pin_go
pin_go1:
        ld      a, 1
pin_go:
        ld      (pin_mode), a
        ; hl = args after the word (meta check
        ; clobbers hl, so preserve it)
        push    hl
        call    pin_meta_ok
        pop     hl
        jr      c, pin_nometa
        call    skip_sp
        ld      a, (hl)
        or      a
        jr      nz, pin_named
        ld      a, (pin_mode)
        or      a
        jr      z, pin_usage            ; UNPIN needs a name
        call    pin_list
        or      a
        ret
pin_named:
        ; optional MM0: prefix
        push    hl
        ld      de, pin_w_mm0
        call    pin_prefix
        jr      nc, pin_name
        pop     hl
        push    hl
pin_name:
        pop     de                      ; discard saved ptr
        call    parse_name              ; NAMEBUF, hl past it
        jr      c, pin_usage
        call    pin_find
        jr      c, pin_absent
        ; hl = entry; guard ledger entries
        ld      (pin_ent), hl
        ld      de, 14
        add     hl, de
        ld      a, (hl)
        and     2 + 16                  ; SYS / reservation
        jr      nz, pin_reserved
        ld      a, (pin_mode)
        or      a
        jr      z, pin_clear
        ld      a, (hl)
        or      1
        ld      (hl), a
        call    pin_pack
        or      a
        ret
pin_clear:
        ld      a, (hl)
        and     0feh
        ld      (hl), a
        or      a
        ret
pin_not:
        ld      hl, (pin_line)
        scf
        ret
pin_nometa:
        ld      hl, pin_msg_nometa
        call    C_PRTMSG
        or      a
        ret
pin_absent:
        ld      hl, pin_msg_absent
        call    C_PRTMSG
        or      a
        ret
pin_reserved:
        ld      hl, pin_msg_reserved
        call    C_PRTMSG
        or      a
        ret
pin_usage:
        ld      hl, msg_err
        call    C_PRTMSG
        or      a
        ret

; pin_word: hl = text, de = word (0-terminated).
; Carry clear + hl past word when the word matches
; case-insensitively and is followed by space / EOL.
pin_word:
        ld      a, (de)
        or      a
        jr      z, pin_w_end
        ld      a, (hl)
        call    upcase
        ld      c, a
        ld      a, (de)
        cp      c
        jr      nz, pin_w_no
        inc     hl
        inc     de
        jr      pin_word
pin_w_end:
        ld      a, (hl)
        or      a
        ret     z
        cp      ' '
        ret     z
pin_w_no:
        scf
        ret

; pin_prefix: like pin_word but the following char
; must be ':' (the MM0: prefix); hl past the colon.
pin_prefix:
        ld      a, (de)
        or      a
        jr      z, pin_p_end
        ld      a, (hl)
        call    upcase
        ld      c, a
        ld      a, (de)
        cp      c
        jr      nz, pin_w_no
        inc     hl
        inc     de
        jr      pin_prefix
pin_p_end:
        ld      a, (hl)
        cp      ':'
        jr      nz, pin_w_no
        inc     hl
        or      a
        ret

; pin_meta_ok: carry set when no MM0: meta v3 present.
pin_meta_ok:
        ld      hl, 01a00h
        ld      de, pin_sig
        ld      b, 4
pin_m_lp:
        ld      a, (de)
        cp      (hl)
        jr      nz, pin_m_no
        inc     hl
        inc     de
        djnz    pin_m_lp
        ld      a, (01a04h)             ; meta version
        cp      3
        jr      nz, pin_m_no
        ld      a, (01a1bh)             ; block shift (+27)
        cp      8                       ; 256B blocks only
        jr      nz, pin_m_no
pin_m_ok:
        or      a
        ret
pin_m_no:
        scf
        ret

; pin_find: NAMEBUF -> hl = entry, carry = absent.
; Zombie entries (flags bit3) are unlinked: skipped.
pin_find:
        ld      hl, 01a60h              ; directory (meta+96)
        ld      b, 20
pin_f_lp:
        ld      a, (hl)
        or      a
        jr      z, pin_f_next
        push    hl
        push    bc
        ld      de, 14
        add     hl, de
        ld      a, (hl)
        and     8
        jr      nz, pin_f_miss
        pop     bc
        pop     hl
        push    hl
        push    bc
        ld      de, NAMEBUF
        ld      b, 10
pin_f_cmp:
        ld      a, (de)
        cp      (hl)
        jr      nz, pin_f_miss
        inc     hl
        inc     de
        djnz    pin_f_cmp
        pop     bc
        pop     hl
        or      a
        ret
pin_f_miss:
        pop     bc
        pop     hl
pin_f_next:
        ld      de, 20
        add     hl, de
        djnz    pin_f_lp
        scf
        ret

; pin_list: bare PIN status display.  Reservation and
; zombie entries stay hidden (reservation display is
; opt-in, DDMAP dir -v).
pin_list:
        ld      hl, 01a60h
        ld      b, 20
pin_l_lp:
        ld      a, (hl)
        or      a
        jr      z, pin_l_next
        push    hl
        push    bc
        ld      de, 14
        add     hl, de
        ld      a, (hl)
        and     8 + 16
        jr      nz, pin_l_skip
        pop     bc
        pop     hl
        push    hl
        push    bc
        ld      b, 10
pin_l_name:
        ld      a, (hl)
        cp      ' '
        jr      z, pin_l_pad
        push    hl
        push    bc
        call    C_CONOUT
        pop     bc
        pop     hl
pin_l_pad:
        inc     hl
        djnz    pin_l_name
        ld      de, 4                   ; hl = entry+10
        add     hl, de                  ; flags at +14
        ld      a, (hl)
        and     1
        ld      hl, pin_msg_pin
        jr      nz, pin_l_state
        ld      hl, pin_msg_unpin
pin_l_state:
        call    C_PRTMSG
        call    C_CRLF
pin_l_skip:
        pop     bc
        pop     hl
pin_l_next:
        ld      de, 20
        add     hl, de
        djnz    pin_l_lp
        ret

; pin_pack: move the pinned entry to the highest
; fitting run top in MM0:.  Best effort: no fitting
; run (fragmentation) leaves the file pinned in place.
pin_pack:
        ld      hl, (pin_ent)
        ld      de, 15
        add     hl, de
        ld      a, (hl)                 ; kind
        cp      1
        ret     z                       ; resident: in place
        inc     hl
        ld      a, (hl)                 ; refcount
        or      a
        ret     nz                      ; ref-held: in place
        ld      hl, (pin_ent)
        ld      de, 10
        add     hl, de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      a, e
        ld      (pin_old), a            ; start block (page)
        inc     hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)                 ; size
        ld      hl, 255
        add     hl, de
        ld      a, h
        ld      (pin_nblk), a           ; ceil(size / 256)
        or      a
        ret     z
        ; scan bitmap runs for the highest top end
        xor     a
        ld      (pin_blk), a
        ld      (pin_runlen), a
        ld      (pin_besttop), a
pin_s_lp:
        ld      a, (pin_blk)
        cp      0d0h                    ; below the driver zone
        jr      nc, pin_s_end
        call    pin_used
        jr      nz, pin_s_used
        ld      a, (pin_runlen)
        or      a
        jr      nz, pin_s_grow
        ld      a, (pin_blk)
        ld      (pin_runstart), a
pin_s_grow:
        ld      hl, pin_runlen
        inc     (hl)
        jr      pin_s_next
pin_s_used:
        call    pin_consider
        xor     a
        ld      (pin_runlen), a
pin_s_next:
        ld      hl, pin_blk
        inc     (hl)
        jr      pin_s_lp
pin_s_end:
        call    pin_consider
        ld      a, (pin_besttop)
        or      a
        ret     z                       ; no fitting run
        ld      a, (pin_beststart)
        ld      hl, pin_old
        cp      (hl)
        ret     z                       ; already top-packed
        ; copy blocks old -> new (runs never overlap)
        ld      a, (pin_old)
        ld      (pin_src), a
        ld      a, (pin_beststart)
        ld      (pin_dst), a
        ld      a, (pin_nblk)
        ld      (pin_left), a
pin_cp_lp:
        ld      a, (pin_src)            ; block = page
        ld      h, a
        ld      l, 0
        ld      a, (pin_dst)
        ld      d, a
        ld      e, 0
        ld      bc, 256
        ldir
        ld      hl, pin_src
        inc     (hl)
        ld      hl, pin_dst
        inc     (hl)
        ld      hl, pin_left
        dec     (hl)
        jr      nz, pin_cp_lp
        ; bitmap: mark new run, free old run
        ld      a, (pin_beststart)
        ld      c, 1
        call    pin_mark_run
        ld      a, (pin_old)
        ld      c, 0
        call    pin_mark_run
        ; entry start = new block
        ld      hl, (pin_ent)
        ld      de, 10
        add     hl, de
        ld      a, (pin_beststart)
        ld      (hl), a
        inc     hl
        ld      (hl), 0
        ret

pin_consider:
        ld      a, (pin_runlen)
        ld      hl, pin_nblk
        cp      (hl)
        ret     c                       ; run too small
        ld      a, (pin_runstart)
        ld      hl, pin_runlen
        add     a, (hl)                 ; run top end
        ld      hl, pin_besttop
        cp      (hl)
        ret     c
        ret     z                       ; not higher
        ld      (pin_besttop), a
        ld      hl, pin_nblk
        sub     (hl)
        ld      (pin_beststart), a
        ret

; pin_used: (pin_blk) -> nz = used in the bitmap.
pin_used:
        ld      a, (pin_blk)
        call    pin_bm_ptr              ; hl = byte, a = mask
        and     (hl)
        ret

; pin_mark_run: a = start block, c = 0 free / 1 used,
; (pin_nblk) blocks.
pin_mark_run:
        ld      (pin_blk), a
        ld      a, c
        ld      (pin_markval), a
        ld      a, (pin_nblk)
        ld      (pin_left), a
pin_mr_lp:
        ld      a, (pin_blk)
        call    pin_bm_ptr
        ld      c, a
        ld      a, (pin_markval)
        or      a
        jr      z, pin_mr_free
        ld      a, (hl)
        or      c
        ld      (hl), a
        jr      pin_mr_next
pin_mr_free:
        ld      a, c
        cpl
        and     (hl)
        ld      (hl), a
pin_mr_next:
        ld      hl, pin_blk
        inc     (hl)
        ld      hl, pin_left
        dec     (hl)
        jr      nz, pin_mr_lp
        ret

; pin_bm_ptr: a = block -> hl = bitmap byte, a = mask.
pin_bm_ptr:
        ld      c, a
        srl     a
        srl     a
        srl     a
        ld      e, a
        ld      d, 0
        ld      hl, 01a40h              ; bitmap (meta+64)
        add     hl, de
        ld      a, c
        and     7
        ld      b, a
        ld      a, 1
        jr      z, pin_bm_done
pin_bm_sh:
        add     a, a
        djnz    pin_bm_sh
pin_bm_done:
        ret

; ---------------------------------------------------------------
; M [MM0:]name - delete an MM0: index entry (TMSH TOS
; specification, 2026-12-21). Frees the entry's bitmap
; run and unlinks the name; the bytes stay until the
; allocator reuses them. Reservation / SYS entries,
; resident entries (cleanup first, as in DDMAP) and
; ref-held entries refuse explicitly. Silent on
; success, like N F. This is the TOS face of DDMAP del
; for MM0: only; other segments keep DDMAP.
; ---------------------------------------------------------------
cmd_mdel:
        call    skip_sp
        push    hl
        ld      de, pin_w_mm0
        call    pin_prefix              ; optional MM0:
        jr      nc, cmd_mdel_name
        pop     hl
        push    hl
cmd_mdel_name:
        pop     de                      ; discard saved ptr
        call    parse_name              ; NAMEBUF
        jp      c, err_exit
        call    pin_meta_ok
        jr      c, cmd_mdel_nometa
        call    pin_find
        jr      c, cmd_mdel_absent
        ld      (pin_ent), hl
        ld      de, 14
        add     hl, de                  ; flags
        ld      a, (hl)
        and     2 + 16                  ; SYS / reservation
        jr      nz, cmd_mdel_reserved
        inc     hl                      ; kind
        ld      a, (hl)
        cp      1
        jr      z, cmd_mdel_resident
        inc     hl                      ; refcount
        ld      a, (hl)
        or      a
        jr      nz, cmd_mdel_inuse
        ; free the bitmap run: start page, ceil(size/256)
        ld      hl, (pin_ent)
        ld      de, 10
        add     hl, de
        ld      a, (hl)                 ; start block (page)
        ld      (pin_old), a
        inc     hl
        inc     hl                      ; +12 size
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      hl, 255
        add     hl, de
        ld      a, h
        ld      (pin_nblk), a
        or      a
        jr      z, cmd_mdel_unlink      ; size 0: no run
        ld      a, (pin_old)
        ld      c, 0
        call    pin_mark_run            ; clear the bits
cmd_mdel_unlink:
        ld      hl, (pin_ent)
        ld      (hl), 0                 ; name unlinked
        jp      shell_loop
cmd_mdel_nometa:
        ld      hl, pin_msg_nometa
        jr      cmd_mdel_msg
cmd_mdel_absent:
        ld      hl, pin_msg_absent
        jr      cmd_mdel_msg
cmd_mdel_reserved:
        ld      hl, pin_msg_reserved
        jr      cmd_mdel_msg
cmd_mdel_resident:
        ld      hl, pin_msg_resident
        jr      cmd_mdel_msg
cmd_mdel_inuse:
        ld      hl, pin_msg_inuse
cmd_mdel_msg:
        call    C_PRTMSG
        jp      shell_loop

pin_w_pin:      db      "PIN", 0
pin_w_unpin:    db      "UNPIN", 0
pin_w_mm0:      db      "MM0", 0
pin_sig:        db      "DDMM"
pin_msg_nometa: db      "NO MM0: - DDMAP INIT FIRST", 0
pin_msg_absent: db      "NO SUCH FILE", 0
pin_msg_reserved: db      "RESERVED ENTRY", 0
pin_msg_resident: db      "RESIDENT - CLEANUP FIRST", 0
pin_msg_inuse:  db      "IN USE", 0
pin_msg_pin:    db      " PIN", 0
pin_msg_unpin:  db      " -", 0
pin_line:       dw      0
pin_ent:        dw      0
pin_mode:       db      0
pin_old:        db      0
pin_nblk:       db      0
pin_blk:        db      0
pin_runstart:   db      0
pin_runlen:     db      0
pin_besttop:    db      0
pin_beststart:  db      0
pin_src:        db      0
pin_dst:        db      0
pin_left:       db      0
pin_markval:    db      0
