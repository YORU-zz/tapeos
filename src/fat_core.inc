; fat_core.inc - shared body of FATMOD (main) and
; FATUTL (utility: FORMAT/ENUM/RENAME/REBUILD), the
; DOS-FAT16 foreign-format FSMOD modules (spec 3.7.3
; format ID 3 / 3.8 TOSFAT16).  See fatmod.z80 for the
; format definition and the entry contract.  The split
; mirrors FS2MOD/FS2UTL: the whole driver does not fit
; the 3,968 B seat, so the utility entries live in a
; second module sharing this core (FAT_UTL defined).
ft_bad:
        scf
        ret

; --- physical layer: de = record, hl = buffer (FD) ---
ft_rd:
        jp      C_DREAD
ft_wr:
        jp      C_DWRITE
ft_rd_dir:
        ld      hl, DIRBUF
        jp      C_DREAD
ft_wr_dir:
        ld      hl, DIRBUF
        jp      C_DWRITE
; ft_flush: FD flush assist (fmtprog flush0): the FAT
; and root directory live on track 0, whose pending
; writes the emulator core drops when track 0 is read
; back; reading a high record first makes the
; write-back happen safely.  Call after every batch of
; low-record writes, before reading them again.
; Clobbers IDXBUF (FAT cache invalidated).
ft_flush:
        ld      a, 0ffh
        ld      (ft_fatsec + 1), a
        ld      de, 1000
        ld      hl, IDXBUF
        call    C_DREAD
        or      a
        ret

; --- BPB parse / claim ---
; ft_open: drive must be FD; record 0 must carry a sane
; BPB and the EBPB type "FAT16   ".  Fills the g_*
; geometry.  Carry = not claimed; (ft_broken) = 1 when
; the type string matched but the geometry is unusable
; (probe reports mine-but-broken), else 0.
ft_open:
        xor     a
        ld      (ft_broken), a
        ld      (ft_fatsec), a
        dec     a
        ld      (ft_fatsec + 1), a      ; cache invalid
        ld      a, (FSMPB + PB_DRV)
        or      a
        jp      nz, ft_bad
        ld      de, 0
        call    ft_rd_dir
        ret     c
        ld      a, (DIRBUF)
        cp      0ebh
        jr      z, ft_op_jmp
        cp      0e9h
        jp      nz, ft_bad
ft_op_jmp:
        ; EBPB signature + type string decide the claim
        ld      a, (DIRBUF + 38)
        cp      29h
        jp      nz, ft_bad
        ld      hl, DIRBUF + 54
        ld      de, ft_typestr
        ld      b, 8
ft_op_typ:
        ld      a, (de)
        cp      (hl)
        jp      nz, ft_bad
        inc     hl
        inc     de
        djnz    ft_op_typ
        ld      a, 1
        ld      (ft_broken), a          ; mine from here
        ld      hl, (DIRBUF + 11)       ; bytes/sector
        ld      de, 256
        or      a
        sbc     hl, de
        jp      nz, ft_bad
        ld      a, (DIRBUF + 13)        ; sectors/cluster
        cp      1
        jr      z, ft_op_spc
        cp      2
        jr      z, ft_op_spc
        cp      4
        jr      z, ft_op_spc
        cp      8
        jp      nz, ft_bad
ft_op_spc:
        ld      (g_spc), a
        ld      hl, (DIRBUF + 14)       ; reserved
        ld      a, h
        or      l
        jp      z, ft_bad
        ld      (g_res), hl
        ld      a, (DIRBUF + 16)        ; FATs
        or      a
        jp      z, ft_bad
        cp      5
        jp      nc, ft_bad
        ld      (g_nfats), a
        ld      hl, (DIRBUF + 17)        ; root entries
        ld      a, h
        or      l
        jp      z, ft_bad
        ld      (g_rootent), hl
        ld      hl, (DIRBUF + 19)       ; total 16
        ld      a, h
        or      l
        jr      nz, ft_op_tot
        ld      hl, (DIRBUF + 32)       ; total 32 (low)
        ld      a, (DIRBUF + 34)
        or      a
        jp      nz, ft_bad
        ld      a, (DIRBUF + 35)
        or      a
        jp      nz, ft_bad
        ld      a, h
        or      l
        jp      z, ft_bad
ft_op_tot:
        ld      (g_total), hl
        ld      de, 2465
        or      a
        sbc     hl, de
        jp      nc, ft_bad              ; beyond the medium
        ld      a, (DIRBUF + 21)        ; media
        cp      0f0h
        jp      c, ft_bad
        ld      (g_media), a
        ld      hl, (DIRBUF + 22)       ; FAT size
        ld      a, h
        or      l
        jp      z, ft_bad               ; FAT32: no
        ld      (g_fatsz), hl
        ; rootsec = res + nfats * fatsz
        ld      hl, (g_res)
        ld      a, (g_nfats)
        ld      b, a
        ld      de, (g_fatsz)
ft_op_mul:
        add     hl, de
        djnz    ft_op_mul
        ld      (g_rootsec), hl
        ; rootsecs = rootent / 8 (32 B entries, 256 B sec)
        ld      hl, (g_rootent)
        ld      a, l
        and     7
        jp      nz, ft_bad              ; not sector-exact
        srl     h
        rr      l
        srl     h
        rr      l
        srl     h
        rr      l
        ld      (g_rootsecs), hl
        ld      de, (g_rootsec)
        add     hl, de
        ld      (g_datasec), hl
        ld      de, (g_total)
        ex      de, hl
        or      a
        sbc     hl, de                  ; total - datasec
        jp      c, ft_bad
        ld      a, h
        or      l
        jp      z, ft_bad
        ; nclust = (total - datasec) / spc
        ld      a, (g_spc)
ft_op_div:
        cp      1
        jr      z, ft_op_ncl
        srl     a
        srl     h
        rr      l
        jr      ft_op_div
ft_op_ncl:
        ld      a, h
        or      l
        jp      z, ft_bad
        ld      (g_nclust), hl
        ; FAT must hold nclust + 2 entries: fatsz*128
        ld      hl, (g_fatsz)
        add     hl, hl
        add     hl, hl
        add     hl, hl
        add     hl, hl
        add     hl, hl
        add     hl, hl
        add     hl, hl                  ; fatsz * 128
        ld      de, (g_nclust)
        inc     de
        inc     de
        or      a
        sbc     hl, de
        jp      c, ft_bad
        ; FAT[0] low byte = media, FAT[1] = EOC-ish
        ld      hl, 0
        call    ft_fat_get
        ret     c
        ld      a, l
        ld      c, a
        ld      a, (g_media)
        cp      c
        jp      nz, ft_bad
        ld      hl, 1
        call    ft_fat_get
        ret     c
        ld      a, h
        cp      0ffh
        jp      nz, ft_bad
        or      a
        ret
ft_typestr:
        db      "FAT16   "

; ft_probe: claim.  PB+22 = data start record,
; PB+26 = total records.  Not mine: carry, A = 0;
; mine but broken: carry, A = 1.
ft_probe:
        call    ft_open
        jr      c, ft_pr_no
        ld      hl, (g_datasec)
        ld      (FSMPB + PB_START), hl
        ld      hl, 0
        ld      (FSMPB + PB_START + 2), hl
        ld      hl, (g_total)
        ld      (FSMPB + PB_SIZE), hl
        ld      hl, 0
        ld      (FSMPB + PB_SIZE + 2), hl
        or      a
        ret
ft_pr_no:
        ld      a, (ft_broken)
        scf
        ret

; --- FAT access (sector cache in IDXBUF) ---
; ft_fat_get: hl = cluster -> hl = FAT16 value.
; Carry = I/O error.
ft_fat_get:
        call    ft_fat_addr             ; hl = &entry
        ret     c
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ex      de, hl
        or      a
        ret
; ft_fat_addr: hl = cluster -> hl = &entry in IDXBUF,
; loading its FAT sector when not cached.  The entry
; never straddles a sector (256 is even).
ft_fat_addr:
        add     hl, hl                  ; byte offset
        ld      a, l
        ld      (ft_fatoff), a
        ld      l, h
        ld      h, 0                    ; sector index
        ld      de, (g_res)
        add     hl, de                  ; FAT #0 record
        ld      de, (ft_fatsec)
        or      a
        sbc     hl, de
        jr      z, ft_fa_hit
        add     hl, de
        ld      (ft_fatsec), hl
        ex      de, hl
        ld      hl, IDXBUF
        call    ft_rd
        ret     c
ft_fa_hit:
        ld      a, (ft_fatoff)
        ld      l, a
        ld      h, 0
        ld      de, IDXBUF
        add     hl, de
        or      a
        ret
; ft_fat_set: hl = cluster, de = value.  Writes the
; sector back to every FAT copy.  Carry = I/O error.
ft_fat_set:
        ld      (ft_fatval), de
        call    ft_fat_addr
        ret     c
        ld      de, (ft_fatval)
        ld      (hl), e
        inc     hl
        ld      (hl), d
        ld      hl, (ft_fatsec)
        ld      de, (g_res)
        or      a
        sbc     hl, de
        ld      (ft_fatidx), hl         ; index in one FAT
        ld      a, (g_nfats)
        ld      (ft_i), a
        ld      hl, (g_res)
        ld      (ft_rec), hl
