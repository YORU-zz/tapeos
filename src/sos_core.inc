; sos_core.inc - shared body of SOSMOD (main) and
; SOSUTL (utility overlay: FORMAT / ENUM / RENAME /
; REBUILD), the S-OS (Hu-BASIC family) foreign-format
; FSMOD module (spec 3.7.3 format ID 4 / 3.8).  The
; whole driver does not fit the 3,968 B seat, so it
; is split the FS2MOD/FS2UTL way: SOS_UTL defined
; builds the utility half.  See sosmod.z80 for the
; format definition and rules.
so_bad:
        scf
        ret

; --- physical layer: de = record, hl = buffer (FD) ---
so_wr:
        jp      C_DWRITE
; so_rd_dir: de = record -> DIRBUF.
so_rd_dir:
        ld      hl, DIRBUF
        jp      C_DREAD
; so_dir_rec: a = directory record index 0..15.
so_dir_rec:
        add     a, SOS_DIRREC
        ld      e, a
        ld      d, 0
        jr      so_rd_dir
; so_wr_dir_rec: a = index, DIRBUF -> record.
so_wr_dir_rec:
        add     a, SOS_DIRREC
        ld      e, a
        ld      d, 0
        ld      hl, DIRBUF
        jp      C_DWRITE
; so_grp_rec: a = group, b = sector in group
; -> de = record.
so_grp_rec:
        ld      l, a
        ld      h, 0
        call    so_shl4                 ; group * 16
        ld      e, b
        ld      d, 0
        add     hl, de
        ex      de, hl
        ret
; so_shl4: hl <<= 4.
so_shl4:
        add     hl, hl
        add     hl, hl
        add     hl, hl
        add     hl, hl
        ret

; so_cur_rec: (so_grp)/(so_secin) -> de = record.
so_cur_rec:
        ld      a, (so_secin)
        ld      b, a
        ld      a, (so_grp)
        jp      so_grp_rec
; so_fill: hl = dst, b = count, a = byte.
so_fill:
        ld      (hl), a
        inc     hl
        djnz    so_fill
        ret

; --- claim / validation ---
; so_open: drive must be FD, record 0 must carry
; the "Sys" signature and the group table (cached
; in IDXBUF) must be structurally valid.  Carry =
; not claimed; (so_err) = 0 not mine / 1 corrupt.
so_open:
        xor     a
        ld      (so_err), a
        ld      a, (FSMPB + PB_DRV)
        or      a
        jp      nz, so_bad
        ld      de, 0
        call    so_rd_dir
        jp      c, so_bad               ; unreadable: not mine
        ld      hl, DIRBUF + 14
        ld      de, so_sysstr
        ld      b, 3
so_op_sig:
        ld      a, (de)
        cp      (hl)
        jp      nz, so_bad
        inc     hl
        inc     de
        djnz    so_op_sig
        ; signature matched: from here it is mine
        ld      a, 1
        ld      (so_err), a
        ld      de, SOS_TABREC
        call    so_rd_dir
        ret     c
        ld      hl, DIRBUF
        ld      de, IDXBUF
        ld      bc, SOS_NGRP
        ldir                    ; keep IDXBUF+80.. as
                                ; variable scratch
        ld      a, (IDXBUF)
        cp      01h
        jp      nz, so_bad
        ld      a, (IDXBUF + 1)
        cp      08fh
        jp      nz, so_bad
        ld      hl, IDXBUF + 2
        ld      b, SOS_NGRP - 2
        ld      c, 2                    ; group index
so_op_lp:
        ld      a, (hl)
        or      a
        jr      z, so_op_nx             ; free
        cp      080h
        jr      nc, so_op_end
        cp      2
        jp      c, so_bad               ; link to 0/1
        cp      SOS_NGRP
        jp      nc, so_bad
        cp      c
        jp      z, so_bad               ; self link
        jr      so_op_nx
so_op_end:
        cp      090h
        jp      nc, so_bad              ; used sectors > 16
so_op_nx:
        inc     hl
        inc     c
        djnz    so_op_lp
        or      a
        ret

; so_probe: claim.  PB+22 = data start record
; (group 2), PB+26 = total records.  Not mine:
; carry, A = 0; corrupt: carry, A = 1.
so_probe:
        call    so_open
        jr      c, so_pr_bad
        ld      hl, 32
        ld      (FSMPB + PB_START), hl
        ld      hl, 0
        ld      (FSMPB + PB_START + 2), hl
        ld      hl, 1280
        ld      (FSMPB + PB_SIZE), hl
        ld      hl, 0
        ld      (FSMPB + PB_SIZE + 2), hl
        or      a
        ret
so_pr_bad:
        ld      a, (so_err)
        scf
        ret

; so_save_table: IDXBUF -> group table record.
so_save_table:
        ld      de, SOS_TABREC
        call    so_rd_dir
        ret     c
        ld      hl, IDXBUF
        ld      de, DIRBUF
        ld      bc, SOS_NGRP
        ldir
        ld      de, SOS_TABREC
        ld      hl, DIRBUF
        jp      so_wr
; so_gget: a = group -> a = table byte.
so_gget:
        call    so_gaddr
        ld      a, (hl)
        or      a                       ; z = free group
        ret
; so_gset: a = group, b = value.
so_gset:
        call    so_gaddr
        ld      (hl), b
        ret
so_gaddr:
        ld      e, a
        ld      d, 0
        ld      hl, IDXBUF
        add     hl, de
        ret
; so_gsec_of: a = group -> (so_gsec) = used
; sectors in it (16 linked, code-7Fh final).
so_gsec_of:
        call    so_gget
        cp      080h
        jr      c, so_gs_full
        sub     07fh
        jr      so_gs_st
so_gs_full:
        ld      a, 16
so_gs_st:
        ld      (so_gsec), a
        ret
; so_free_groups: -> a = free data groups (2..79).
so_free_groups:
        ld      hl, IDXBUF + 2
        ld      b, SOS_NGRP - 2
        ld      c, 0
so_fg_lp:
        ld      a, (hl)
        or      a
        jr      nz, so_fg_nx
        inc     c
so_fg_nx:
        inc     hl
        djnz    so_fg_lp
        ld      a, c
        ret

; --- name mapping ---
; so_map: PB name (16 B) -> (so_mname) 16 B
; (13 name + 3 extension, space padded, upper
; case).  Carry = unmappable.
so_map:
        ld      hl, FSMPB + PB_NAME
        jr      so_map_hl
; so_map_hl: hl = 16 B name -> (so_mname).
so_map_hl:
        ld      (so_src), hl
        ld      b, 16
        ld      c, 0
so_mp_len:
        ld      a, (hl)
        cp      ' '
        jr      z, so_mp_lenok
        or      a
        jr      z, so_mp_lenok
        inc     hl
        inc     c
        djnz    so_mp_len
so_mp_lenok:
        ld      a, c
        ld      (so_n), a
        or      a
        jp      z, so_bad
        ld      hl, (so_src)
        ld      b, c
        ld      d, 0
        xor     a
        ld      (so_dot), a
        ld      (so_hasdot), a
so_mp_dot:
        ld      a, (hl)
        cp      '.'
        jr      z, so_mp_dotf
        inc     hl
        inc     d
        djnz    so_mp_dot
        jr      so_mp_pos
so_mp_dotf:
        ld      a, 1
        ld      (so_hasdot), a
        ld      a, d
        ld      (so_dot), a
        or      a
        jp      z, so_bad               ; leading dot
        cp      14
        jp      nc, so_bad              ; name over 13
        ld      a, (so_n)
        sub     d
        dec     a
        jp      z, so_bad               ; trailing dot
        cp      4
        jp      nc, so_bad              ; ext too long
        ld      (so_extn), a
        ld      a, d
        ld      (so_namn), a
        jr      so_mp_split
so_mp_pos:
        ld      a, (so_n)
        cp      14
        jr      c, so_mp_pos1
        ld      a, 13
        ld      (so_namn), a
        ld      a, (so_n)
        sub     13
        ld      (so_extn), a
        jr      so_mp_split
so_mp_pos1:
        ld      (so_namn), a
        xor     a
        ld      (so_extn), a
so_mp_split:
        ld      hl, so_mname
        ld      b, 16
        ld      a, ' '
        call    so_fill
        ld      hl, (so_src)
        ld      de, so_mname
        ld      a, (so_namn)
        ld      b, a
        call    so_mp_cp
        ret     c
        ld      a, (so_extn)
        or      a
        ret     z
        ld      b, a
        ld      a, (so_hasdot)
        or      a
        jr      z, so_mp_expos
        ld      a, (so_dot)
        inc     a
        jr      so_mp_exoff
so_mp_expos:
        ld      a, (so_namn)
so_mp_exoff:
        ld      e, a
        ld      d, 0
        ld      hl, (so_src)
        add     hl, de
        ld      de, so_mname + 13
        jr      so_mp_cp
; so_mp_cp: copy b chars hl -> de, upper-case,
; validate against the Hu-BASIC illegal set.
so_mp_cp:
        ld      a, (hl)
        call    so_upcase
        call    so_legal
        ret     c
        ld      (de), a
        inc     hl
        inc     de
        djnz    so_mp_cp
        or      a
        ret
so_upcase:
        cp      'a'
        ret     c
        cp      'z' + 1
        ret     nc
        sub     20h
        ret