ft_fs_lp:
        ld      hl, (ft_rec)
        ld      de, (ft_fatidx)
        add     hl, de
        ex      de, hl
        ld      hl, IDXBUF
        call    ft_wr
        ret     c
        ld      hl, (ft_rec)
        ld      de, (g_fatsz)
        add     hl, de
        ld      (ft_rec), hl
        ld      a, (ft_i)
        dec     a
        ld      (ft_i), a
        jr      nz, ft_fs_lp
        or      a
        ret
; ft_free_chain: hl = first cluster; zero the chain.
; Stops at EOC / out-of-range (broken chain: the rest
; is left, never followed into the wild).
ft_free_chain:
        ld      (ft_clus), hl
ft_fc_lp:
        ld      hl, (ft_clus)
        call    ft_clus_ok
        jr      c, ft_fc_done           ; EOC: done
        call    ft_fat_get
        ret     c
        ld      (ft_next), hl
        ld      hl, (ft_clus)
        ld      de, 0
        call    ft_fat_set
        ret     c
        ld      hl, (ft_next)
        ld      (ft_clus), hl
        jr      ft_fc_lp
ft_fc_done:
        or      a
        ret
; ft_clus_ok: hl = cluster; carry = not a data cluster
; (0, 1, EOC >= 0FFF8h, or past the volume).
ft_clus_ok:
        push    hl
        ld      a, h
        or      l
        jr      z, ft_co_bad
        dec     hl
        ld      a, h
        or      l
        jr      z, ft_co_bad            ; cluster 1
        inc     hl
        ld      de, 0fff8h
        or      a
        sbc     hl, de
        jr      nc, ft_co_bad
        add     hl, de
        ld      de, (g_nclust)
        inc     de                      ; max cluster + 1
        or      a
        sbc     hl, de
        jr      nc, ft_co_bad
        pop     hl
        or      a
        ret
ft_co_bad:
        pop     hl
        scf
        ret
; ft_clus_rec: hl = cluster -> hl = first record.
ft_clus_rec:
        dec     hl
        dec     hl
        ld      a, (g_spc)
ft_cr_lp:
        cp      1
        jr      z, ft_cr_done
        srl     a
        add     hl, hl
        jr      ft_cr_lp
ft_cr_done:
        ld      de, (g_datasec)
        add     hl, de
        ret
; ft_count_free: -> (ft_free) free clusters.
ft_count_free:
        ld      hl, 0
        ld      (ft_free), hl
        ld      hl, 2
        ld      (ft_clus), hl
ft_cf_lp:
        ld      hl, (ft_clus)
        ld      de, (g_nclust)
        inc     de
        or      a
        sbc     hl, de
        jr      nc, ft_cf_done
        ld      hl, (ft_clus)
        call    ft_fat_get
        ret     c
        ld      a, h
        or      l
        jr      nz, ft_cf_nx
        ld      hl, (ft_free)
        inc     hl
        ld      (ft_free), hl
ft_cf_nx:
        ld      hl, (ft_clus)
        inc     hl
        ld      (ft_clus), hl
        jr      ft_cf_lp
ft_cf_done:
        or      a
        ret
; ft_free_rec: PB+32 = free 256 B units.
ft_free_rec:
        call    ft_count_free
        ret     c
        ld      hl, (ft_free)
        ld      a, (g_spc)
ft_fr_lp:
        cp      1
        jr      z, ft_fr_done
        srl     a
        add     hl, hl
        jr      ft_fr_lp
ft_fr_done:
        ld      (FSMPB + PB_MTIME), hl
        ld      hl, 0
        ld      (FSMPB + PB_MTIME + 2), hl
        or      a
        ret

; --- name mapping (spec 3.4, as CPMOD) ---
; ft_map: PB name (16 B) -> MNAME 11 B 8.3.
; "." / ".." map to their directory-entry forms.
; Carry = unmappable.
ft_map:
        ld      hl, FSMPB + PB_NAME
        jr      ft_map_hl
ft_map_hl:
        ld      (SYNENT + 30), hl
        ld      a, (hl)
        cp      '.'
        jr      nz, ft_mp_norm
        inc     hl
        ld      a, (hl)
        cp      ' '
        jr      z, ft_mp_dot1
        or      a
        jr      z, ft_mp_dot1
        cp      '.'
        jr      nz, ft_mp_norm0
        inc     hl
        ld      a, (hl)
        cp      ' '
        jr      z, ft_mp_dot2
        or      a
        jr      nz, ft_mp_norm0
ft_mp_dot2:
        ld      hl, ft_dotdot
        jr      ft_mp_dotcp
ft_mp_dot1:
        ld      hl, ft_dot
ft_mp_dotcp:
        ld      de, MNAME
        ld      bc, 11
        ldir
        or      a
        ret
ft_dot:
        db      ".          "
ft_dotdot:
        db      "..         "
ft_mp_norm0:
        ld      hl, (SYNENT + 30)
ft_mp_norm:
        ld      b, 16
        ld      c, 0
ft_mp_len:
        ld      a, (hl)
        cp      ' '
        jr      z, ft_mp_lenok
        or      a
        jr      z, ft_mp_lenok
        inc     hl
        inc     c
        djnz    ft_mp_len
ft_mp_lenok:
        ld      a, c
        ld      (ft_n), a
        or      a
        jp      z, ft_bad
        ld      hl, (SYNENT + 30)
        ld      b, c
        ld      d, 0
        xor     a
        ld      (ft_dotpos), a
        ld      (ft_hasdot), a
ft_mp_dot:
        ld      a, (hl)
        cp      '.'
        jr      z, ft_mp_dotf
        inc     hl
        inc     d
        djnz    ft_mp_dot
        jr      ft_mp_pos
ft_mp_dotf:
        ld      a, 1
        ld      (ft_hasdot), a
        ld      a, d
        ld      (ft_dotpos), a
        or      a
        jp      z, ft_bad
        cp      9
        jp      nc, ft_bad
        ld      a, (ft_n)
        sub     d
        dec     a
        jp      z, ft_bad
        cp      4
        jp      nc, ft_bad
        ld      (ft_extn), a
        ld      a, d
        ld      (ft_namn), a
        jr      ft_mp_split
ft_mp_pos:
        ld      a, (ft_n)
        cp      12
        jp      nc, ft_bad
        cp      9
        jr      c, ft_mp_pos1
        ld      a, 8
        ld      (ft_namn), a
        ld      a, (ft_n)
        sub     8
        ld      (ft_extn), a
        jr      ft_mp_split
ft_mp_pos1:
        ld      (ft_namn), a
        xor     a
        ld      (ft_extn), a
ft_mp_split:
        ld      hl, MNAME
        ld      b, 11
        ld      a, ' '
ft_mp_fill:
        ld      (hl), a
        inc     hl
        djnz    ft_mp_fill
        ld      hl, (SYNENT + 30)
        ld      de, MNAME
        ld      a, (ft_namn)
        ld      b, a
        call    ft_mp_cp
        ret     c
        ld      a, (ft_extn)
        or      a
        ret     z
        ld      b, a
        ld      a, (ft_hasdot)
        or      a
        jr      z, ft_mp_expos
        ld      a, (ft_dotpos)
        inc     a
        jr      ft_mp_exoff
ft_mp_expos:
        ld      a, (ft_namn)
ft_mp_exoff:
        ld      e, a
        ld      d, 0
        ld      hl, (SYNENT + 30)
        add     hl, de
        ld      de, MNAME + 8
        jr      ft_mp_cp
ft_mp_cp:
        ld      a, (hl)
        call    ft_upcase
        call    ft_legal
        ret     c
        ld      (de), a
        inc     hl
        inc     de
        djnz    ft_mp_cp
        or      a
        ret
ft_upcase:
        cp      'a'
        ret     c
        cp      'z' + 1
        ret     nc
        sub     20h
        ret
ft_legal:
        cp      21h
        jp      c, ft_bad
        cp      7fh
        jp      z, ft_bad
        push    hl
        push    bc
        ld      hl, ft_illegal
        ld      b, 14
ft_lg_lp:
        cp      (hl)
        jr      z, ft_lg_bad
        inc     hl
        djnz    ft_lg_lp
        pop     bc
        pop     hl
        or      a
        ret
ft_lg_bad:
        pop     bc
        pop     hl
        scf
        ret
ft_illegal:
        db      '"*+,./:;<=>?[]', 5ch
; --- directory iterator ---
; State: it_dir (0 root / first cluster), it_clus
; (current cluster), it_sec (sector in cluster, or
; root sector index), it_slot (0..7), it_rec (record
; in DIRBUF).  it_start loads the first sector;
; it_next returns hl = entry in DIRBUF (raw: 00h end
; marker and 0E5h deleted included), carry = chain
; end.  DIRBUF is the iterator's; FAT access uses
; IDXBUF and does not disturb it.
it_start:
        ld      (it_dir), hl
        ld      a, h
        or      l
        jr      z, it_st_root
        call    ft_clus_ok
        ret     c
        ld      hl, (it_dir)
        ld      (it_clus), hl
        xor     a
        ld      (it_sec), a
        call    it_load_clus
        ret     c
        jr      it_st_slot
it_st_root:
        xor     a
        ld      (it_sec), a
        ld      hl, (g_rootsec)
        ld      (it_rec), hl
        ex      de, hl
        call    ft_rd_dir
        ret     c
it_st_slot:
        xor     a
        ld      (it_slot), a
        or      a
        ret
it_load_clus:
        ld      hl, (it_clus)
        call    ft_clus_rec
        ld      a, (it_sec)
        ld      e, a
        ld      d, 0
        add     hl, de
        ld      (it_rec), hl
        ex      de, hl
        jp      ft_rd_dir
; it_entry: hl = entry ptr of the slot it_next last
; returned (it_slot - 1).
it_entry:
        ld      a, (it_slot)
        dec     a
        add     a, a
        add     a, a
        add     a, a
        add     a, a
        add     a, a
        ld      e, a
        ld      d, 0
        ld      hl, DIRBUF
        add     hl, de
        ret
it_next:
        ld      a, (it_slot)
        cp      8
        jr      nc, it_nx_sec
        inc     a
        ld      (it_slot), a
        dec     a
        add     a, a
        add     a, a
        add     a, a
        add     a, a
        add     a, a
        ld      e, a
        ld      d, 0
        ld      hl, DIRBUF
        add     hl, de
        or      a
        ret
it_nx_sec:
        ld      hl, (it_dir)
        ld      a, h
        or      l
        jr      z, it_nx_root
        ld      a, (it_sec)
        inc     a
        ld      c, a
        ld      a, (g_spc)
        cp      c
        jr      z, it_nx_clus
        jr      c, it_nx_clus
        ld      a, c
        ld      (it_sec), a
        call    it_load_clus
        ret     c
        ld      a, 1
        ld      (it_slot), a
        jp      it_entry
it_nx_clus:
        xor     a
        ld      (it_sec), a
        ld      hl, (it_clus)
        call    ft_fat_get
        ret     c
        ld      (it_clus), hl
        call    ft_clus_ok
        ret     c                       ; EOC: chain end
        call    it_load_clus
        ret     c
        ld      a, 1
        ld      (it_slot), a
        jp      it_entry
it_nx_root:
        ld      a, (it_sec)
        inc     a
        ld      (it_sec), a
        ld      e, a
        ld      d, 0
        ld      hl, (g_rootsecs)
        or      a
        sbc     hl, de
        jp      z, ft_bad               ; root exhausted
        jp      c, ft_bad
        ld      hl, (g_rootsec)
        add     hl, de
        ld      (it_rec), hl
        ex      de, hl
        call    ft_rd_dir
        ret     c
        ld      a, 1
        ld      (it_slot), a
        jp      it_entry
it_writeback:
        ld      de, (it_rec)
        jp      ft_wr_dir

; ft_scan: hl = directory, MNAME set.  Finds the entry
; (LFN/volume/deleted skipped, 00h stops): copies it
; to ENTCPY, saves (f_rec)/(f_slot).  Carry = absent.
ft_scan:
        call    it_start
        ret     c
ft_sc_lp:
        call    it_next
        ret     c
        ld      a, (hl)
        or      a
        jp      z, ft_bad               ; end marker
        cp      0e5h
        jr      z, ft_sc_lp
        push    hl
        ld      de, 11
        add     hl, de
        ld      a, (hl)                 ; attr
        pop     hl
        cp      0fh
        jr      z, ft_sc_lp             ; LFN
        and     08h
        jr      nz, ft_sc_lp            ; volume label
        push    hl
        ld      de, MNAME
        ld      b, 11
ft_sc_cmp:
        ld      a, (de)
        cp      (hl)
        jr      nz, ft_sc_no
        inc     hl
        inc     de
        djnz    ft_sc_cmp
        pop     hl
        ld      de, ENTCPY
        ld      bc, 32
        ldir
        ld      hl, (it_rec)
        ld      (f_rec), hl
        ld      a, (it_slot)
        dec     a
        ld      (f_slot), a
        or      a
        ret
ft_sc_no:
        pop     hl
        jr      ft_sc_lp
; ft_free_slot: hl = directory -> iterator positioned
; on a free (00h/0E5h) slot in DIRBUF.  Carry = full.
ft_free_slot:
        call    it_start
        ret     c
ft_fsl_lp:
        call    it_next
        ret     c
        ld      a, (hl)
        or      a
        ret     z
        cp      0e5h
        ret     z
        jr      ft_fsl_lp

; --- entry presentation ---
; ft_fill_pb: ENTCPY is a raw FAT entry -> PB fields
; and the SYNENT synthetic 32 B entry.  HL = SYNENT.
ft_fill_pb:
        ld      hl, (ENTCPY + 26)       ; first cluster
        ld      a, h
        or      l
        jr      z, ft_fp_zero
        call    ft_clus_rec
        jr      ft_fp_st
ft_fp_zero:
        ld      hl, (g_datasec)
ft_fp_st:
        ld      (FSMPB + PB_START), hl
        ld      hl, 0
        ld      (FSMPB + PB_START + 2), hl
        ld      hl, ENTCPY + 28
        ld      de, FSMPB + PB_SIZE
        ld      bc, 4
        ldir
        ld      hl, 4000h
        ld      (FSMPB + PB_LOAD), hl
        ld      hl, ENTCPY + 22
        ld      de, FSMPB + PB_MTIME
        ld      bc, 4
        ldir
        call    ft_attr_map
        ld      (FSMPB + PB_ATTR), a
        ; synthetic entry
        ld      hl, SYNENT
        ld      b, 16
        ld      a, ' '
ft_fp_sp:
        ld      (hl), a
        inc     hl
        djnz    ft_fp_sp
        ld      b, 16
        xor     a
ft_fp_z:
        ld      (hl), a
        inc     hl
        djnz    ft_fp_z
        call    ft_dotted
        call    ft_attr_map
        ld      (SYNENT + 16), a
        ld      hl, 4000h
        ld      (SYNENT + 18), hl
        ld      hl, (FSMPB + PB_START)
        ld      (SYNENT + 20), hl
        ld      hl, ENTCPY + 28
        ld      de, SYNENT + 24
        ld      bc, 4
        ldir
        ld      hl, ENTCPY + 22
        ld      de, SYNENT + 28
        ld      bc, 4
        ldir
        ld      hl, SYNENT
        or      a
        ret
; ft_attr_map: ENTCPY FAT attr -> FS2 attr in A
; (bit0 dir, bit1 RO, bit2 hidden).
ft_attr_map:
        ld      a, (ENTCPY + 11)
        ld      c, 0
        bit     4, a
        jr      z, ft_am_1
        set     0, c
ft_am_1:
        bit     0, a
        jr      z, ft_am_2
        set     1, c
ft_am_2:
        bit     1, a
        jr      z, ft_am_3
        set     2, c
ft_am_3:
        ld      a, c
        ret
; ft_dotted: ENTCPY name -> SYNENT name NAME.EXT.
ft_dotted:
        ld      hl, ENTCPY
        ld      de, SYNENT
        ld      b, 8
ft_dt_nm:
        ld      a, (hl)
        cp      ' '
        jr      z, ft_dt_ext
        ld      (de), a
        inc     hl
        inc     de
        djnz    ft_dt_nm
ft_dt_ext:
        ld      a, (ENTCPY + 8)
        cp      ' '
        ret     z
        ld      a, '.'
        ld      (de), a
        inc     de
        ld      hl, ENTCPY + 8
        ld      b, 3
ft_dt_ex:
        ld      a, (hl)
        cp      ' '
        ret     z
        ld      (de), a
        inc     hl
        inc     de
        djnz    ft_dt_ex
        ret
; ft_root_ent: synthetic ENTCPY for the root itself.
ft_root_ent:
        ld      hl, ENTCPY
        ld      b, 11
        ld      a, ' '
ft_re_sp:
        ld      (hl), a
        inc     hl
        djnz    ft_re_sp
        ld      b, 21
        xor     a
ft_re_z:
        ld      (hl), a
        inc     hl
        djnz    ft_re_z
        ld      a, '.'
        ld      (ENTCPY), a
        ld      a, 10h
        ld      (ENTCPY + 11), a
        ret

        IF      NOT DEFINED FAT_UTL
; ft_find: PB name + PB dir -> PB fields, HL = SYNENT.
ft_find:
        call    ft_open
        ret     c
        call    ft_map
        ret     c
        ld      hl, (FSMPB + PB_DIR)
        ld      a, h
        or      l
        jr      nz, ft_fi_scan
        ; root: "." and ".." are the root itself
        ld      a, (MNAME)
        cp      '.'
        jr      nz, ft_fi_scan
        ld      a, (MNAME + 1)
        cp      ' '
        jr      z, ft_fi_root
        cp      '.'
        jr      nz, ft_fi_scan
        ld      a, (MNAME + 2)
        cp      ' '
        jr      nz, ft_fi_scan
ft_fi_root:
        call    ft_root_ent
        jp      ft_fill_pb
ft_fi_scan:
        ld      hl, (FSMPB + PB_DIR)
        call    ft_scan
        ret     c
        jp      ft_fill_pb

        IF      NOT DEFINED FAT_UTL
        ENDIF
; --- alloc / commit ---
; ft_need_clus: PB size -> (ft_need) clusters.
; Carry = size beyond the medium.
ft_need_clus:
        ld      hl, (FSMPB + PB_SIZE + 2)
        ld      a, h
        or      a
        jp      nz, ft_bad
        ld      a, l
        cp      10
        jp      nc, ft_bad              ; > 2464 records
        ld      a, l
        add     a, a
        add     a, a
        add     a, a
        add     a, a
        add     a, a
        add     a, a
        add     a, a
        add     a, a
        ld      h, a                    ; hi * 256 records
        ld      a, (FSMPB + PB_SIZE + 1)
        ld      l, a
        ld      a, (FSMPB + PB_SIZE)
        or      a
        jr      z, ft_nc_recs
        inc     hl                      ; ceil to records
ft_nc_recs:
        ; clusters = ceil(records / spc)
        ld      a, (g_spc)
        dec     a
        ld      e, a
        ld      d, 0
        add     hl, de
        ld      a, (g_spc)