; so_legal: a = char; carry = illegal in a
; Hu-BASIC name (control, DEL, " \ / : ; .).
so_legal:
        cp      21h
        jp      c, so_bad
        cp      7fh
        jp      nc, so_bad
        push    hl
        push    bc
        ld      hl, so_illegal
        ld      b, 5
so_lg_lp:
        cp      (hl)
        jr      z, so_lg_bad
        inc     hl
        djnz    so_lg_lp
        pop     bc
        pop     hl
        or      a
        ret
so_lg_bad:
        pop     bc
        pop     hl
        scf
        ret
so_illegal:
        db      '"\/:;.'
so_sysstr:
        db      "Sys"
so_pfx_tail:
        db      "0:"

        IF      NOT DEFINED SOS_UTL
; so_ext_type: (so_mname) extension -> a = type
; class 0 Bin / 1 Bas / 2 Asc (spec 3.8 table).
so_ext_type:
        ld      hl, so_exttab
        ld      b, 6
so_et_lp:
        push    bc
        push    hl
        ld      de, so_mname + 13
        ld      b, 3
so_et_cmp:
        ld      a, (de)
        cp      (hl)
        jr      nz, so_et_no
        inc     hl
        inc     de
        djnz    so_et_cmp
        ld      a, (hl)                 ; class byte
        pop     hl
        pop     bc
        or      a
        ret
so_et_no:
        pop     hl
        pop     bc
        inc     hl
        inc     hl
        inc     hl
        inc     hl
        djnz    so_et_lp
        xor     a                       ; Bin
        ret
so_exttab:
        db      "BAS", 1, "TXT", 2, "ASC", 2
        db      "BAT", 2, "ASM", 2, "RND", 2

        ENDIF

; --- directory scan ---
; so_slot_off: a = slot -> a = slot * 32.
so_slot_off:
        add     a, a
        add     a, a
        add     a, a
        add     a, a
        add     a, a
        ret
; so_set_esec: (so_didx)/(so_slot) -> (so_esec)/
; (so_eoff).  Carry clear.
so_set_esec:
        ld      a, (so_didx)
        add     a, SOS_DIRREC
        ld      l, a
        ld      h, 0
        ld      (so_esec), hl
        ld      a, (so_slot)
        call    so_slot_off
        ld      (so_eoff), a
        or      a
        ret
; so_entry_ptr: (so_didx)/(so_slot) -> hl = entry
; in DIRBUF (the record must be loaded).
so_entry_ptr:
        ld      a, (so_slot)
        call    so_slot_off
        ld      e, a
        ld      d, 0
        ld      hl, DIRBUF
        add     hl, de
        ret
; so_name_match: hl = entry; z = name16 matches
; (so_mname), case folded.  hl preserved.
so_name_match:
        push    hl
        inc     hl
        ld      de, so_mname
        ld      b, 16
so_nm_lp:
        ld      a, (de)
        call    so_upcase
        ld      c, a
        ld      a, (hl)
        call    so_upcase
        cp      c
        jr      nz, so_nm_no
        inc     hl
        inc     de
        djnz    so_nm_lp
        pop     hl
        xor     a
        ret
so_nm_no:
        pop     hl
        or      1
        ret
; so_find_raw: (so_mname) -> RAWENT copy,
; (so_esec)/(so_eoff) its position.  First match
; wins; the scan stops at the FFh terminator.
; Carry = absent / I/O error.  so_open must have
; run (the table cache is not touched here).
so_find_raw:
        xor     a
        ld      (so_didx), a
so_fr_rec:
        ld      a, (so_didx)
        call    so_dir_rec
        ret     c
        xor     a
        ld      (so_slot), a
so_fr_ent:
        call    so_entry_ptr
        ld      a, (hl)
        cp      0ffh
        jp      z, so_bad               ; terminator
        or      a
        jr      z, so_fr_nx             ; deleted
        call    so_name_match
        jr      nz, so_fr_nx
        ld      de, RAWENT
        ld      bc, 32
        ldir
        jp      so_set_esec
so_fr_nx:
        call    so_inc_slot
        jr      nz, so_fr_ent
        call    so_inc_didx
        jr      nz, so_fr_rec
        scf
        ret
; so_inc_slot / so_inc_didx: advance the scan
; position; z = past the end (8 / 16).
so_inc_slot:
        ld      a, (so_slot)
        inc     a
        ld      (so_slot), a
        cp      8
        ret
so_inc_didx:
        ld      a, (so_didx)
        inc     a
        ld      (so_didx), a
        cp      16
        ret
; so_entry_at: (so_gidx) 0..127 -> hl = entry in
; DIRBUF.
so_entry_at:
        ld      a, (so_gidx)
        rrca
        rrca
        rrca
        and     1fh
        ld      (so_didx), a
        call    so_dir_rec
        ret     c
        ld      a, (so_gidx)
        and     07h
        ld      (so_slot), a
        jp      so_entry_ptr
        IF      NOT DEFINED SOS_UTL
; so_free_slots: -> a = reusable directory slots
; (deleted entries before the terminator, plus
; the terminator slot itself).
so_free_slots:
        xor     a
        ld      (so_slots), a
        ld      (so_didx), a
so_fs_rec:
        ld      a, (so_didx)
        call    so_dir_rec
        ret     c
        xor     a
        ld      (so_slot), a
so_fs_ent:
        call    so_entry_ptr
        ld      a, (hl)
        cp      0ffh
        jr      z, so_fs_term
        or      a
        jr      nz, so_fs_nx
        ld      a, (so_slots)
        inc     a
        ld      (so_slots), a
so_fs_nx:
        call    so_inc_slot
        jr      nz, so_fs_ent
        call    so_inc_didx
        jr      nz, so_fs_rec
        ld      a, (so_slots)
        or      a
        ret
so_fs_term:
        ld      a, (so_slots)
        inc     a
        or      a
        ret
; so_claim_slot: -> (so_esec)/(so_eoff) = first
; reusable slot.  When the slot is the FFh
; terminator, the following slot (if any) is
; marked FFh first, so stale entries beyond the
; old terminator cannot resurrect.  Carry =
; directory full / I/O error.
so_claim_slot:
        xor     a
        ld      (so_didx), a
so_cs_rec:
        ld      a, (so_didx)
        call    so_dir_rec
        ret     c
        xor     a
        ld      (so_slot), a
so_cs_ent:
        call    so_entry_ptr
        ld      a, (hl)
        or      a
        jr      z, so_cs_got             ; deleted slot
        cp      0ffh
        jr      z, so_cs_term
        call    so_inc_slot
        jr      nz, so_cs_ent
        call    so_inc_didx
        jr      nz, so_cs_rec
        scf
        ret
so_cs_term:
        ; remember the slot, then push the terminator
        ; one slot further (unless this is the last)
        ld      a, (so_didx)
        ld      (so_csdidx), a
        ld      a, (so_slot)
        ld      (so_csslot), a
        inc     a
        cp      8
        jr      nz, so_cs_same
        ld      a, (so_didx)
        inc     a
        cp      16
        jr      z, so_cs_got2            ; last slot: no next
        ld      (so_didx), a
        xor     a
        ld      (so_slot), a
        call    so_dir_rec
        ret     c
        ld      a, (DIRBUF)
        cp      0ffh
        jr      z, so_cs_got2
        ld      a, 0ffh
        ld      (DIRBUF), a
        ld      a, (so_didx)
        call    so_wr_dir_rec
        ret     c
        jr      so_cs_got2
so_cs_same:
        ld      (so_slot), a
        call    so_entry_ptr
        ld      a, (hl)
        cp      0ffh
        jr      z, so_cs_got2
        ld      (hl), 0ffh
        ld      a, (so_didx)
        call    so_wr_dir_rec
        ret     c
so_cs_got2:
        ld      a, (so_csdidx)
        ld      (so_didx), a
        ld      a, (so_csslot)
        ld      (so_slot), a
so_cs_got:
        jp      so_set_esec
; so_write_entry: RAWENT -> (so_esec)/(so_eoff).
so_write_entry:
        ld      de, (so_esec)
        call    so_rd_dir
        ret     c
        ld      a, (so_eoff)
        ld      e, a
        ld      d, 0
        ld      hl, DIRBUF
        add     hl, de
        ex      de, hl
        ld      hl, RAWENT
        ld      bc, 32
        ldir
        ld      de, (so_esec)
        ld      hl, DIRBUF
        jp      so_wr

        ENDIF

; --- chain / size ---
; so_ent_start: RAWENT -> a = start group.
; Carry = not a data group (2..79).
so_ent_start:
        ld      a, (RAWENT + 31)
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
        ld      a, (RAWENT + 30)
        and     07fh
        ld      e, a
        ld      d, 0
        add     hl, de
        ld      a, h
        or      a
        jp      nz, so_bad
        ld      a, l
        cp      2
        jp      c, so_bad
        cp      SOS_NGRP
        jp      nc, so_bad
        or      a
        ret
; so_classify: RAWENT type -> (so_type) 0/1/2,
; (so_attr) PB attribute bits.  Carry = directory
; (so_attr bit0 set, so_type = 3).
so_classify:
        ld      a, (RAWENT)
        ld      c, a
        xor     a
        ld      (so_attr), a
        ld      a, c
        and     040h
        jr      z, so_cl_a1
        ld      a, 2
        ld      (so_attr), a
so_cl_a1:
        ld      a, c
        and     010h
        jr      z, so_cl_a2
        ld      a, (so_attr)
        or      4
        ld      (so_attr), a
so_cl_a2:
        ld      a, c
        bit     7, a
        jr      nz, so_cl_dir
        bit     1, a
        jr      nz, so_cl_bas
        and     00ch
        jr      nz, so_cl_asc
        xor     a
        ld      (so_type), a
        or      a
        ret
so_cl_bas:
        ld      a, 1
        ld      (so_type), a
        or      a
        ret
so_cl_asc:
        ld      a, 2
        ld      (so_type), a
        or      a
        ret
so_cl_dir:
        ld      a, 3
        ld      (so_type), a
        ld      a, (so_attr)
        or      1
        ld      (so_attr), a
        scf
        ret
; so_bm_clear / so_bm_test_set: visited bitmap at
; IDXBUF+128 (10 B).  Test-set: a = group; carry =
; already visited.
so_bm_clear:
        ld      hl, IDXBUF + 128
        ld      b, 10
        xor     a
        jp      so_fill
so_bm_test_set:
        push    hl
        push    bc
        ld      c, a
        rrca
        rrca
        rrca
        and     1fh
        ld      hl, IDXBUF + 128
        ld      e, a
        ld      d, 0
        add     hl, de
        ld      a, c
        and     07h
        ld      b, a
        ld      a, 80h
        jr      z, so_bm_have
so_bm_sh:
        rrca
        djnz    so_bm_sh
so_bm_have:
        ld      c, a
        and     (hl)
        jr      nz, so_bm_seen
        ld      a, c
        or      (hl)
        ld      (hl), a
        pop     bc
        pop     hl
        or      a
        ret
so_bm_seen:
        pop     bc
        pop     hl
        scf
        ret
; so_chain_sectors: a = start group -> hl = used
; sectors in the chain.  Carry = bad chain
; (free group, loop, link out of range; the table
; was validated by so_open, so this is mostly the
; loop / free checks).
so_chain_sectors:
        ld      (so_grp), a
        ld      hl, 0
        ld      (so_secs), hl
        call    so_bm_clear
so_ch_lp:
        ld      a, (so_grp)
        call    so_bm_test_set
        ret     c                       ; loop
        ld      a, (so_grp)
        call    so_gget
        or      a
        jp      z, so_bad               ; free in chain
        cp      080h
        jr      nc, so_ch_end
        ld      (so_nextgrp), a
        ld      hl, (so_secs)
        ld      de, 16
        add     hl, de
        ld      (so_secs), hl
        ld      a, (so_nextgrp)
        ld      (so_grp), a
        jr      so_ch_lp
so_ch_end:
        sub     07fh                    ; used sectors 1..16
        ld      e, a
        ld      d, 0
        ld      hl, (so_secs)
        add     hl, de
        ld      (so_secs), hl
        or      a
        ret
; so_scan_asc: a = start group -> hl = Asc size
; (offset of the first 00h / 1Ah byte, or the
; chain capacity).  Carry = bad chain / I/O.
so_scan_asc:
        ld      (so_grp), a
        ld      hl, 0
        ld      (so_pos), hl
        xor     a
        ld      (so_steps), a
so_sa_grp:
        ld      a, (so_steps)
        inc     a
        ld      (so_steps), a
        cp      SOS_NGRP
        jp      nc, so_bad              ; loop guard
        ld      a, (so_grp)
        call    so_gget
        or      a
        jp      z, so_bad
        ld      a, (so_grp)
        call    so_gsec_of
        xor     a
        ld      (so_secin), a
so_sa_sec:
        call    so_cur_rec
        call    so_rd_dir
        ret     c
        ld      hl, DIRBUF
        xor     a
        ld      (so_i), a
so_sa_byte:
        ld      a, (hl)
        or      a
        jr      z, so_sa_hit
        cp      01ah
        jr      z, so_sa_hit
        inc     hl
        ld      a, (so_i)
        inc     a
        ld      (so_i), a
        jr      nz, so_sa_byte
        ld      hl, (so_pos)
        ld      de, 256
        add     hl, de
        ld      (so_pos), hl
        ld      a, (so_secin)
        inc     a
        ld      (so_secin), a
        ld      hl, so_gsec
        cp      (hl)
        jr      c, so_sa_sec
        ld      a, (so_grp)
        call    so_gget
        cp      080h
        jr      nc, so_sa_cap
        ld      (so_grp), a
        jr      so_sa_grp
so_sa_hit:
        ld      hl, (so_pos)
        ld      a, (so_i)
        ld      e, a
        ld      d, 0
        add     hl, de
        or      a
        ret
so_sa_cap:
        ld      hl, (so_pos)
        or      a
        ret
; so_entry_info: RAWENT -> (so_startgrp),
; (so_fsize), (so_type), (so_attr).  Carry =
; corrupt entry / chain.  Directories report
; size 0 and start group 0 when the field is not
; a data group.
so_entry_info:
        call    so_classify
        jr      c, so_ei_dir
        call    so_ent_start
        ret     c
        ld      (so_startgrp), a
        call    so_chain_sectors
        ret     c
        ld      (so_chainsecs), hl
        ld      a, (so_type)
        cp      2
        jr      z, so_ei_asc
        ld      hl, (RAWENT + 18)
        ld      (so_fsize), hl
        ; capacity: chainsecs * 256 >= size
        ld      hl, (so_chainsecs)
        ld      a, h
        or      a
        jr      nz, so_ei_ok            ; >= 256 sectors
        ld      h, l
        ld      l, 0                    ; hl = capacity
        ld      de, (so_fsize)
        or      a
        sbc     hl, de
        jp      c, so_bad
so_ei_ok:
        or      a
        ret
so_ei_asc:
        ld      a, (so_startgrp)
        call    so_scan_asc
        ret     c
        ld      (so_fsize), hl
        or      a
        ret
so_ei_dir:
        xor     a
        ld      (so_startgrp), a
        ld      hl, 0
        ld      (so_fsize), hl
        call    so_ent_start
        jr      c, so_ei_dok
        ld      (so_startgrp), a
so_ei_dok:
        or      a
        ret

; --- date/time ---
; so_bcd_dec: a = BCD -> a = binary, carry = bad.
so_bcd_dec:
        ld      c, a
        and     0fh
        cp      10
        jp      nc, so_bad
        ld      b, a
        ld      a, c
        rrca
        rrca
        rrca
        rrca
        and     0fh
        cp      10
        jp      nc, so_bad
        add     a, a
        ld      c, a
        add     a, a
        add     a, a
        add     a, c                    ; tens * 10
        add     a, b
        or      a
        ret
; so_mtime: RAWENT date/time -> PB+32 FAT-packed
; LE32 (time | date << 16), 0 when implausible.
so_mtime:
        ld      hl, 0
        ld      (FSMPB + PB_MTIME), hl
        ld      (FSMPB + PB_MTIME + 2), hl
        ld      a, (RAWENT + 24)
        call    so_bcd_dec
        ret     c
        ld      (so_yy), a
        ld      a, (RAWENT + 25)
        rrca
        rrca
        rrca
        rrca
        and     0fh
        or      a
        ret     z
        cp      13
        ret     nc
        ld      (so_mo), a
        ld      a, (RAWENT + 26)
        call    so_bcd_dec
        ret     c
        or      a
        ret     z
        cp      32
        ret     nc
        ld      (so_dd), a
        ld      a, (RAWENT + 27)
        call    so_bcd_dec
        ret     c
        cp      24
        ret     nc
        ld      (so_hh), a
        ld      a, (RAWENT + 28)
        call    so_bcd_dec
        ret     c
        cp      60
        ret     nc
        ld      (so_mm), a
        ; date = ((yy-80 or yy+20) << 9) | mo << 5 | dd
        ld      a, (so_yy)
        cp      80
        jr      nc, so_mt_y19
        add     a, 20
        jr      so_mt_y
so_mt_y19:
        sub     80
so_mt_y:
        ld      l, a
        ld      h, 0
        ld      b, 9
so_mt_sh1:
        add     hl, hl
        djnz    so_mt_sh1               ; year << 9
        ld      a, (so_mo)
        add     a, a
        add     a, a
        add     a, a
        add     a, a
        add     a, a                    ; mo << 5
        or      l
        ld      l, a
        ld      a, (so_dd)
        or      l
        ld      l, a
        ld      (FSMPB + PB_MTIME + 2), hl
        ; time = hh << 11 | mm << 5
        ld      a, (so_hh)
        ld      l, a
        ld      h, 0
        ld      b, 11
so_mt_sh2:
        add     hl, hl
        djnz    so_mt_sh2               ; hour << 11
        ld      a, (so_mm)
        add     a, a
        add     a, a
        add     a, a
        add     a, a
        add     a, a                    ; mm << 5 (may carry
        ld      e, a                    ; into bit 8: mm < 60
        ld      d, 0                    ; so mm<<5 < 1920)
        ld      a, (so_mm)
        rrca
        rrca
        rrca
        and     07h
        ld      d, a
        ld      a, e
        and     0e0h
        ld      e, a
        add     hl, de
        ld      (FSMPB + PB_MTIME), hl
        or      a
        ret
        IF      NOT DEFINED SOS_UTL
; so_stamp: -> (so_date5) 5 B entry date/time
; from the RTC; 1980-01-01 (Tuesday) on error.
so_stamp:
        ld      hl, so_rtbuf
        call    C_RTGET
        jp      c, so_st_def
        ld      a, (so_rtbuf + 1)
        or      a
        jp      z, so_st_def
        cp      13
        jp      nc, so_st_def
        ld      a, (so_rtbuf + 2)
        or      a
        jp      z, so_st_def
        cp      32
        jp      nc, so_st_def
        ld      a, (so_rtbuf + 3)
        cp      24
        jp      nc, so_st_def
        ld      a, (so_rtbuf + 4)
        cp      60
        jp      nc, so_st_def
        ld      hl, so_rtbuf
        ld      de, so_date5
        ld      b, 5
so_st_bcd:
        ld      a, b
        cp      4
        jr      z, so_st_bcdnx          ; month: weekday
                                        ; byte built below
        ld      a, (hl)
        push    bc
        push    hl
        push    de
        call    so_bcd_enc
        pop     de
        pop     hl
        pop     bc
        ld      (de), a
so_st_bcdnx:
        inc     hl
        inc     de
        djnz    so_st_bcd
        ; weekday: days since 1980-01-01 (Tuesday)
        ld      a, (so_rtbuf)
        cp      80
        jr      nc, so_st_y19
        add     a, 20
        jr      so_st_n
so_st_y19:
        sub     80
so_st_n:
        ld      (so_yy), a              ; years since 1980
        ld      b, a
        ld      hl, 0
        ld      de, 365
        or      a
        jr      z, so_st_m0
so_st_m1:
        add     hl, de
        djnz    so_st_m1
so_st_m0:
        ld      a, (so_yy)
        add     a, 3
        rrca
        rrca
        and     03fh                    ; (n + 3) / 4 leaps
        ld      e, a
        ld      d, 0
        add     hl, de
        ld      a, (so_rtbuf + 1)
        dec     a
        ld      e, a
        push    hl
        ld      hl, so_cum
        add     hl, de
        ld      e, (hl)
        ld      d, 0
        pop     hl
        add     hl, de
        ld      a, (so_rtbuf + 2)
        dec     a
        ld      e, a
        add     hl, de
        ld      a, (so_rtbuf + 1)
        cp      3
        jr      c, so_st_wk
        ld      a, (so_yy)
        and     03h
        jr      nz, so_st_wk
        inc     hl                      ; leap year, Mar+
so_st_wk:
        inc     hl
        inc     hl                      ; +2 (Tuesday = 2
                                        ; with Sunday = 0)
so_st_mod:
        ld      de, 7
        or      a
        sbc     hl, de
        jr      nc, so_st_mod
        add     hl, de                  ; hl = weekday
        ld      a, (so_rtbuf + 1)
        add     a, a
        add     a, a
        add     a, a
        add     a, a                    ; month << 4
        or      l
        ld      (so_date5 + 1), a
        ret
so_st_def:
        ld      hl, so_defdate
        ld      de, so_date5
        ld      bc, 5
        ldir
        ret
so_cum:
        db      0, 3, 3, 6, 1, 4, 6, 2   ; cumulative
        db      5, 0, 3, 5              ; days mod 7
so_defdate:
        db      080h, 012h, 001h, 0, 0
; so_bcd_enc: a (0..99 binary) -> a = BCD.
so_bcd_enc:
        ld      b, 0
so_be_lp:
        cp      10
        jr      c, so_be_d
        sub     10
        inc     b
        jr      so_be_lp
so_be_d:
        ld      c, a
        ld      a, b
        add     a, a
        add     a, a
        add     a, a
        add     a, a
        or      c
        ret

        ENDIF

; --- find / fill ---
; so_fill_pb: RAWENT + entry info -> PB fields and
; the ENTCPY synthetic entry.  HL = ENTCPY.
so_fill_pb:
        ld      a, (so_startgrp)
        ld      l, a
        ld      h, 0
        call    so_shl4                 ; start record
        ld      (FSMPB + PB_START), hl
        ld      hl, 0
        ld      (FSMPB + PB_START + 2), hl
        ld      hl, (so_fsize)
        ld      (FSMPB + PB_SIZE), hl
        ld      hl, 0
        ld      (FSMPB + PB_SIZE + 2), hl
        ld      hl, (RAWENT + 20)
        ld      (FSMPB + PB_LOAD), hl
        call    so_mtime
        ld      a, (so_attr)
        ld      (FSMPB + PB_ATTR), a
        ld      hl, ENTCPY
        ld      b, 32
        xor     a
        call    so_fill
        ld      hl, ENTCPY
        ld      b, 16
        ld      a, ' '
        call    so_fill
        call    so_dotted
        ld      a, (so_attr)
        ld      (ENTCPY + 16), a
        ld      hl, (RAWENT + 20)
        ld      (ENTCPY + 18), hl
        ld      hl, (FSMPB + PB_START)
        ld      (ENTCPY + 20), hl
        ld      hl, 0
        ld      (ENTCPY + 22), hl
        ld      hl, (so_fsize)
        ld      (ENTCPY + 24), hl
        ld      hl, 0
        ld      (ENTCPY + 26), hl
        ld      hl, (FSMPB + PB_MTIME)
        ld      (ENTCPY + 28), hl
        ld      hl, (FSMPB + PB_MTIME + 2)
        ld      (ENTCPY + 30), hl
        ld      hl, ENTCPY
        or      a
        ret
; so_dotted: RAWENT name16 -> ENTCPY name field.
; Dotted NAME.EXT when it fits 16, else the
; 16-character concatenation (13+3 case).
so_dotted:
        ld      hl, RAWENT + 1
        ld      b, 13
        call    so_trim_len
        ld      (so_namn), a
        ld      hl, RAWENT + 14
        ld      b, 3
        call    so_trim_len
        ld      (so_extn), a
        or      a
        jr      z, so_dt_nameonly
        ld      a, (so_namn)
        ld      c, a
        ld      a, (so_extn)
        add     a, c
        inc     a                       ; + dot
        cp      17
        jr      nc, so_dt_concat
        ; dotted
        ld      hl, RAWENT + 1
        ld      de, ENTCPY
        ld      a, (so_namn)
        ld      b, a
        call    so_dt_cp
        ld      a, '.'
        ld      (de), a
        inc     de
        ld      hl, RAWENT + 14
        ld      a, (so_extn)
        ld      b, a
        jr      so_dt_cp
so_dt_concat:
        ld      hl, RAWENT + 1
        ld      de, ENTCPY
        ld      bc, 16
        ldir
        ret
so_dt_nameonly:
        ld      hl, RAWENT + 1
        ld      de, ENTCPY
        ld      a, (so_namn)
        ld      b, a
        ; fall through
so_dt_cp:
        ld      a, b
        or      a
        ret     z
so_dt_cplp:
        ld      a, (hl)
        ld      (de), a
        inc     hl
        inc     de
        djnz    so_dt_cplp
        ret
; so_trim_len: hl = field, b = width -> a =
; length to the first space.
so_trim_len:
        ld      c, 0
so_tl_lp:
        ld      a, (hl)
        cp      ' '
        jr      z, so_tl_ok
        inc     hl
        inc     c
        djnz    so_tl_lp
so_tl_ok:
        ld      a, c
        or      a
        ret
; so_find: PB name -> PB fields, HL = ENTCPY.
so_find:
        call    so_open
        ret     c
        call    so_map
        ret     c
        call    so_find_raw
        ret     c
        call    so_entry_info
        ret     c
        jp      so_fill_pb

        IF      NOT DEFINED SOS_UTL
; --- alloc / commit ---
; so_find_run: a = groups needed -> (so_runstart).
; First fit over free groups 2..79.  Carry = none.
so_find_run:
        ld      (so_need), a
        ld      a, 2
        ld      (so_blk), a
so_fr_lp:
        ld      a, (so_blk)
        ld      (so_runstart), a
        xor     a
        ld      (so_runlen), a
so_fr_in:
        ld      a, (so_blk)
        cp      SOS_NGRP
        jr      nc, so_fr_end
        call    so_gget
        jr      nz, so_fr_used
        ld      a, (so_runlen)
        inc     a
        ld      (so_runlen), a
        ld      c, a
        ld      a, (so_need)
        cp      c
        jr      z, so_fr_ok
        jr      c, so_fr_ok
        ld      a, (so_blk)
        inc     a
        ld      (so_blk), a
        jr      so_fr_in
so_fr_used:
        ld      a, (so_blk)
        inc     a
        ld      (so_blk), a
        jr      so_fr_lp
so_fr_end:
        scf
        ret
so_fr_ok:
        or      a
        ret
; so_largest_run: -> (so_runstart)/(so_runlen).
so_largest_run:
        xor     a
        ld      (so_bestlen), a
        ld      (so_beststart), a
        ld      a, 2
        ld      (so_blk), a
so_lr_lp:
        ld      a, (so_blk)
        cp      SOS_NGRP
        jr      nc, so_lr_done
        call    so_gget
        jr      nz, so_lr_used
        ld      a, (so_blk)
        ld      (so_runstart), a
        xor     a
        ld      (so_runlen), a
so_lr_in:
        ld      a, (so_blk)
        cp      SOS_NGRP
        jr      nc, so_lr_cmp
        call    so_gget
        jr      nz, so_lr_cmp
        ld      a, (so_runlen)
        inc     a
        ld      (so_runlen), a
        ld      a, (so_blk)
        inc     a
        ld      (so_blk), a
        jr      so_lr_in
so_lr_cmp:
        ld      a, (so_runlen)
        ld      c, a
        ld      a, (so_bestlen)
        cp      c
        jr      nc, so_lr_lp
        ld      a, c
        ld      (so_bestlen), a
        ld      a, (so_runstart)
        ld      (so_beststart), a
        jr      so_lr_lp
so_lr_used:
        ld      a, (so_blk)
        inc     a
        ld      (so_blk), a
        jr      so_lr_lp
so_lr_done:
        ld      a, (so_bestlen)
        or      a
        jp      z, so_bad
        ld      (so_runlen), a
        ld      a, (so_beststart)
        ld      (so_runstart), a
        or      a
        ret
; so_need_groups: (so_req) bytes + (so_type)
; -> a = groups to reserve (at least 1; Asc
; reserves the terminator byte too).
so_need_groups:
        ld      hl, (so_req)
        ld      a, (so_type)
        cp      2
        jr      nz, so_ng_go
        inc     hl                      ; terminator byte
        ld      a, h
        or      l
        jr      nz, so_ng_go
        ld      a, 16                   ; 65,536 B payload
        ret
so_ng_go:
        ; groups = ceil(hl / 4096), hl <= 65536
        ld      a, h
        rrca
        rrca
        rrca
        rrca
        and     0fh
        ld      c, a
        ld      a, l
        or      a
        jr      nz, so_ng_rnd
        ld      a, h
        and     0fh
        jr      z, so_ng_have
so_ng_rnd:
        inc     c
so_ng_have:
        ld      a, c
        or      a
        ret     nz
        inc     a                       ; empty file: 1 group
        ret
; so_alloc: PB size = bytes to reserve (flag bit1
; = reserve the largest contiguous run, capped at
; the 65,535 B entry limit).  PB+30 = load address
; to record.  Pending state in PB+43..62: start
; group, group count, name16, load (PB+63 is the
; veneer's fsm_loading cell).  PB start =
; first record of the run.  Overwrite is COW: the
; run excludes the old chain.
so_alloc:
        call    so_open
        ret     c
        call    so_map
        ret     c
        call    so_ext_type
        ld      (so_type), a
        ; existing file?  directory refuses; a file
        ; makes the directory-slot check pass (its
        ; slot is recycled at COMMIT)
        xor     a
        ld      (so_exists), a
        call    so_find_raw
        jr      c, so_al_new
        ld      a, (RAWENT)
        bit     7, a
        jp      nz, so_bad              ; directory
        ld      a, 1
        ld      (so_exists), a
so_al_new:
        ld      a, (FSMPB + PB_FLAG)
        and     2
        jr      nz, so_al_max
        ld      hl, (FSMPB + PB_SIZE + 2)
        ld      a, h
        or      l
        jp      nz, so_bad
        ld      hl, (FSMPB + PB_SIZE)
        ld      (so_req), hl
        call    so_need_groups
        call    so_find_run
        ret     c
        ld      a, (so_need)
        ld      (so_count), a
        jr      so_al_have
so_al_max:
        call    so_largest_run
        ret     c
        ld      a, (so_runlen)
        cp      17
        jr      c, so_al_capok
        ld      a, 17                    ; 65,535 B + term.
so_al_capok:
        ld      (so_count), a
        ; PB size = min(count * 4096 - (Asc ? 1 : 0),
        ; 65535); count >= 16 always caps (the shift
        ; would wrap 16 bits)
        cp      16
        jr      c, so_al_szcalc
        ld      hl, 65535
        jr      so_al_szok
so_al_szcalc:
        ld      l, a
        ld      h, 0
        ld      b, 12
so_al_sh:
        add     hl, hl
        djnz    so_al_sh                ; count * 4096
        ld      a, (so_type)
        cp      2
        jr      nz, so_al_szok
        dec     hl
so_al_szok:
        ld      (FSMPB + PB_SIZE), hl
        ld      hl, 0
        ld      (FSMPB + PB_SIZE + 2), hl
so_al_have:
        call    so_free_slots
        ret     c
        or      a
        jr      nz, so_al_slotok
        ld      a, (so_exists)
        or      a
        jp      z, so_bad               ; directory full
so_al_slotok:
        ; pending state PB+43..62 (PB+63 is the
        ; veneer's fsm_loading cell): runstart,
        ; count, name16, load
        ld      a, (so_runstart)
        ld      (FSMPB + PB_STATE), a
        ld      a, (so_count)
        ld      (FSMPB + PB_STATE + 1), a
        ld      hl, so_mname
        ld      de, FSMPB + PB_STATE + 2
        ld      bc, 16
        ldir
        ld      hl, (FSMPB + PB_LOAD)
        ld      (FSMPB + PB_STATE + 18), hl
        ld      a, (so_runstart)
        ld      l, a
        ld      h, 0
        call    so_shl4
        ld      (FSMPB + PB_START), hl
        ld      hl, 0
        ld      (FSMPB + PB_START + 2), hl
        or      a
        ret
; so_free_chain: a = start group; free the chain
; in the table cache (step-capped).
so_free_chain:
        ld      (so_grp), a
        ld      b, SOS_NGRP
so_fc_lp:
        push    bc
        ld      a, (so_grp)
        call    so_gget
        ld      (so_nextgrp), a
        ld      a, (so_grp)
        ld      b, 0
        call    so_gset
        pop     bc
        ld      a, (so_nextgrp)
        cp      080h
        ret     nc                      ; final group
        or      a
        ret     z                       ; was free
        ld      (so_grp), a
        djnz    so_fc_lp
        ret
; so_erase_old: (so_mname) file, if present and
; not a directory: free its chain in the cache
; and mark its entry deleted.  Absence is fine.
so_erase_old:
        call    so_find_raw
        jr      nc, so_eo_found
        or      a                       ; absent is fine
        ret
so_eo_found:
        ld      a, (RAWENT)
        bit     7, a
        jp      nz, so_bad
        call    so_ent_start
        jr      c, so_eo_mark           ; bad start: just
        call    so_free_chain           ; mark deleted
so_eo_mark:
        jp      so_mark_deleted
; so_pad_term: Asc terminator at (so_req) within
; the reserved run: 00h at the size offset, zeros
; to the sector end.  The sector is the one the
; caller streamed last, or a fresh one when the
; size is sector-exact.
so_pad_term:
        ld      a, (so_type)
        cp      2
        jr      z, so_pt_go
        or      a                       ; not Asc: done
        ret
so_pt_go:
        ld      hl, (so_req)
        ld      a, h
        rrca
        rrca
        rrca
        rrca
        and     0fh
        ld      (so_grpidx), a           ; group in run
        ld      a, h
        and     0fh
        ld      (so_secin), a           ; sector in group
        ld      a, (so_runstart)
        ld      c, a
        ld      a, (so_grpidx)
        add     a, c
        ld      b, a
        ld      a, (so_secin)
        ld      c, a
        ld      a, b
        ld      b, c
        call    so_grp_rec
        ld      (so_rec), de
        ld      a, (so_req)
        or      a
        jr      z, so_pt_fresh          ; sector-exact:
                                        ; fresh sector
        call    so_rd_dir
        ret     c
        jr      so_pt_fill
so_pt_fresh:
        ld      hl, DIRBUF
        ld      b, 0
        xor     a
so_pt_z:
        ld      (hl), a
        inc     hl
        djnz    so_pt_z
so_pt_fill:
        ld      a, (so_req)
        ld      e, a
        ld      d, 0
        ld      hl, DIRBUF
        add     hl, de
        ld      b, a
        xor     a
so_pt_lp:
        ld      (hl), a                 ; 00h terminator
        inc     hl                     ; + zero fill
        inc     b
        jr      nz, so_pt_lp
        ld      de, (so_rec)
        ld      hl, DIRBUF
        jp      so_wr
; so_commit: PB size = exact bytes.  Append the
; Asc terminator, erase the old file, mark the
; new chain in the table, write the entry, save
; the table.
so_commit:
        ld      a, (FSMPB + PB_STATE)
        cp      2
        jp      c, so_bad               ; no pending alloc
        cp      SOS_NGRP
        jp      nc, so_bad
        ld      (so_runstart), a
        ld      a, (FSMPB + PB_STATE + 1)
        or      a
        jp      z, so_bad
        cp      18
        jp      nc, so_bad
        ld      (so_count), a
        ld      hl, FSMPB + PB_STATE + 2
        ld      de, so_mname
        ld      bc, 16
        ldir
        ld      hl, (FSMPB + PB_STATE + 18)
        ld      (so_load), hl
        ld      a, (FSMPB + PB_DRV)
        or      a
        jp      nz, so_bad
        ld      hl, (FSMPB + PB_SIZE + 2)
        ld      a, h
        or      l
        jp      nz, so_bad
        ld      hl, (FSMPB + PB_SIZE)
        ld      (so_req), hl
        call    so_ext_type
        ld      (so_type), a
        call    so_need_groups
        ld      c, a
        ld      a, (so_count)
        cp      c
        jp      c, so_bad               ; exceeds reserve
        ld      a, c
        ld      (so_usedgrp), a
        call    so_open
        ret     c
        call    so_pad_term
        ret     c
        call    so_erase_old
        ret     c
        ; mark the chain: link used groups, final
        ; group end code from used sectors
        ld      hl, (so_req)
        ld      a, (so_type)
        cp      2
        jr      nz, so_cm_secs
        inc     hl                      ; + terminator
so_cm_secs:
        ; used sectors = ceil(hl / 256), at least 1
        ld      a, h
        ld      (so_usedsec), a
        ld      a, l
        or      a
        jr      z, so_cm_secok
        ld      a, (so_usedsec)
        inc     a
        ld      (so_usedsec), a
so_cm_secok:
        ld      a, (so_usedsec)
        or      a
        jr      nz, so_cm_mark
        ; 0 means either an empty Bin file (1 sector)
        ; or 256 used sectors (65,535 B Asc + term.),
        ; whose final-group code the & 0fh below
        ; already yields; only the empty case bumps
        ld      hl, (so_req)
        ld      a, h
        or      l
        jr      nz, so_cm_mark
        ld      a, 1
        ld      (so_usedsec), a
so_cm_mark:
        xor     a
        ld      (so_i), a
so_cm_lp:
        ld      a, (so_i)
        ld      c, a
        ld      a, (so_usedgrp)
        dec     a
        cp      c
        jr      z, so_cm_final
        ld      a, (so_runstart)
        add     a, c
        ld      b, a
        inc     b                       ; next group
        call    so_gset                 ; a = group
        ld      a, (so_i)
        inc     a
        ld      (so_i), a
        jr      so_cm_lp
so_cm_final:
        ld      a, (so_usedsec)
        dec     a
        and     0fh
        add     a, 080h                 ; end code
        ld      b, a
        ld      a, (so_runstart)
        ld      c, a
        ld      a, (so_i)
        add     a, c
        call    so_gset
        ; build the entry
        call    so_claim_slot
        ret     c
        ld      hl, RAWENT
        ld      b, 32
        xor     a
        call    so_fill
        ld      a, (so_type)
        or      a
        jr      z, so_cm_t0
        cp      1
        jr      z, so_cm_t1
        ld      a, 004h
        jr      so_cm_tm
so_cm_t0:
        ld      a, 001h
        jr      so_cm_tm
so_cm_t1:
        ld      a, 002h
so_cm_tm:
        ld      (RAWENT), a
        ld      hl, so_mname
        ld      de, RAWENT + 1
        ld      bc, 16
        ldir
        ld      a, 020h
        ld      (RAWENT + 17), a         ; no password
        ld      a, (so_type)
        cp      2
        jr      z, so_cm_sz              ; Asc: size 0
        ld      hl, (so_req)
        ld      (RAWENT + 18), hl
so_cm_sz:
        ld      hl, (so_load)
        ld      (RAWENT + 20), hl
        ld      (RAWENT + 22), hl       ; exec = load
        call    so_stamp
        ld      hl, so_date5
        ld      de, RAWENT + 24
        ld      bc, 5
        ldir
        ld      a, (so_runstart)
        ld      (RAWENT + 30), a        ; +29/+31 stay 0
        call    so_write_entry
        ret     c
        call    so_save_table
        ret     c
        xor     a
        ld      (FSMPB + PB_STATE), a
        or      a
        ret
; so_delete: PB name.
so_delete:
        call    so_open
        ret     c
        call    so_map
        ret     c
        call    so_find_raw
        ret     c
        ld      a, (RAWENT)
        bit     7, a
        jp      nz, so_bad              ; directory
        call    so_ent_start
        jr      c, so_dl_mark
        call    so_free_chain
so_dl_mark:
        call    so_mark_deleted
        ret     c
        jp      so_save_table
; so_mark_deleted: entry at (so_esec)/(so_eoff)
; type byte = 0.
so_mark_deleted:
        ld      de, (so_esec)
        call    so_rd_dir
        ret     c
        ld      a, (so_eoff)
        ld      e, a
        ld      d, 0
        ld      hl, DIRBUF
        add     hl, de
        ld      (hl), 0
        ld      de, (so_esec)
        ld      hl, DIRBUF
        jp      so_wr
        ENDIF

        IF      DEFINED SOS_UTL
; so_rename: PB name old, PB+36 -> new name 16 B,
; PB+38 new parent must be 0 (root).
so_rename:
        ld      hl, (FSMPB + PB_DIR2)
        ld      a, h
        or      l
        jp      nz, so_bad
        call    so_open
        ret     c
        call    so_map
        ret     c
        call    so_find_raw
        ret     c
        ld      hl, (so_esec)
        ld      (so_oldesec), hl
        ld      a, (so_eoff)
        ld      (so_oldeoff), a
        ld      hl, (FSMPB + PB_PTR)
        call    so_map_hl               ; new -> so_mname
        ret     c
        call    so_find_raw             ; new must absent
        jp      nc, so_bad
        ld      de, (so_oldesec)
        call    so_rd_dir
        ret     c
        ld      a, (so_oldeoff)
        ld      e, a
        ld      d, 0
        ld      hl, DIRBUF
        add     hl, de
        inc     hl                      ; name field
        ex      de, hl
        ld      hl, so_mname
        ld      bc, 16
        ldir
        ld      de, (so_oldesec)
        ld      hl, DIRBUF
        jp      so_wr

; --- enum ---
; so_enum: PB+18 dir must be 0, PB+36 buffer,
; PB+26 capacity (entries), PB+22 start index.
; Out: PB+26 returned, PB+22 next index or
; 0FFFFh, PB+1 bit0 more, PB+32 free blocks in
; 256 B units.  Unique names in directory order;
; a duplicate after the first is skipped.
so_enum:
        ld      hl, (FSMPB + PB_DIR)
        ld      a, h
        or      l
        jp      nz, so_bad
        call    so_open
        ret     c
        ld      hl, (FSMPB + PB_START)
        ld      (so_skip), hl
        ld      (so_startidx), hl
        ld      hl, (FSMPB + PB_SIZE)
        ld      (so_cap), hl
        ld      hl, (FSMPB + PB_PTR)
        ld      (so_buf), hl
        ld      hl, 0
        ld      (so_out), hl
        ld      (so_seen), hl
        xor     a
        ld      (so_gidx), a
so_en_lp:
        ld      a, (so_gidx)
        cp      128
        jr      nc, so_en_done
        call    so_entry_at
        ret     c
        ld      a, (hl)
        cp      0ffh
        jr      z, so_en_done            ; terminator
        or      a
        jr      z, so_en_nx             ; deleted
        call    so_is_first
        jr      nz, so_en_nx
        ld      hl, (so_skip)
        ld      a, h
        or      l
        jr      z, so_en_take
        dec     hl
        ld      (so_skip), hl
        jr      so_en_count
so_en_take:
        ld      hl, (so_out)
        ld      de, (so_cap)
        or      a
        sbc     hl, de
        jr      nc, so_en_count         ; buffer full
        call    so_enum_one
        ret     c
        ld      hl, (so_out)
        inc     hl
        ld      (so_out), hl
so_en_count:
        ld      hl, (so_seen)
        inc     hl
        ld      (so_seen), hl
so_en_nx:
        ld      a, (so_gidx)
        inc     a
        ld      (so_gidx), a
        jr      so_en_lp
so_en_done:
        ld      hl, (so_out)
        ld      (FSMPB + PB_SIZE), hl
        ld      hl, 0
        ld      (FSMPB + PB_SIZE + 2), hl
        ld      (FSMPB + PB_START + 2), hl
        xor     a
        ld      (FSMPB + PB_FLAG), a
        ld      hl, (so_seen)
        ld      de, (so_out)
        or      a
        sbc     hl, de
        jr      z, so_en_end
        ld      hl, (so_out)
        ld      de, (so_cap)
        or      a
        sbc     hl, de
        jr      c, so_en_end
        ld      a, 1
        ld      (FSMPB + PB_FLAG), a
        ld      hl, (so_startidx)
        ld      de, (so_out)
        add     hl, de
        ld      (FSMPB + PB_START), hl
        jr      so_en_free
so_en_end:
        ld      hl, 0ffffh
        ld      (FSMPB + PB_START), hl
so_en_free:
        call    so_free_groups
        ld      l, a
        ld      h, 0
        call    so_shl4                 ; 256 B units
        ld      (FSMPB + PB_MTIME), hl
        ld      hl, 0
        ld      (FSMPB + PB_MTIME + 2), hl
        or      a
        ret
; so_is_first: entry at (so_gidx); z when no
; earlier live entry has the same folded name16.
; The candidate name is saved to so_candname.
so_is_first:
        inc     hl
        ld      de, so_candname
        ld      b, 16
so_if_cp:
        ld      a, (hl)
        ld      (de), a
        inc     hl
        inc     de
        djnz    so_if_cp
        xor     a
        ld      (so_iidx), a
        ld      a, 0ffh
        ld      (so_lastrec), a
so_if_lp:
        ld      a, (so_iidx)
        ld      c, a
        ld      a, (so_gidx)
        cp      c
        jr      z, so_if_yes
        ld      a, (so_iidx)
        rrca
        rrca
        rrca
        and     1fh
        ld      c, a
        ld      a, (so_lastrec)
        cp      c
        jr      z, so_if_have
        ld      a, c
        ld      (so_lastrec), a
        call    so_dir_rec
        ret     c
so_if_have:
        ld      a, (so_iidx)
        and     07h
        ld      (so_slot), a
        call    so_entry_ptr
        ld      a, (hl)
        cp      0ffh
        jr      z, so_if_yes             ; terminator: the
                                        ; candidate is past
                                        ; it only if gidx
                                        ; is too (not here)
        or      a
        jr      z, so_if_nx
        inc     hl
        ld      de, so_candname
        ld      b, 16
so_if_cmp:
        ld      a, (de)
        call    so_upcase
        ld      c, a
        ld      a, (hl)
        call    so_upcase
        cp      c
        jr      nz, so_if_nx
        inc     hl
        inc     de
        djnz    so_if_cmp
        or      1                       ; duplicate
        ret
so_if_nx:
        ld      a, (so_iidx)
        inc     a
        ld      (so_iidx), a
        jr      so_if_lp
so_if_yes:
        xor     a
        ret
; so_enum_one: write the candidate's 32 B entry
; at (so_buf), advance so_buf.
so_enum_one:
        ld      hl, so_candname
        ld      de, so_mname
        ld      bc, 16
        ldir
        call    so_find_raw
        ret     c
        call    so_entry_info
        ret     c
        call    so_fill_pb
        ld      hl, ENTCPY
        ld      de, (so_buf)
        ld      bc, 32
        ldir
        ld      (so_buf), de
        or      a
        ret

        ENDIF

        IF      NOT DEFINED SOS_UTL
; --- path ---
; so_path: PB+36 -> path string, PB+18 cwd
; (ignored, flat).  Out: PB name/parent(0)/flag
; bit0 exists, bit1 directory, bit2 trailing
; slash; start/size/load/attr when present.
; Carry with A=0 absent, A=1 error.
so_path:
        call    so_open
        jp      c, so_pa_err
        ld      hl, (FSMPB + PB_PTR)
        ld      (so_src), hl
        ; optional FD0: / RD0: prefix
        ld      a, (hl)
        call    so_upcase
        cp      'F'
        jr      z, so_pa_pfx
        cp      'R'
        jr      nz, so_pa_body
so_pa_pfx:
        inc     hl
        ld      a, (hl)
        call    so_upcase
        cp      'D'
        jr      nz, so_pa_body0
        inc     hl
        ld      de, so_pfx_tail
        ld      b, 2
so_pa_pfxlp:
        ld      a, (de)
        cp      (hl)
        jr      nz, so_pa_body0
        inc     hl
        inc     de
        djnz    so_pa_pfxlp
        ld      (so_src), hl
        jr      so_pa_body
so_pa_body0:
        ld      hl, (so_src)
so_pa_body:
        ld      a, (hl)
        cp      '/'
        jr      z, so_pa_slash
        cp      5ch
        jr      nz, so_pa_name
so_pa_slash:
        inc     hl
        ld      (so_src), hl
so_pa_name:
        ld      hl, FSMPB + PB_NAME
        ld      b, 16
        ld      a, ' '
        call    so_fill
        xor     a
        ld      (so_trail), a
        ld      hl, (so_src)
        ld      de, FSMPB + PB_NAME
        ld      c, 0
so_pa_cp:
        ld      a, (hl)
        or      a
        jr      z, so_pa_done
        cp      ' '
        jr      z, so_pa_done
        cp      '/'
        jr      z, so_pa_trail
        cp      5ch
        jr      z, so_pa_trail
        cp      ':'
        jp      z, so_pa_err
        ld      a, c
        cp      16
        jp      nc, so_pa_err
        ld      a, (hl)
        call    so_upcase
        ld      (de), a
        inc     hl
        inc     de
        inc     c
        jr      so_pa_cp
so_pa_trail:
        inc     hl
        ld      a, (hl)
        or      a
        jr      nz, so_pa_err           ; deeper: flat
        ld      a, 1
        ld      (so_trail), a
so_pa_done:
        ld      a, c
        or      a
        jr      z, so_pa_root
        ld      hl, 0
        ld      (FSMPB + PB_DIR), hl
        ld      (FSMPB + PB_DIR + 2), hl
        ld      a, (FSMPB + PB_NAME)
        cp      '.'
        jr      nz, so_pa_find
        ld      a, (FSMPB + PB_NAME + 1)
        cp      ' '
        jr      nz, so_pa_find
        ld      a, 3
        ld      (FSMPB + PB_FLAG), a
        xor     a
        ld      (FSMPB + PB_ATTR), a
        or      a
        ret
so_pa_root:
        ld      hl, FSMPB + PB_NAME
        ld      (hl), '.'
        ld      hl, 0
        ld      (FSMPB + PB_DIR), hl
        ld      (FSMPB + PB_DIR + 2), hl
        ld      a, 3
        ld      (FSMPB + PB_FLAG), a
        xor     a
        ld      (FSMPB + PB_ATTR), a
        or      a
        ret
so_pa_find:
        call    so_map
        jr      c, so_pa_err
        call    so_find_raw
        jr      c, so_pa_absent
        call    so_entry_info
        jr      c, so_pa_err
        call    so_fill_pb
        ld      a, (so_attr)
        and     1
        jr      nz, so_pa_dir
        ld      a, (so_trail)
        or      a
        jr      nz, so_pa_absent        ; file with /
        ld      a, 1
        ld      (FSMPB + PB_FLAG), a
        or      a
        ret
so_pa_dir:
        ld      a, 3
        ld      (FSMPB + PB_FLAG), a
        or      a
        ret
so_pa_absent:
        ld      a, (so_trail)
        add     a, a
        add     a, a
        ld      (FSMPB + PB_FLAG), a
        xor     a
        scf
        ret
so_pa_err:
        ld      a, 1
        scf
        ret

        ENDIF

        IF      DEFINED SOS_UTL
; --- format / rebuild ---
; so_format: explicit format.  Boot header with
; the "Sys" signature (name TAPEOS; no system
; file is written, so the volume is data-only),
; group table with the system chain, empty
; directory, and record 32 zeroed (it is the
; TOSD descriptor record MINFO reads; left over,
; the fresh volume would be claimed as TOSD and
; never reach the foreign gate).  Data groups
; are otherwise not erased.  PB+26 total
; override must be 0 or 1280.
so_format:
        ld      a, (FSMPB + PB_DRV)
        or      a
        jp      nz, so_bad
        ld      hl, (FSMPB + PB_SIZE)
        ld      a, h
        or      l
        jr      z, so_fmt_go
        ld      de, 1280
        or      a
        sbc     hl, de
        jp      nz, so_bad
so_fmt_go:
        ; record 0: boot header
        ld      hl, DIRBUF
        ld      b, 0
        xor     a
so_fmt_z0:
        ld      (hl), a
        inc     hl
        djnz    so_fmt_z0
        ld      a, 01h
        ld      (DIRBUF), a
        ld      hl, so_fmt_name
        ld      de, DIRBUF + 1
        ld      bc, 16
        ldir
        ld      a, 020h
        ld      (DIRBUF + 17), a
        ld      de, 0
        ld      hl, DIRBUF
        call    so_wr
        ret     c
        ; record 14: group table
        ld      hl, DIRBUF
        ld      b, 0
        xor     a
so_fmt_z1:
        ld      (hl), a
        inc     hl
        djnz    so_fmt_z1
        ld      a, 01h
        ld      (DIRBUF), a
        ld      a, 08fh
        ld      (DIRBUF + 1), a
        ld      de, SOS_TABREC
        ld      hl, DIRBUF
        call    so_wr
        ret     c
        ; records 16..31: directory (FFh, then zeros)
        ld      a, 0ffh
        ld      (DIRBUF), a
        ld      a, 0
        ld      (DIRBUF + 1), a
        ld      de, SOS_DIRREC
        ld      hl, DIRBUF
        call    so_wr
        ret     c
        ld      hl, DIRBUF
        ld      b, 0
        xor     a
so_fmt_z2:
        ld      (hl), a
        inc     hl
        djnz    so_fmt_z2
        ld      de, SOS_DIRREC + 1
        ld      b, 15
so_fmt_dir:
        push    bc
        push    de
        ld      hl, DIRBUF
        call    so_wr
        pop     de
        pop     bc
        ret     c
        inc     de
        djnz    so_fmt_dir
        ; record 32: clear any TOSD descriptor
        ld      de, 32
        ld      hl, DIRBUF
        jp      so_wr
so_fmt_name:
        db      "TAPEOS       Sys"
; so_rebuild: validate every live entry's chain
; (no loops, no double allocation, capacity
; covers the recorded size) and report free
; blocks (256 B units) in PB+32.  Nothing is
; derived on this format, so this is a
; consistency check; no writes.
so_rebuild:
        call    so_open
        ret     c
        call    so_bm_clear
        xor     a
        ld      (so_gidx), a
so_rb_lp:
        ld      a, (so_gidx)
        cp      128
        jr      nc, so_rb_done
        call    so_entry_at
        ret     c
        ld      a, (hl)
        cp      0ffh
        jr      z, so_rb_done
        or      a
        jr      z, so_rb_nx
        ld      de, RAWENT
        ld      bc, 32
        ldir
        call    so_classify
        jr      c, so_rb_dir
        call    so_ent_start
        ret     c
        call    so_rb_chain
        ret     c
        ; capacity vs recorded size (Bin/Bas)
        ld      a, (so_type)
        cp      2
        jr      z, so_rb_nx
        ld      hl, (so_chainsecs)
        ld      a, h
        or      a
        jr      nz, so_rb_nx
        ld      h, l
        ld      l, 0
        ld      de, (RAWENT + 18)
        or      a
        sbc     hl, de
        ret     c
        jr      so_rb_nx
so_rb_dir:
        call    so_ent_start
        jr      c, so_rb_nx             ; no chain: fine
        call    so_rb_chain
        ret     c
so_rb_nx:
        ld      a, (so_gidx)
        inc     a
        ld      (so_gidx), a
        jr      so_rb_lp
so_rb_done:
        call    so_free_groups
        ld      l, a
        ld      h, 0
        call    so_shl4
        ld      (FSMPB + PB_MTIME), hl
        ld      hl, 0
        ld      (FSMPB + PB_MTIME + 2), hl
        or      a
        ret
; so_rb_chain: a = start group; walk marking the
; visited bitmap (double allocation / loop =
; carry), (so_chainsecs) = used sectors.
so_rb_chain:
        ld      (so_grp), a
        ld      hl, 0
        ld      (so_chainsecs), hl
so_rbc_lp:
        ld      a, (so_grp)
        call    so_bm_test_set
        ret     c
        ld      a, (so_grp)
        call    so_gget
        or      a
        jp      z, so_bad
        cp      080h
        jr      nc, so_rbc_end
        ld      (so_nextgrp), a
        ld      hl, (so_chainsecs)
        ld      de, 16
        add     hl, de
        ld      (so_chainsecs), hl
        ld      a, (so_nextgrp)
        ld      (so_grp), a
        jr      so_rbc_lp
so_rbc_end:
        sub     07fh
        ld      e, a
        ld      d, 0
        ld      hl, (so_chainsecs)
        add     hl, de
        ld      (so_chainsecs), hl
        or      a
        ret

        ENDIF

        IF      NOT DEFINED SOS_UTL
; --- compat entries ---
; so_locate: PB name -> RAWENT + entry info, with
; the compat fallback: a 10-character dotless
; token that misses is matched against each
; entry's truncated concatenation (first wins).
so_locate:
        call    so_open
        ret     c
        call    so_map
        ret     c
        call    so_find_raw
        jr      nc, so_lo_info
        ; fallback only for a full 10-char token
        ld      a, (so_n)
        cp      10
        jp      nz, so_bad
        ld      a, (so_hasdot)
        or      a
        jp      nz, so_bad
        xor     a
        ld      (so_gidx), a
so_lo_lp:
        ld      a, (so_gidx)
        cp      128
        jp      nc, so_bad
        call    so_entry_at
        ret     c
        ld      a, (hl)
        cp      0ffh
        jp      z, so_bad
        or      a
        jr      z, so_lo_nx
        push    hl
        call    so_concat10             ; -> so_candname
        pop     hl
        ; compare with the PB token (10 chars)
        ld      de, FSMPB + PB_NAME
        ld      hl, so_candname
        ld      b, 10
so_lo_cmp:
        ld      a, (de)
        call    so_upcase
        ld      c, a
        ld      a, (hl)
        call    so_upcase
        cp      c
        jr      nz, so_lo_nx
        inc     hl
        inc     de
        djnz    so_lo_cmp
        call    so_entry_at
        ret     c
        ld      de, RAWENT
        ld      bc, 32
        ldir
        jr      so_lo_info
so_lo_nx:
        ld      a, (so_gidx)
        inc     a
        ld      (so_gidx), a
        jr      so_lo_lp
so_lo_info:
        jp      so_entry_info
; so_concat10: hl = entry -> so_candname = the
; 10-character concatenation (name trimmed +
; extension trimmed, space padded).
so_concat10:
        ld      (so_entp), hl
        ld      hl, so_candname
        ld      b, 10
        ld      a, ' '
        call    so_fill
        ld      hl, (so_entp)
        inc     hl                      ; name field
        ld      de, so_candname
        ld      a, 10
        ld      (so_left), a
        ld      b, 13
        call    so_cc_cp
        ld      hl, (so_entp)
        ld      de, 14
        add     hl, de                  ; extension field
        ld      a, 10
        ld      c, a
        ld      a, (so_left)
        ld      b, a
        ld      a, c
        sub     b
        ld      e, a
        ld      d, 0
        push    hl
        ld      hl, so_candname
        add     hl, de
        ex      de, hl
        pop     hl
        ld      b, 3
        ; fall through
so_cc_cp:
        ld      a, (so_left)
        or      a
        ret     z
        ld      a, (hl)
        cp      ' '
        ret     z
        ld      (de), a
        inc     hl
        inc     de
        ld      a, (so_left)
        dec     a
        ld      (so_left), a
        djnz    so_cc_cp
        ret
; so_cfind: synthetic 16 B entry at DIRBUF+16
; (name 10 concatenated / start / size / load).
so_cfind:
        call    so_locate
        ret     c
        call    so_fill_pb
        ld      hl, DIRBUF + 16
        ld      b, 16
        xor     a
        call    so_fill
        ld      hl, DIRBUF + 16
        ld      b, 10
        ld      a, ' '
        call    so_fill
        ld      hl, RAWENT
        call    so_concat10
        ld      hl, so_candname
        ld      de, DIRBUF + 16
        ld      bc, 10
        ldir
        ld      hl, (FSMPB + PB_START)
        ld      (DIRBUF + 26), hl
        ld      hl, (so_fsize)
        ld      (DIRBUF + 28), hl
        ld      hl, (RAWENT + 20)
        ld      (DIRBUF + 30), hl
        ld      hl, DIRBUF + 16
        or      a
        ret
; so_cwrite: PB+36 source, PB+26 size, PB+30 load
; (recorded).  Alloc + sector writes + commit.
so_cwrite:
        ld      hl, (FSMPB + PB_SIZE)
        ld      (so_req), hl
        ld      hl, (FSMPB + PB_PTR)
        ld      (so_ptr), hl
        xor     a
        ld      (FSMPB + PB_FLAG), a
        call    so_alloc
        ret     c
        ld      hl, (so_req)
        ld      a, l
        or      a
        ld      b, h
        jr      z, so_cw_go
        inc     b
so_cw_go:
        ld      a, b
        ld      (so_secs), a
        ld      hl, (FSMPB + PB_START)
        ld      (so_rec), hl
so_cw_lp:
        ld      a, (so_secs)
        or      a
        jr      z, so_cw_commit
        dec     a
        ld      (so_secs), a
        ld      de, (so_rec)
        ld      hl, (so_ptr)
        call    so_wr
        ret     c
        ld      hl, (so_rec)
        inc     hl
        ld      (so_rec), hl
        ld      hl, (so_ptr)
        ld      de, 256
        add     hl, de
        ld      (so_ptr), hl
        jr      so_cw_lp
so_cw_commit:
        ld      hl, (so_req)
        ld      (FSMPB + PB_SIZE), hl
        ld      hl, 0
        ld      (FSMPB + PB_SIZE + 2), hl
        jp      so_commit
; so_cload: load the PB file following its chain
; to the entry load address (or PB+30 when flag
; bit3).  Exactly size bytes.
so_cload:
        ld      hl, (FSMPB + PB_LOAD)
        ld      (so_ovr), hl
        ld      a, (FSMPB + PB_FLAG)
        ld      (so_flag), a
        call    so_locate
        ret     c
        ld      a, (so_attr)
        and     1
        jp      nz, so_bad              ; directory
        ld      hl, (RAWENT + 20)
        ld      a, (so_flag)
        and     8
        jr      z, so_cl_dst
        ld      hl, (so_ovr)
so_cl_dst:
        ld      (so_ptr), hl
        ld      (FSMPB + PB_LOAD), hl
        ld      a, (so_startgrp)
        ld      l, a
        ld      h, 0
        call    so_shl4
        ld      (FSMPB + PB_START), hl
        ld      hl, 0
        ld      (FSMPB + PB_START + 2), hl
        ld      hl, (so_fsize)
        ld      (FSMPB + PB_SIZE), hl
        ld      hl, 0
        ld      (FSMPB + PB_SIZE + 2), hl
        ld      hl, (so_fsize)
        ld      (so_rem), hl
        ld      a, (so_startgrp)
        ld      (so_grp), a
        xor     a
        ld      (so_secin), a
        ld      a, (so_grp)
        call    so_gsec_of
so_cl_lp:
        ld      hl, (so_rem)
        ld      a, h
        or      l
        ret     z
        call    so_cur_rec
        ld      hl, (so_rem)
        ld      a, h
        or      a
        jr      z, so_cl_piece
        ld      hl, (so_ptr)
        call    C_DREAD                 ; de = record
        ret     c
        ld      hl, (so_ptr)
        ld      de, 256
        add     hl, de
        ld      (so_ptr), hl
        ld      hl, (so_rem)
        ld      de, 256
        or      a
        sbc     hl, de
        ld      (so_rem), hl
        jr      so_cl_adv
so_cl_piece:
        call    so_rd_dir
        ret     c
        ld      a, (so_rem)
        ld      c, a
        ld      b, 0
        ld      hl, DIRBUF
        ld      de, (so_ptr)
        ldir
        ld      (so_ptr), de
        ld      hl, 0
        ld      (so_rem), hl
        or      a
        ret
so_cl_adv:
        ld      hl, (so_rem)
        ld      a, h
        or      l
        ret     z
        ld      a, (so_secin)
        inc     a
        ld      (so_secin), a
        ld      hl, so_gsec
        cp      (hl)
        jr      c, so_cl_lp
        ld      a, (so_grp)
        call    so_gget
        cp      080h
        jp      nc, so_bad              ; chain short
        or      a
        jp      z, so_bad
        ld      (so_grp), a
        xor     a
        ld      (so_secin), a
        ld      a, (so_grp)
        call    so_gget
        cp      080h
        jr      nc, so_cl_end2
        ld      a, 16
        ld      (so_gsec), a
        jp      so_cl_lp
so_cl_end2:
        sub     07fh
        ld      (so_gsec), a
        jp      so_cl_lp

        ENDIF

; --- variables (IDXBUF+160.. scratch; the
; group table cache is only 80 B and so_open /
; so_save_table copy just those, so this area
; survives table I/O within a call) ---
so_mname        equ     FSMSCR + 64
so_oldname      equ     FSMSCR + 80
so_candname     equ     FSMSCR + 96
so_err          equ     0e7a0h
so_didx         equ     0e7a1h
so_slot         equ     0e7a2h
so_csdidx       equ     0e7a3h
so_csslot       equ     0e7a4h
so_src          equ     0e7a5h
so_n            equ     0e7a7h
so_dot          equ     0e7a8h
so_hasdot       equ     0e7a9h
so_namn         equ     0e7aah
so_extn         equ     0e7abh
so_esec         equ     0e7ach
so_eoff         equ     0e7aeh
so_oldesec      equ     0e7afh
so_oldeoff      equ     0e7b1h
so_type         equ     0e7b2h
so_attr         equ     0e7b3h
so_startgrp     equ     0e7b4h
so_fsize        equ     0e7b5h
so_chainsecs    equ     0e7b7h
so_grp          equ     0e7b9h
so_nextgrp      equ     0e7bah
so_secs         equ     0e7bbh
so_pos          equ     0e7bdh
so_steps        equ     0e7bfh
so_gsec         equ     0e7c0h
so_secin        equ     0e7c1h
so_i            equ     0e7c2h
so_yy           equ     0e7c3h
so_mo           equ     0e7c4h
so_dd           equ     0e7c5h
so_hh           equ     0e7c6h
so_mm           equ     0e7c7h
so_rtbuf        equ     0e7c8h
so_date5        equ     0e7ceh
so_slots        equ     0e7d3h
so_exists       equ     0e7d4h
so_req          equ     0e7d5h
so_need         equ     0e7d7h
so_count        equ     0e7d8h
so_usedgrp      equ     0e7d9h
so_usedsec      equ     0e7dah
so_blk          equ     0e7dbh
so_runstart     equ     0e7dch
so_runlen       equ     0e7ddh
so_bestlen      equ     0e7deh
so_beststart    equ     0e7dfh
so_load         equ     0e7e0h
so_grpidx       equ     0e7e2h
so_rec          equ     0e7e3h
so_skip         equ     0e7e5h
so_cap          equ     0e7e7h
so_buf          equ     0e7e9h
so_out          equ     0e7ebh
so_seen         equ     0e7edh
so_startidx     equ     0e7efh
so_gidx         equ     0e7f1h
so_iidx         equ     0e7f2h
so_lastrec      equ     0e7f3h
so_trail        equ     0e7f4h
so_left         equ     0e7f5h
so_ptr          equ     0e7f6h
so_rem          equ     0e7f8h
so_ovr          equ     0e7fah
so_flag         equ     0e7fch
so_entp         equ     0e7fdh