ft_nc_div:
        cp      1
        jr      z, ft_nc_done
        srl     a
        srl     h
        rr      l
        jr      ft_nc_div
ft_nc_done:
        ld      (ft_need), hl
        or      a
        ret
; ft_find_run: (ft_need) clusters -> (ft_runstart)
; first-fit contiguous free run.  Carry = none.
ft_find_run:
        ld      hl, (ft_need)
        ld      a, h
        or      l
        jr      nz, ft_run_go
        ld      hl, 0
        ld      (ft_runstart), hl
        or      a
        ret
ft_run_go:
        ld      hl, 2
        ld      (ft_clus), hl
ft_run_lp:
        ld      hl, (ft_clus)
        ld      (ft_runstart), hl
        ld      hl, 0
        ld      (ft_runlen), hl
ft_run_in:
        ld      hl, (ft_clus)
        ld      de, (g_nclust)
        inc     de
        or      a
        sbc     hl, de
        jp      nc, ft_bad              ; past the volume
        ld      hl, (ft_clus)
        call    ft_fat_get
        ret     c
        ld      a, h
        or      l
        jr      nz, ft_run_used
        ld      hl, (ft_runlen)
        inc     hl
        ld      (ft_runlen), hl
        ld      de, (ft_need)
        or      a
        sbc     hl, de
        jr      nc, ft_run_ok
        ld      hl, (ft_clus)
        inc     hl
        ld      (ft_clus), hl
        jr      ft_run_in
ft_run_used:
        ld      hl, (ft_clus)
        inc     hl
        ld      (ft_clus), hl
        jr      ft_run_lp
ft_run_ok:
        or      a
        ret
; ft_largest_run: -> (ft_runstart)/(ft_need) = largest
; free run.  Carry = none free.
ft_largest_run:
        ld      hl, 0
        ld      (ft_bestlen), hl
        ld      (ft_beststart), hl
        ld      hl, 2
        ld      (ft_clus), hl
ft_lr_lp:
        ld      hl, (ft_clus)
        ld      de, (g_nclust)
        inc     de
        or      a
        sbc     hl, de
        jr      nc, ft_lr_done
        ld      hl, (ft_clus)
        ld      (ft_runstart), hl
        ld      hl, 0
        ld      (ft_runlen), hl
ft_lr_in:
        ld      hl, (ft_clus)
        ld      de, (g_nclust)
        inc     de
        or      a
        sbc     hl, de
        jr      nc, ft_lr_cmp
        ld      hl, (ft_clus)
        call    ft_fat_get
        ret     c
        ld      a, h
        or      l
        jr      nz, ft_lr_cmp
        ld      hl, (ft_runlen)
        inc     hl
        ld      (ft_runlen), hl
        ld      hl, (ft_clus)
        inc     hl
        ld      (ft_clus), hl
        jr      ft_lr_in
ft_lr_cmp:
        ld      hl, (ft_runlen)
        ld      de, (ft_bestlen)
        or      a
        sbc     hl, de
        jr      c, ft_lr_nx
        jr      z, ft_lr_nx
        ld      hl, (ft_runlen)
        ld      (ft_bestlen), hl
        ld      hl, (ft_runstart)
        ld      (ft_beststart), hl
ft_lr_nx:
        ld      hl, (ft_clus)
        inc     hl
        ld      (ft_clus), hl
        jr      ft_lr_lp
ft_lr_done:
        ld      hl, (ft_bestlen)
        ld      a, h
        or      l
        jp      z, ft_bad
        ld      (ft_need), hl
        ld      hl, (ft_beststart)
        ld      (ft_runstart), hl
        or      a
        ret
; ft_alloc: PB name/dir/size (flag bit1 = reserve the
; largest run).  Pending state in PB+43: 'F', dir,
; start cluster, cluster count, name 11.  PB start =
; first data record of the run.
ft_alloc:
        call    ft_open
        ret     c
        call    ft_map
        ret     c
        ld      a, (MNAME)
        cp      '.'
        jr      nz, ft_al_go
        ld      a, (MNAME + 1)
        cp      ' '
        jp      z, ft_bad
        cp      '.'
        jr      nz, ft_al_go
        ld      a, (MNAME + 2)
        cp      ' '
        jp      z, ft_bad
ft_al_go:
        ; existing directory of this name: refuse
        ld      hl, (FSMPB + PB_DIR)
        call    ft_scan
        jr      c, ft_al_new
        ld      a, (ENTCPY + 11)
        and     10h
        jp      nz, ft_bad
        jr      ft_al_size
ft_al_new:
        ; a fresh entry needs a free slot
        ld      hl, (FSMPB + PB_DIR)
        call    ft_free_slot
        ret     c
ft_al_size:
        ld      a, (FSMPB + PB_FLAG)
        and     2
        jr      nz, ft_al_max
        call    ft_need_clus
        ret     c
        call    ft_find_run
        ret     c
        jr      ft_al_have
ft_al_max:
        call    ft_largest_run
        ret     c
        ; PB size = need * spc * 256 (32-bit)
        ld      hl, (ft_need)
        ld      a, (g_spc)
ft_al_mul:
        cp      1
        jr      z, ft_al_muld
        srl     a
        add     hl, hl
        jr      ft_al_mul
ft_al_muld:
        xor     a
        ld      (FSMPB + PB_SIZE), a
        ld      a, l
        ld      (FSMPB + PB_SIZE + 1), a
        ld      a, h
        ld      (FSMPB + PB_SIZE + 2), a
        xor     a
        ld      (FSMPB + PB_SIZE + 3), a
ft_al_have:
        ld      a, 'F'
        ld      (FSMPB + PB_STATE), a
        ld      hl, (FSMPB + PB_DIR)
        ld      (FSMPB + PB_STATE + 1), hl
        ld      hl, (ft_runstart)
        ld      (FSMPB + PB_STATE + 3), hl
        ld      hl, (ft_need)
        ld      (FSMPB + PB_STATE + 5), hl
        ld      hl, MNAME
        ld      de, FSMPB + PB_STATE + 7
        ld      bc, 11
        ldir
        ld      hl, (ft_runstart)
        ld      a, h
        or      l
        jr      z, ft_al_zero
        call    ft_clus_rec
        jr      ft_al_st
ft_al_zero:
        ld      hl, (g_datasec)
ft_al_st:
        ld      (FSMPB + PB_START), hl
        ld      hl, 0
        ld      (FSMPB + PB_START + 2), hl
        or      a
        ret
; ft_commit: PB size = exact bytes.  Write the new
; chain, replace/create the entry, free the old chain.
ft_commit:
        ld      a, (FSMPB + PB_STATE)
        cp      'F'
        jp      nz, ft_bad
        call    ft_open
        ret     c
        ; pending name/dir/run back to work vars
        ld      hl, FSMPB + PB_STATE + 7
        ld      de, MNAME
        ld      bc, 11
        ldir
        ld      hl, (FSMPB + PB_STATE + 1)
        ld      (ft_pdir), hl
        ld      hl, (FSMPB + PB_STATE + 3)
        ld      (ft_runstart), hl
        ld      hl, (FSMPB + PB_STATE + 5)
        ld      (ft_reserved), hl
        call    ft_need_clus            ; -> ft_need used
        ret     c
        ld      hl, (ft_need)
        ld      de, (ft_reserved)
        or      a
        sbc     hl, de
        jp      c, ft_cm_fit
        jr      z, ft_cm_fit
        jp      ft_bad                  ; size > reserved
ft_cm_fit:
        ; old entry (if any): save its first cluster
        ld      hl, 0
        ld      (ft_oldclus), hl
        ld      hl, (ft_pdir)
        call    ft_scan
        jr      c, ft_cm_chain
        ld      a, (ENTCPY + 11)
        and     10h
        jp      nz, ft_bad
        ld      hl, (ENTCPY + 26)
        ld      (ft_oldclus), hl
ft_cm_chain:
        ; write the new chain into the FAT
        ld      hl, (ft_need)
        ld      a, h
        or      l
        jr      z, ft_cm_entry
        ld      hl, (ft_runstart)
        ld      (ft_clus), hl
        ld      hl, (ft_need)
        ld      (ft_left), hl
ft_cm_ch_lp:
        ld      hl, (ft_left)
        dec     hl
        ld      (ft_left), hl
        ld      a, h
        or      l
        jr      z, ft_cm_eoc
        ld      hl, (ft_clus)
        inc     hl
        ex      de, hl
        jr      ft_cm_set
ft_cm_eoc:
        ld      de, 0ffffh
ft_cm_set:
        ld      hl, (ft_clus)
        call    ft_fat_set
        ret     c
        ld      hl, (ft_left)
        ld      a, h
        or      l
        jr      z, ft_cm_entry
        ld      hl, (ft_clus)
        inc     hl
        ld      (ft_clus), hl
        jr      ft_cm_ch_lp
ft_cm_entry:
        call    ft_flush
        ; slot: reuse the old one, else a free slot
        ld      hl, (ft_pdir)
        call    ft_scan
        jr      nc, ft_cm_have
        ld      hl, (ft_pdir)
        call    ft_free_slot
        ret     c
        call    it_entry
        jr      ft_cm_fill
ft_cm_have:
        ; reload the sector holding the old entry
        ld      de, (f_rec)
        ld      (it_rec), de
        call    ft_rd_dir
        ret     c
        ld      a, (f_slot)
        ld      (it_slot), a
        call    it_entry
ft_cm_fill:
        ld      (ft_entp), hl
        ld      b, 32
        xor     a
ft_cm_z:
        ld      (hl), a
        inc     hl
        djnz    ft_cm_z
        ld      hl, MNAME
        ld      de, (ft_entp)
        ld      bc, 11
        ldir
        ld      hl, (ft_entp)
        ld      de, 11
        add     hl, de
        ; attr: archive + PB RO/hidden
        ld      a, 20h
        ld      c, a
        ld      a, (FSMPB + PB_ATTR)
        bit     1, a
        jr      z, ft_cm_a1
        set     0, c
ft_cm_a1:
        bit     2, a
        jr      z, ft_cm_a2
        set     1, c
ft_cm_a2:
        ld      a, c
        ld      (hl), a
        call    ft_stamp                ; de = time, hl = date
        push    hl
        ld      hl, (ft_entp)
        ld      bc, 22
        add     hl, bc
        ld      (hl), e
        inc     hl
        ld      (hl), d
        inc     hl
        pop     de
        ld      (hl), e
        inc     hl
        ld      (hl), d
        ld      hl, (ft_entp)
        ld      de, 26
        add     hl, de
        ld      de, (ft_need)
        ld      a, d
        or      e
        jr      z, ft_cm_clus0
        ld      de, (ft_runstart)
        jr      ft_cm_clus
ft_cm_clus0:
        ld      de, 0
ft_cm_clus:
        ld      (hl), e
        inc     hl
        ld      (hl), d
        inc     hl
        ex      de, hl
        ld      hl, FSMPB + PB_SIZE
        ld      bc, 4
        ldir
        call    it_writeback
        ret     c
        call    ft_flush
        ; free the old chain (COW completion)
        ld      hl, (ft_oldclus)
        ld      a, h
        or      l
        jr      z, ft_cm_done
        call    ft_free_chain
        ret     c
ft_cm_done:
        call    ft_flush
        xor     a
        ld      (FSMPB + PB_STATE), a
        or      a
        ret
; ft_stamp: de = DOS time, hl = DOS date from the RTC;
; no clock -> time 0, date 1980-01-01 (0021h).
ft_stamp:
        ld      hl, RTBUF
        call    C_RTGET
        jr      c, ft_st_def
        ; date = ((yy + 20) << 9) | (month << 5) | day
        ld      a, (RTBUF)
        add     a, 20
        ld      b, 9
        call    ft_shl
        push    hl
        ld      a, (RTBUF + 1)
        ld      b, 5
        call    ft_shl
        pop     de
        add     hl, de
        ld      a, (RTBUF + 2)
        call    ft_add_a
        push    hl
        ; time = (hour << 11) | (minute << 5) | (sec >> 1)
        ld      a, (RTBUF + 3)
        ld      b, 11
        call    ft_shl
        push    hl
        ld      a, (RTBUF + 4)
        ld      b, 5
        call    ft_shl
        pop     de
        add     hl, de
        ld      a, (RTBUF + 5)
        srl     a
        call    ft_add_a
        ex      de, hl
        pop     hl
        ret
ft_st_def:
        ld      de, 0
        ld      hl, 21h
        ret
ft_shl:
        ld      l, a
        ld      h, 0
ft_shl_lp:
        add     hl, hl
        djnz    ft_shl_lp
        ret
ft_add_a:
        ld      e, a
        ld      d, 0
        add     hl, de
        ret

        ENDIF
        IF      NOT DEFINED FAT_UTL
; --- delete / mkdir / rmdir ---
ft_delete:
        call    ft_open
        ret     c
        call    ft_map
        ret     c
        ld      hl, (FSMPB + PB_DIR)
        call    ft_scan
        ret     c
        ld      a, (ENTCPY + 11)
        and     10h
        jp      nz, ft_bad              ; directory: rmdir
        ld      hl, (ENTCPY + 26)
        ld      (ft_oldclus), hl
        ld      de, (f_rec)
        call    ft_rd_dir
        ret     c
        ld      a, (f_slot)
        add     a, a
        add     a, a
        add     a, a
        add     a, a
        add     a, a
        ld      e, a
        ld      d, 0
        ld      hl, DIRBUF
        add     hl, de
        ld      (hl), 0e5h
        ld      de, (f_rec)
        call    ft_wr_dir
        ret     c
        call    ft_flush
        ld      hl, (ft_oldclus)
        ld      a, h
        or      l
        jr      z, ft_del_done
        call    ft_free_chain
        ret     c
ft_del_done:
        jp      ft_flush
ft_mkdir:
        call    ft_open
        ret     c
        call    ft_map
        ret     c
        ld      a, (MNAME)
        cp      '.'
        jp      z, ft_bad
        ld      hl, (FSMPB + PB_DIR)
        call    ft_scan
        jp      nc, ft_bad              ; already exists
        ld      hl, (FSMPB + PB_DIR)
        call    ft_free_slot
        ret     c                       ; parent full
        ; one free cluster
        ld      hl, 1
        ld      (ft_need), hl
        call    ft_find_run
        ret     c
        ld      hl, (ft_runstart)
        ld      (ft_newclus), hl
        ; zero the cluster, write "." and ".."
        call    ft_clus_rec
        ld      (ft_rec), hl
        ld      a, (g_spc)
        ld      (ft_i), a
        ld      hl, DIRBUF
        ld      b, 0
        xor     a
ft_mk_z:
        ld      (hl), a
        inc     hl
        djnz    ft_mk_z
ft_mk_zlp:
        ld      de, (ft_rec)
        call    ft_wr_dir
        ret     c
        ld      hl, (ft_rec)
        inc     hl
        ld      (ft_rec), hl
        ld      a, (ft_i)
        dec     a
        ld      (ft_i), a
        jr      nz, ft_mk_zlp
        ; dot entries in DIRBUF, first sector again
        call    ft_stamp
        ld      (ft_time), de
        ld      (ft_date), hl
        ld      hl, DIRBUF
        ld      de, ft_dot
        ex      de, hl
        ld      bc, 11
        ldir
        ld      hl, DIRBUF + 32
        ld      de, ft_dotdot
        ex      de, hl
        ld      bc, 11
        ldir
        ld      hl, DIRBUF + 11
        ld      (hl), 10h
        ld      hl, DIRBUF + 43
        ld      (hl), 10h
        ld      hl, (ft_time)
        ld      (DIRBUF + 22), hl
        ld      (DIRBUF + 54), hl
        ld      hl, (ft_date)
        ld      (DIRBUF + 24), hl
        ld      (DIRBUF + 56), hl
        ld      hl, (ft_newclus)
        ld      (DIRBUF + 26), hl
        ld      hl, (FSMPB + PB_DIR)
        ld      (DIRBUF + 58), hl       ; parent (0 = root)
        ld      hl, (ft_newclus)
        call    ft_clus_rec
        ex      de, hl
        call    ft_wr_dir
        ret     c
        ; mark the cluster EOC, then the parent entry
        ld      hl, (ft_newclus)
        ld      de, 0ffffh
        call    ft_fat_set
        ret     c
        call    ft_flush
        ld      hl, (FSMPB + PB_DIR)
        call    ft_free_slot
        ret     c
        call    it_entry
        ld      (ft_entp), hl
        ld      b, 32
        xor     a
ft_mk_ez:
        ld      (hl), a
        inc     hl
        djnz    ft_mk_ez
        ld      hl, MNAME
        ld      de, (ft_entp)
        ld      bc, 11
        ldir
        ld      hl, (ft_entp)
        ld      de, 11
        add     hl, de
        ld      (hl), 10h
        ld      hl, (ft_time)
        ld      de, (ft_entp)
        ld      bc, 22
        ex      de, hl
        add     hl, bc
        ld      (hl), e
        inc     hl
        ld      (hl), d
        inc     hl
        ld      de, (ft_date)
        ld      (hl), e
        inc     hl
        ld      (hl), d
        ld      hl, (ft_entp)
        ld      de, 26
        add     hl, de
        ld      de, (ft_newclus)
        ld      (hl), e
        inc     hl
        ld      (hl), d
        call    it_writeback
        ret     c
        jp      ft_flush
ft_rmdir:
        call    ft_open
        ret     c
        call    ft_map
        ret     c
        ld      a, (MNAME)
        cp      '.'
        jp      z, ft_bad
        ld      hl, (FSMPB + PB_DIR)
        call    ft_scan
        ret     c
        ld      a, (ENTCPY + 11)
        and     10h
        jp      z, ft_bad               ; not a directory
        ld      hl, (ENTCPY + 26)
        ld      (ft_oldclus), hl
        ; must be empty apart from "." / ".."
        ld      hl, (ft_oldclus)
        call    it_start
        ret     c
ft_rm_lp:
        call    it_next
        jr      c, ft_rm_empty
        ld      a, (hl)
        or      a
        jr      z, ft_rm_empty
        cp      0e5h
        jr      z, ft_rm_lp
        cp      '.'
        jp      nz, ft_bad              ; not empty
        inc     hl
        ld      a, (hl)
        cp      ' '
        jr      z, ft_rm_lp
        cp      '.'
        jp      nz, ft_bad
        inc     hl
        ld      a, (hl)
        cp      ' '
        jp      nz, ft_bad
        jr      ft_rm_lp
ft_rm_empty:
        ld      de, (f_rec)
        call    ft_rd_dir
        ret     c
        ld      a, (f_slot)
        add     a, a
        add     a, a
        add     a, a
        add     a, a
        add     a, a
        ld      e, a
        ld      d, 0
        ld      hl, DIRBUF
        add     hl, de
        ld      (hl), 0e5h
        ld      de, (f_rec)
        call    ft_wr_dir
        ret     c
        call    ft_flush
        ld      hl, (ft_oldclus)
        call    ft_free_chain
        ret     c
        jp      ft_flush

        ENDIF
        IF      DEFINED FAT_UTL
; --- rename ---
; PB name/dir old, PB+36 -> new name 16 B, PB+38 new
; parent.  New name must not exist; a directory moves
; only within its parent (FS2 rule).
ft_rename:
        call    ft_open
        ret     c
        call    ft_map
        ret     c
        ld      hl, MNAME
        ld      de, OLDNAME
        ld      bc, 11
        ldir
        ld      hl, (FSMPB + PB_DIR)
        call    ft_scan
        ret     c
        ; save the raw entry + location
        ld      hl, ENTCPY
        ld      de, SYNENT
        ld      bc, 32
        ldir
        ld      hl, (f_rec)
        ld      (ft_oldrec), hl
        ld      a, (f_slot)
        ld      (ft_oldslot), a
        ld      hl, (FSMPB + PB_PTR)
        call    ft_map_hl               ; new -> MNAME
        ret     c
        ld      a, (MNAME)
        cp      '.'
        jp      z, ft_bad
        ld      hl, (FSMPB + PB_DIR2)
        call    ft_scan
        jp      nc, ft_bad              ; new exists
        ; directory parent-crossing is refused
        ld      a, (SYNENT + 11)
        and     10h
        jr      z, ft_rn_go
        ld      hl, (FSMPB + PB_DIR)
        ld      de, (FSMPB + PB_DIR2)
        or      a
        sbc     hl, de
        jp      nz, ft_bad
ft_rn_go:
        ld      hl, (FSMPB + PB_DIR)
        ld      de, (FSMPB + PB_DIR2)
        or      a
        sbc     hl, de
        jr      nz, ft_rn_move
        ; same parent: rename in place
        ld      de, (ft_oldrec)
        call    ft_rd_dir
        ret     c
        ld      a, (ft_oldslot)
        add     a, a
        add     a, a
        add     a, a
        add     a, a
        add     a, a
        ld      e, a
        ld      d, 0
        ld      hl, DIRBUF
        add     hl, de
        ex      de, hl
        ld      hl, MNAME
        ld      bc, 11
        ldir
        ld      de, (ft_oldrec)
        call    ft_wr_dir
        ret     c
        jp      ft_flush
ft_rn_move:
        ; new entry in the new parent, then erase old
        ld      hl, (FSMPB + PB_DIR2)
        call    ft_free_slot
        ret     c
        call    it_entry
        ex      de, hl
        ld      hl, SYNENT
        ld      bc, 32
        ldir
        call    it_entry
        ex      de, hl
        ld      hl, MNAME
        ld      bc, 11
        ldir
        call    it_writeback
        ret     c
        call    ft_flush
        ld      de, (ft_oldrec)
        call    ft_rd_dir
        ret     c
        ld      a, (ft_oldslot)
        add     a, a
        add     a, a
        add     a, a
        add     a, a
        add     a, a
        ld      e, a
        ld      d, 0
        ld      hl, DIRBUF
        add     hl, de
        ld      (hl), 0e5h
        ld      de, (ft_oldrec)
        call    ft_wr_dir
        ret     c
        jp      ft_flush

; --- enum ---
; PB+18 dir, PB+36 buffer, PB+26 capacity, PB+22 start
; index.  Out: PB+26 returned, PB+22 next or 0FFFFh,
; PB+1 bit0 more, PB+32 free 256 B units.  LFN, volume
; labels and "." / ".." are excluded.
ft_enum:
        call    ft_open
        ret     c
        ld      hl, (FSMPB + PB_START)
        ld      (ft_skip), hl
        ld      (ft_startidx), hl
        ld      hl, (FSMPB + PB_SIZE)
        ld      (ft_cap), hl
        ld      hl, (FSMPB + PB_PTR)
        ld      (ft_buf), hl
        ld      hl, 0
        ld      (ft_out), hl
        ld      (ft_seen), hl
        ld      hl, (FSMPB + PB_DIR)
        call    it_start
        ret     c
ft_en_lp:
        call    it_next
        jr      c, ft_en_done
        ld      a, (hl)
        or      a
        jr      z, ft_en_done
        cp      0e5h
        jr      z, ft_en_lp
        push    hl
        ld      de, 11
        add     hl, de
        ld      a, (hl)
        pop     hl
        cp      0fh
        jr      z, ft_en_lp
        and     08h
        jr      nz, ft_en_lp
        ld      a, (hl)
        cp      '.'
        jr      nz, ft_en_elig
        push    hl
        inc     hl
        ld      a, (hl)
        cp      ' '
        jr      z, ft_en_dot
        cp      '.'
        jr      nz, ft_en_nodot
        inc     hl
        ld      a, (hl)
        cp      ' '
        jr      nz, ft_en_nodot
ft_en_dot:
        pop     hl
        jr      ft_en_lp
ft_en_nodot:
        pop     hl
ft_en_elig:
        ld      hl, (ft_skip)
        ld      a, h
        or      l
        jr      z, ft_en_take
        dec     hl
        ld      (ft_skip), hl
        jr      ft_en_count
ft_en_take:
        ld      hl, (ft_out)
        ld      de, (ft_cap)
        or      a
        sbc     hl, de
        jr      nc, ft_en_count
        call    it_entry
        ld      de, ENTCPY
        ld      bc, 32
        ldir
        call    ft_fill_pb              ; SYNENT ready
        ld      hl, SYNENT
        ld      de, (ft_buf)
        ld      bc, 32
        ldir
        ld      (ft_buf), de
        ld      hl, (ft_out)
        inc     hl
        ld      (ft_out), hl
ft_en_count:
        ld      hl, (ft_seen)
        inc     hl
        ld      (ft_seen), hl
        jr      ft_en_lp
ft_en_done:
        ld      hl, (ft_out)
        ld      (FSMPB + PB_SIZE), hl
        ld      hl, 0
        ld      (FSMPB + PB_SIZE + 2), hl
        ld      (FSMPB + PB_START + 2), hl
        xor     a
        ld      (FSMPB + PB_FLAG), a
        ld      hl, (ft_seen)
        ld      de, (ft_out)
        or      a
        sbc     hl, de
        jr      z, ft_en_end
        ld      hl, (ft_out)
        ld      de, (ft_cap)
        or      a
        sbc     hl, de
        jr      c, ft_en_end
        ld      a, 1
        ld      (FSMPB + PB_FLAG), a
        ld      hl, (ft_startidx)
        ld      de, (ft_out)
        add     hl, de
        ld      (FSMPB + PB_START), hl
        jr      ft_en_free
ft_en_end:
        ld      hl, 0ffffh
        ld      (FSMPB + PB_START), hl
ft_en_free:
        jp      ft_free_rec

        ENDIF
        IF      NOT DEFINED FAT_UTL
; --- path ---
; PB+36 -> path string, PB+18 cwd cluster in.  Out:
; PB name/parent/flag (bit0 exists, bit1 directory,
; bit2 trailing slash) and start/size/load/attr/mtime
; when present.  Carry with A=0 absent, A=1 error.
ft_path:
        call    ft_open
        jp      c, ft_pa_err
        ld      hl, (FSMPB + PB_DIR)
        ld      (ft_cur), hl
        ld      hl, (FSMPB + PB_PTR)
        ld      (ft_src), hl
        ; optional FD0: prefix (RD0: is an error here)
        ld      a, (hl)
        call    ft_upcase
        cp      'F'
        jr      z, ft_pa_pfx
        cp      'R'
        jr      nz, ft_pa_body
        inc     hl
        ld      a, (hl)
        call    ft_upcase
        cp      'D'
        jr      nz, ft_pa_body0
        jp      ft_pa_err               ; RD0: not this drive
ft_pa_pfx:
        inc     hl
        ld      a, (hl)
        call    ft_upcase
        cp      'D'
        jr      nz, ft_pa_body0
        inc     hl
        ld      a, (hl)
        cp      '0'
        jr      nz, ft_pa_body0
        inc     hl
        ld      a, (hl)
        cp      ':'
        jr      nz, ft_pa_body0
        inc     hl
        ld      (ft_src), hl
        jr      ft_pa_body
ft_pa_body0:
        ld      hl, (ft_src)
ft_pa_body:
        ld      a, (hl)
        cp      '/'
        jr      z, ft_pa_abs
        cp      5ch
        jr      nz, ft_pa_comp
ft_pa_abs:
        inc     hl
        ld      (ft_src), hl
        ld      hl, 0
        ld      (ft_cur), hl            ; absolute: root
ft_pa_comp:
        ; one component -> PB name (16 B, upper-case)
        ld      de, FSMPB + PB_NAME
        ld      b, 16
        ld      a, ' '
ft_pa_pad:
        ld      (de), a
        inc     de
        djnz    ft_pa_pad
        xor     a
        ld      (ft_trail), a
        ld      hl, (ft_src)
        ld      de, FSMPB + PB_NAME
        ld      c, 0
ft_pa_cp:
        ld      a, (hl)
        or      a
        jr      z, ft_pa_last
        cp      ' '
        jr      z, ft_pa_last
        cp      '/'
        jr      z, ft_pa_sep
        cp      5ch
        jr      z, ft_pa_sep
        cp      ':'
        jp      z, ft_pa_err
        ld      a, c
        cp      16
        jp      nc, ft_pa_err
        ld      a, (hl)
        call    ft_upcase
        ld      (de), a
        inc     hl
        inc     de
        inc     c
        jr      ft_pa_cp
ft_pa_sep:
        inc     hl
        ld      a, (hl)
        or      a
        jr      z, ft_pa_trail
        cp      ' '
        jr      z, ft_pa_trail
        ; intermediate component: must be a directory
        ld      (ft_src), hl
        ld      a, c
        or      a
        jp      z, ft_pa_err            ; empty component
        call    ft_map
        jp      c, ft_pa_err
        ld      hl, (ft_cur)
        call    ft_pa_lookup
        jp      c, ft_pa_absent2
        ld      a, (ENTCPY + 11)
        and     10h
        jp      z, ft_pa_err            ; not a directory
        ld      hl, (ENTCPY + 26)
        ld      (ft_cur), hl            ; ".." 0 = root
        jp      ft_pa_comp
ft_pa_trail:
        ld      a, 1
        ld      (ft_trail), a
ft_pa_last:
        ld      a, c
        or      a
        jr      z, ft_pa_root
        ld      hl, (ft_cur)
        ld      (FSMPB + PB_DIR), hl
        ld      hl, 0
        ld      (FSMPB + PB_DIR + 2), hl
        call    ft_map
        jp      c, ft_pa_err
        ld      hl, (ft_cur)
        call    ft_pa_lookup
        jr      c, ft_pa_absent
        call    ft_fill_pb
        ld      a, (ENTCPY + 11)
        and     10h
        jr      nz, ft_pa_isdir
        ld      a, (ft_trail)
        or      a
        jr      nz, ft_pa_absent        ; file with /
        ld      a, 1
        jr      ft_pa_flag
ft_pa_isdir:
        ld      a, 3
        ld      c, a
        ld      a, (ft_trail)
        add     a, a
        add     a, a
        or      c
        jr      ft_pa_flag
ft_pa_flag:
        ld      (FSMPB + PB_FLAG), a
        or      a
        ret
ft_pa_root:
        ; empty / "/" / cwd itself
        ld      hl, (ft_cur)
        ld      a, h
        or      l
        jr      nz, ft_pa_cwd
        ld      hl, FSMPB + PB_NAME
        ld      (hl), '.'
        ld      hl, 0
        ld      (FSMPB + PB_DIR), hl
        ld      (FSMPB + PB_DIR + 2), hl
        call    ft_root_ent
        call    ft_fill_pb
        ld      a, 3
        ld      (FSMPB + PB_FLAG), a
        or      a
        ret
ft_pa_cwd:
        ; the cwd directory itself: name ".", parent cwd
        ld      hl, FSMPB + PB_NAME
        ld      (hl), '.'
        ld      hl, (ft_cur)
        ld      (FSMPB + PB_DIR), hl
        ld      hl, 0
        ld      (FSMPB + PB_DIR + 2), hl
        call    ft_map
        ld      hl, (ft_cur)
        call    ft_scan
        jp      c, ft_pa_err
        call    ft_fill_pb
        ld      a, 3
        ld      (FSMPB + PB_FLAG), a
        or      a
        ret
ft_pa_absent2:
        ; intermediate absent: flag 0, name/parent of the
        ; missing component are already in the PB
        ld      hl, (ft_cur)
        ld      (FSMPB + PB_DIR), hl
        ld      hl, 0
        ld      (FSMPB + PB_DIR + 2), hl
ft_pa_absent:
        ld      a, (ft_trail)
        add     a, a
        add     a, a
        ld      (FSMPB + PB_FLAG), a
        xor     a
        scf
        ret
ft_pa_err:
        ld      a, 1
        scf
        ret
; ft_pa_lookup: hl = directory, MNAME set; root "."
; and ".." resolve to the synthetic root entry.
ft_pa_lookup:
        ld      a, h
        or      l
        jp      nz, ft_scan
        ld      a, (MNAME)
        cp      '.'
        jp      nz, ft_scan
        ld      a, (MNAME + 1)
        cp      ' '
        jr      z, ft_pa_rootent
        cp      '.'
        jp      nz, ft_scan
        ld      a, (MNAME + 2)
        cp      ' '
        jp      nz, ft_scan
ft_pa_rootent:
        call    ft_root_ent
        or      a
        ret

        ENDIF
        IF      DEFINED FAT_UTL
; --- format / rebuild ---
; ft_format: explicit format.  PB+26 total override
; 0 (=1280, 2D) / 1280 / 2464 (2HD).  Writes the boot
; sector, both FATs and a zeroed root directory; the
; data area is left as-is.
ft_format:
        ld      a, (FSMPB + PB_DRV)
        or      a
        jp      nz, ft_bad
        ld      hl, (FSMPB + PB_SIZE)
        ld      a, h
        or      l
        jr      z, ft_fmt_2d
        ld      de, 1280
        or      a
        sbc     hl, de
        jr      z, ft_fmt_2d
        ld      hl, (FSMPB + PB_SIZE)
        ld      de, 2464
        or      a
        sbc     hl, de
        jp      nz, ft_bad
        ld      hl, 2464
        ld      (ft_total), hl
        ld      a, 10
        ld      (ft_fatsz), a
        jr      ft_fmt_go
ft_fmt_2d:
        ld      hl, 1280
        ld      (ft_total), hl
        ld      a, 5
        ld      (ft_fatsz), a
ft_fmt_go:
        ; boot sector in DIRBUF
        ld      hl, DIRBUF
        ld      b, 0
        xor     a
ft_fmt_z:
        ld      (hl), a
        inc     hl
        djnz    ft_fmt_z
        ld      hl, ft_boot
        ld      de, DIRBUF
        ld      bc, 62
        ldir
        ld      hl, (ft_total)
        ld      (DIRBUF + 19), hl
        ld      a, (ft_fatsz)
        ld      (DIRBUF + 22), a
        xor     a
        ld      (DIRBUF + 23), a
        ld      a, 55h
        ld      (DIRBUF + 254), a
        ld      a, 0aah
        ld      (DIRBUF + 255), a
        ld      de, 0
        call    ft_wr_dir
        ret     c
        ; FATs: first sector carries entries 0/1
        ld      hl, DIRBUF
        ld      b, 0
        xor     a
ft_fmt_fz:
        ld      (hl), a
        inc     hl
        djnz    ft_fmt_fz
        ld      a, 0ffh
        ld      (DIRBUF), a
        ld      (DIRBUF + 1), a
        ld      (DIRBUF + 2), a
        ld      (DIRBUF + 3), a
        ld      de, 1
        ld      a, (ft_fatsz)
        ld      (ft_i), a
        call    ft_fmt_fat
        ret     c
        ld      a, 0ffh
        ld      (DIRBUF), a
        ld      (DIRBUF + 1), a
        ld      (DIRBUF + 2), a
        ld      (DIRBUF + 3), a
        ld      a, (ft_fatsz)
        inc     a
        ld      e, a
        ld      d, 0
        ld      a, (ft_fatsz)
        ld      (ft_i), a
        call    ft_fmt_fat
        ret     c
        ; root directory: 14 zeroed sectors
        ld      hl, DIRBUF
        ld      b, 0
        xor     a
ft_fmt_rz:
        ld      (hl), a
        inc     hl
        djnz    ft_fmt_rz
        ld      a, (ft_fatsz)
        add     a, a
        inc     a
        ld      e, a
        ld      d, 0
        ld      b, 14
ft_fmt_root:
        push    bc
        push    de
        call    ft_wr_dir
        pop     de
        pop     bc
        ret     c
        inc     de
        djnz    ft_fmt_root
        ; clear record 32 (the TOSD directory record
        ; MINFO reads): on 2D it lies in the free data
        ; area, and a stale TOSD descriptor there would
        ; make the fresh FAT volume claim as a TOSD disk
        ; instead of through the foreign gate.  On 2HD
        ; it is inside the root area zeroed above.
        ld      de, 32
        call    ft_wr_dir
        ret     c
        jp      ft_flush
; ft_fmt_fat: de = first FAT record, (ft_i) sectors;
; DIRBUF holds the first sector, the rest are zero.
ft_fmt_fat:
        push    de
        call    ft_wr_dir
        pop     de
        ret     c
        inc     de
        ld      a, (ft_i)
        dec     a
        ret     z
        ld      (ft_i), a
        push    de
        ld      hl, DIRBUF
        ld      b, 0
        xor     a
ft_fmt_ffz:
        ld      (hl), a
        inc     hl
        djnz    ft_fmt_ffz
        pop     de
        jr      ft_fmt_fat
ft_boot:
        db      0ebh, 3ch, 90h
        db      "TOSFAT16"
        dw      256                     ; bytes/sector
        db      2                       ; sectors/cluster
        dw      1                       ; reserved
        db      2                       ; FATs
        dw      112                     ; root entries
        dw      1280                    ; total (patched)
        db      0ffh                    ; media
        dw      5                       ; FAT size (patched)
        dw      16                      ; sectors/track
        dw      2                       ; heads
        dw      0, 0                    ; hidden
        dw      0, 0                    ; total32
        db      0, 0, 29h               ; drive, reserved, sig
        db      15h, 12h, 26h, 20h       ; volume id
        db      "NO NAME    "
        db      "FAT16   "
; ft_rebuild: nothing derived to rebuild on FAT (the
; FAT is the index); validate the BPB, compare the FAT
; copies, report free 256 B units in PB+32.
ft_rebuild:
        call    ft_open
        ret     c
        ld      a, (g_nfats)
        cp      2
        jr      c, ft_rb_free
        ld      hl, 0
        ld      (ft_rec), hl            ; sector index
ft_rb_lp:
        ld      hl, (ft_rec)
        ld      de, (g_fatsz)
        or      a
        sbc     hl, de
        jr      nc, ft_rb_free
        ld      hl, (g_res)
        ld      de, (ft_rec)
        add     hl, de
        ex      de, hl
        call    ft_rd_dir
        ret     c
        ld      hl, (g_res)
        ld      de, (g_fatsz)
        add     hl, de
        ld      de, (ft_rec)
        add     hl, de
        ex      de, hl
        ld      hl, IDXBUF
        call    ft_rd
        ret     c
        ld      hl, DIRBUF
        ld      de, IDXBUF
        ld      b, 0
ft_rb_cmp:
        ld      a, (de)
        cp      (hl)
        jp      nz, ft_bad              ; FAT copies differ
        inc     hl
        inc     de
        djnz    ft_rb_cmp
        ld      hl, (ft_rec)
        inc     hl
        ld      (ft_rec), hl
        jr      ft_rb_lp
ft_rb_free:
        jp      ft_free_rec

        ENDIF
        IF      NOT DEFINED FAT_UTL
; --- compat entries ---
; ft_cfind: synthetic 16 B entry at DIRBUF+16.
ft_cfind:
        call    ft_find
        ret     c
        ld      a, (ENTCPY + 11)
        and     10h
        jp      nz, ft_bad              ; directory
        ld      hl, (FSMPB + PB_SIZE + 2)
        ld      a, h
        or      l
        jp      nz, ft_bad
        ld      hl, DIRBUF + 16
        ld      b, 16
        xor     a
ft_cf_z:
        ld      (hl), a
        inc     hl
        djnz    ft_cf_z
        ld      hl, DIRBUF + 16
        ld      b, 10
        ld      a, ' '
ft_cf_sp:
        ld      (hl), a
        inc     hl
        djnz    ft_cf_sp
        ld      de, DIRBUF + 16
        ld      a, 10
        ld      (ft_left8), a
        ld      hl, MNAME
        ld      b, 8
        call    ft_cf_cp
        ld      hl, MNAME + 8
        ld      b, 3
        call    ft_cf_cp
        ld      hl, (FSMPB + PB_START)
        ld      (DIRBUF + 26), hl
        ld      hl, (FSMPB + PB_SIZE)
        ld      (DIRBUF + 28), hl
        ld      hl, 4000h
        ld      (DIRBUF + 30), hl
        ld      hl, DIRBUF + 16
        or      a
        ret
ft_cf_cp:
        ld      a, (ft_left8)
        or      a
        ret     z
        ld      a, (hl)
        cp      ' '
        ret     z
        ld      (de), a
        inc     hl
        inc     de
        ld      a, (ft_left8)
        dec     a
        ld      (ft_left8), a
        djnz    ft_cf_cp
        ret
; ft_cwrite: PB+36 source, PB+26 size, PB+30 load
; (ignored).  Alloc + sector writes + commit.
ft_cwrite:
        ld      hl, (FSMPB + PB_SIZE)
        ld      (ft_req), hl
        ld      hl, (FSMPB + PB_PTR)
        ld      (ft_ptr), hl
        xor     a
        ld      (FSMPB + PB_FLAG), a
        call    ft_alloc
        ret     c
        ld      hl, (ft_req)
        ld      a, l
        or      a
        ld      b, h
        jr      z, ft_cw_go
        inc     b
ft_cw_go:
        ld      a, b
        ld      (ft_secs), a
        ld      hl, (FSMPB + PB_START)
        ld      (ft_rec), hl
ft_cw_lp:
        ld      a, (ft_secs)
        or      a
        jr      z, ft_cw_commit
        dec     a
        ld      (ft_secs), a
        ld      de, (ft_rec)
        ld      hl, (ft_ptr)
        call    ft_wr
        ret     c
        ld      hl, (ft_rec)
        inc     hl
        ld      (ft_rec), hl
        ld      hl, (ft_ptr)
        ld      de, 256
        add     hl, de
        ld      (ft_ptr), hl
        jr      ft_cw_lp
ft_cw_commit:
        ld      hl, (ft_req)
        ld      (FSMPB + PB_SIZE), hl
        ld      hl, 0
        ld      (FSMPB + PB_SIZE + 2), hl
        jp      ft_commit
; ft_cload: load the PB file to 4000h (or PB+30 when
; flag bit3), following the cluster chain.
ft_cload:
        ld      hl, (FSMPB + PB_LOAD)
        ld      (ft_ovr), hl
        ld      a, (FSMPB + PB_FLAG)
        ld      (ft_flag), a
        call    ft_find
        ret     c
        ld      a, (ENTCPY + 11)
        and     10h
        jp      nz, ft_bad
        ld      hl, (FSMPB + PB_SIZE + 2)
        ld      a, h
        or      l
        jp      nz, ft_bad
        ld      hl, 4000h
        ld      a, (ft_flag)
        and     8
        jr      z, ft_cl_dst
        ld      hl, (ft_ovr)
ft_cl_dst:
        ld      (ft_ptr), hl
        ld      (FSMPB + PB_LOAD), hl
        ld      hl, (FSMPB + PB_SIZE)
        ld      (ft_rem), hl
        ld      hl, (ENTCPY + 26)
        ld      (ft_clus), hl
ft_cl_clus:
        ld      hl, (ft_rem)
        ld      a, h
        or      l
        ret     z
        ld      hl, (ft_clus)
        call    ft_clus_ok
        jp      c, ft_bad               ; chain too short
        call    ft_clus_rec
        ld      (ft_rec), hl
        ld      a, (g_spc)
        ld      (ft_secs), a
ft_cl_sec:
        ld      hl, (ft_rem)
        ld      a, h
        or      l
        ret     z
        ld      a, h
        or      a
        jr      z, ft_cl_piece
        ld      de, (ft_rec)
        ld      hl, (ft_ptr)
        call    ft_rd
        ret     c
        ld      hl, (ft_ptr)
        ld      de, 256
        add     hl, de
        ld      (ft_ptr), hl
        ld      hl, (ft_rem)
        ld      de, 256
        or      a
        sbc     hl, de
        ld      (ft_rem), hl
        jr      ft_cl_adv
ft_cl_piece:
        ld      de, (ft_rec)
        call    ft_rd_dir
        ret     c
        ld      a, (ft_rem)
        ld      c, a
        ld      b, 0
        ld      hl, DIRBUF
        ld      de, (ft_ptr)
        ldir
        ld      hl, 0
        ld      (ft_rem), hl
        ret
ft_cl_adv:
        ld      hl, (ft_rec)
        inc     hl
        ld      (ft_rec), hl
        ld      a, (ft_secs)
        dec     a
        ld      (ft_secs), a
        jr      nz, ft_cl_sec
        ld      hl, (ft_clus)
        call    ft_fat_get
        ret     c
        ld      (ft_clus), hl
        jp      ft_cl_clus

        ENDIF
; --- variables ---
ft_broken:      db      0
g_spc:          db      0
g_nfats:        db      0
g_media:        db      0
g_res:          dw      0
g_rootent:      dw      0
g_total:        dw      0
g_fatsz:        dw      0
g_rootsec:      dw      0
g_rootsecs:     dw      0
g_datasec:      dw      0
g_nclust:       dw      0
ft_fatsec:      dw      0
ft_fatoff:      db      0
ft_fatval:      dw      0
ft_fatidx:      dw      0
ft_src:         dw      0
ft_n:           db      0
ft_dotpos:      db      0
ft_hasdot:      db      0
ft_namn:        db      0
ft_extn:        db      0
it_dir:         dw      0
it_clus:        dw      0
it_sec:         db      0
it_slot:        db      0
it_rec:         dw      0
f_rec:          dw      0
f_slot:         db      0
ft_clus:        dw      0
ft_next:        dw      0
ft_free:        dw      0
ft_need:        dw      0
ft_reserved:    dw      0
ft_runstart:    dw      0
ft_runlen:      dw      0
ft_bestlen      equ     ft_left
ft_beststart    equ     ft_reserved
ft_pdir:        dw      0
ft_oldclus:     dw      0
ft_newclus:     dw      0
ft_entp:        dw      0
ft_left:        dw      0
ft_left8:       db      0
ft_time:        dw      0
ft_date:        dw      0
        IF      DEFINED FAT_UTL
ft_oldrec:      dw      0
ft_oldslot:     db      0
ft_skip:        dw      0
ft_startidx:    dw      0
ft_cap:         dw      0
ft_buf:         dw      0
ft_out:         dw      0
ft_seen:        dw      0
ft_total:       dw      0
ft_fatsz:       db      0
        ENDIF
; Tail cells live in the FSMSCR hole past RTBUF
; (+124..+140), not in the module body: the body ends
; at the seat top (0DF80h) and the call stack descends
; from 0E000h into it on deep IOCS paths, which
; overwrote body-tail variables (measured: ft_rec).
ft_cur          equ     FSMSCR + 124
ft_trail        equ     FSMSCR + 126
ft_i            equ     FSMSCR + 127
ft_rec          equ     FSMSCR + 128
ft_req          equ     FSMSCR + 130
ft_ptr          equ     FSMSCR + 132
ft_rem          equ     FSMSCR + 134
ft_secs         equ     FSMSCR + 136
ft_flag         equ     FSMSCR + 137
ft_ovr          equ     FSMSCR + 138
