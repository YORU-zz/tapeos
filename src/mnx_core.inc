; mnx_core.inc - shared body of the minix-fs
; foreign-format FSMOD modules (spec 3.7.3 format
; ID 5): MNXMOD (main, MNX_MODE 0: probe/find/path/
; compat), MNXUTL (1: enum) and the write-side
; overlays MNXWRT (2: alloc), MNXCMT (3: commit),
; MNXDEL (4: delete/rmdir), MNXMKL (5: mkdir/link),
; MNXFMT (6: format) and MNXRB (7: rename/rebuild).
; The generous read side (v1/v2/v3, symlink follow,
; epoch mtime) fills the main seat, and the write
; side (bitmaps, indirect trees, epoch stamps) does
; not fit one more seat, so it splits by entry class
; across overlays sharing this core (spec 3.7.3);
; see mnxmod.z80 for the format definition and the
; entry contract.
mn_bad:
        scf
        ret
mn_isv1:
        ld      a, (g_ver)
        cp      1
        ret

; mn_shl16: hl <<= b.
mn_shl16:
        ld      a, b
        or      a
        ret     z
mn_sh16_lp:
        add     hl, hl
        djnz    mn_sh16_lp
        ret

; mn_shlmem: hl -> b bytes, shift left one bit
; (carry out of the top byte).  mn_shlmem1: same
; with carry in at bit 0.
mn_shlmem:
        sla     (hl)
        jr      mn_sh_rest
mn_shlmem1:
        rl      (hl)
mn_sh_rest:
        dec     b
        ret     z
        inc     hl
        rl      (hl)
        jr      mn_sh_rest

mn_masks:
        db      3, 7, 15, 31        ; records per zone - 1
                                    ; by log_zone_size

        IF      MNX_MODE < 2
; mn_fillbuf: hl = dest, b = count, a = byte.
mn_fillbuf:
        ld      (hl), a
        inc     hl
        djnz    mn_fillbuf
        ret
        ENDIF

; --- physical layer: de = record, hl = buffer (FD) ---
mn_rd_dir:
        ld      hl, DIRBUF
mn_rd_hl:
        ld      a, (FSMPB + PB_DRV)
        ld      b, a
        jp      C_DREAD

; --- claim / validation ---
; mn_open: drive must be FD; block 1 must carry a
; minix superblock (v1/v2 magic at +16, v3 at +24)
; whose geometry is structurally sound for this
; medium.  Fills the g_* geometry.  Carry = not
; claimed; (mn_broken) = 1 when a magic matched but
; the geometry is unusable (probe reports
; mine-but-broken), else 0.  Read-only.
mn_open:
        xor     a
        ld      (mn_broken), a
        ld      a, (FSMPB + PB_DRV)
        or      a
        jp      nz, mn_bad
        ld      de, 4                   ; block 1, first rec
        call    mn_rd_dir
        ret     c
        ; magic table: magic, version, namelen, isz
        ld      hl, mn_magics
        ld      b, 4
mn_op_mlp:
        push    bc
        push    hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      hl, (DIRBUF + 16)
        or      a
        sbc     hl, de
        pop     hl
        jr      z, mn_op_mhit
        ld      de, 5
        add     hl, de
        pop     bc
        djnz    mn_op_mlp
        ld      hl, (DIRBUF + 24)
        ld      de, 04d5ah
        or      a
        sbc     hl, de
        jp      z, mn_op_v3
        jp      mn_bad                  ; not minix
mn_op_mhit:
        pop     bc
        inc     hl
        inc     hl
        ld      de, g_ver
        ld      bc, 3
        ldir
        ld      a, 4                    ; field skip
        jr      mn_op_fields
mn_magics:
        dw      0137fh
        db      1, 14, 32
        dw      0138fh
        db      1, 30, 32
        dw      02468h
        db      2, 14, 64
        dw      02478h
        db      2, 30, 64
mn_op_v3:
        ld      a, 3
        ld      (g_ver), a
        ld      a, 64
        ld      (g_isz), a
        ld      a, 60
        ld      (g_namelen), a
        ld      hl, (DIRBUF + 2)        ; ninodes high
        ld      a, h
        or      l
        jp      nz, mn_op_broken
        ld      hl, (DIRBUF + 28)       ; block size
        ld      de, 1024
        or      a
        sbc     hl, de
        jp      nz, mn_op_broken        ; 1024 only
        ld      a, 6                    ; field skip
mn_op_fields:
        ; ninodes, imap, zmap, firstdata, logzone:
        ; v1/v2 at +0,+4,+6,+8,+10; v3 at +0,+6,+8,
        ; +10,+12 (the skip is the first gap)
        ld      (mn_skipf), a
        ld      hl, DIRBUF
        ld      de, g_ninodes
        call    mn_op_cpw
        ld      a, (mn_skipf)
        ld      c, a
        ld      b, 3
mn_op_fld:
        push    bc
        ld      b, 0
        add     hl, bc
        call    mn_op_cpw
        pop     bc
        ld      c, 2
        djnz    mn_op_fld
        inc     hl
        inc     hl
        ld      a, (hl)
        ld      (g_logz), a
        inc     hl
        ld      a, (hl)
        or      a
        jp      nz, mn_op_broken
        call    mn_isv1
        jr      nz, mn_op_z2
        ld      hl, (DIRBUF + 2)
        ld      (g_zones), hl
        jr      mn_op_geom
mn_op_z2:
        ld      hl, (DIRBUF + 22)       ; zones high word
        ld      a, h
        or      l
        jp      nz, mn_op_broken
        ld      hl, (DIRBUF + 20)
        ld      (g_zones), hl
        jr      mn_op_geom
; mn_op_cpw: copy word (hl) -> (de), hl/de += 2.
; The g_* word cells are laid out in copy order.
mn_op_cpw:
        ld      a, (hl)
        ld      (de), a
        inc     hl
        inc     de
        ld      a, (hl)
        ld      (de), a
        inc     de
        dec     hl
        ret
mn_op_geom:
        ; entry size = inode field + namelen
        ld      a, (g_namelen)
        add     a, 2
        ld      hl, g_ver
        ld      b, a
        ld      a, (hl)
        cp      3
        ld      a, b
        jr      nz, mn_op_ent
        add     a, 2
mn_op_ent:
        ld      (g_entsz), a
        ; ninodes 1..4096, imap/zmap 1..8 blocks
        ld      hl, (g_ninodes)
        ld      a, h
        or      l
        jp      z, mn_op_broken
        ld      de, 4097
        or      a
        sbc     hl, de
        jp      nc, mn_op_broken
        ld      hl, g_imap
        ld      b, 2
mn_op_mchk:
        ld      a, (hl)
        dec     a
        cp      8
        jp      nc, mn_op_broken
        inc     hl
        ld      a, (hl)
        or      a
        jp      nz, mn_op_broken
        inc     hl
        djnz    mn_op_mchk
        ld      a, (g_logz)
        cp      4
        jp      nc, mn_op_broken
        ; inode table blocks = ceil(ninodes*isz/1024)
        ld      hl, (g_ninodes)
        ld      a, (g_isz)
        cp      32
        jr      nz, mn_op_ib64
        ld      de, 31
        add     hl, de
        ld      b, 5
        jr      mn_op_ibsh
mn_op_ib64:
        ld      de, 15
        add     hl, de
        ld      b, 4
mn_op_ibsh:
        srl     h
        rr      l
        djnz    mn_op_ibsh
        ld      (g_iblocks), hl
        ; itab = 2 + imap + zmap; first = itab + iblocks
        push    hl
        ld      hl, 2
        ld      de, (g_imap)
        add     hl, de
        ld      de, (g_zmap)
        add     hl, de
        ld      (g_itab), hl
        pop     de
        add     hl, de
        ld      de, (g_first)
        or      a
        sbc     hl, de
        jp      nz, mn_op_broken
        ; firstdata < zones; total records fit the
        ; medium: zones << (2+logz) <= 2464
        ld      hl, (g_zones)
        ld      de, (g_first)
        or      a
        sbc     hl, de
        jp      c, mn_op_broken
        jp      z, mn_op_broken
        ld      hl, (g_zones)
        ld      a, (g_logz)
        add     a, 2
        ld      b, a
mn_op_tsh:
        add     hl, hl
        jp      c, mn_op_broken
        djnz    mn_op_tsh
        ld      (g_totalrec), hl
        ld      de, 2465
        or      a
        sbc     hl, de
        jp      nc, mn_op_broken
        IF      MNX_MODE < 2
        ; root inode must be a directory
        ld      hl, 1
        call    mn_inode
        jp      c, mn_op_broken
        ld      a, (mn_mode + 1)
        and     0f0h
        cp      040h
        jp      nz, mn_op_broken
        ENDIF
        or      a
        ret
mn_op_broken:
        ld      a, 1
        ld      (mn_broken), a
        scf
        ret

        IF      MNX_MODE = 0
; mn_probe: claim.  PB+22 = first data record,
; PB+26 = total records.  Not mine: carry, A = 0;
; mine but broken: carry, A = 1.
mn_probe:
        call    mn_open
        jr      c, mn_pr_no
        ld      hl, (g_first)
        call    mn_zone_rec
        ld      (FSMPB + PB_START), hl
        ld      hl, (g_totalrec)
        ld      (FSMPB + PB_SIZE), hl
        ld      hl, 0
        ld      (FSMPB + PB_START + 2), hl
        ld      (FSMPB + PB_SIZE + 2), hl
        or      a
        ret
mn_pr_no:
        ld      a, (mn_broken)
        scf
        ret
        ENDIF

; mn_zone_rec: hl = zone -> hl = first record
; (zone << (2 + logz)).
mn_zone_rec:
        ld      a, (g_logz)
        add     a, 2
        ld      b, a
        jp      mn_shl16

; mn_fnd_inode: read (mn_fndino) into INOCPY.
mn_fnd_inode:
        ld      hl, (mn_fndino)
        jp      mn_inode

; mn_ino_rec: (mn_curino) -> de = record,
; (mn_off) = byte offset in the record.
mn_ino_rec:
        ld      hl, (mn_curino)
        dec     hl
        ld      a, (g_isz)
        cp      32
        jr      nz, mn_ir_64
        ld      a, l
        and     7
        add     a, a
        add     a, a
        add     a, a
        add     a, a
        add     a, a
        ld      (mn_off), a
        ld      b, 3
        jr      mn_ir_sh
mn_ir_64:
        ld      a, l
        and     3
        add     a, a
        add     a, a
        add     a, a
        add     a, a
        add     a, a
        add     a, a
        ld      (mn_off), a
        ld      b, 2
mn_ir_sh:
        srl     h
        rr      l
        djnz    mn_ir_sh
        ld      de, (g_itab)
        ex      de, hl
        add     hl, hl
        add     hl, hl
        add     hl, de
        ex      de, hl
        ret
; mn_inode: hl = inode number -> INOCPY raw copy +
; mn_mode / mn_size / mn_epoch cells.
; Carry = out of range / bad mode / I/O error.
; Clobbers DIRBUF.
mn_inode:
        ld      (mn_curino), hl
        ld      a, h
        or      l
        jp      z, mn_bad
        ld      de, (g_ninodes)
        inc     de
        or      a
        sbc     hl, de
        jp      nc, mn_bad
        call    mn_ino_rec
        call    mn_rd_dir
        ret     c
        ld      a, (mn_off)
        ld      e, a
        ld      d, 0
        ld      hl, DIRBUF
        add     hl, de
        ld      de, INOCPY
        ld      a, (g_isz)
        ld      c, a
        ld      b, 0
        ldir
        ld      hl, (INOCPY)
        ld      (mn_mode), hl
        ld      hl, INOCPY + 4
        call    mn_isv1
        jr      z, mn_in_cp
        ld      de, 4
        add     hl, de
mn_in_cp:
        ld      de, mn_size
        ld      bc, 4
        ldir
        call    mn_isv1
        jr      z, mn_in_ep
        ld      de, 4
        add     hl, de
mn_in_ep:
        ld      de, mn_epoch
        ld      bc, 4
        ldir
mn_in_mode:
        IF      MNX_MODE = 7
        ld      a, (mn_mode)            ; rebuild scans
        ld      hl, mn_mode + 1         ; free inodes too
        or      (hl)
        ret     z
        ENDIF
        ld      a, (mn_mode + 1)
        and     0f0h
        ld      hl, mn_modes
        ld      b, 7
mn_in_mlp:
        cp      (hl)
        jr      z, mn_in_ok
        inc     hl
        djnz    mn_in_mlp
        jp      mn_bad
mn_modes:
        db      010h, 020h, 040h, 060h
        db      080h, 0a0h, 0c0h
mn_in_ok:
        or      a
        ret

; mn_zone_ptr: a = zone slot index in INOCPY ->
; hl = zone number (0 = hole).
mn_zone_ptr:
        call    mn_slot_addr
        jp      mn_ptr_at
; mn_slot_addr: a = slot -> hl = INOCPY slot address.
mn_slot_addr:
        ld      c, a
        call    mn_slot_off
        call    mn_isv1
        ld      hl, INOCPY + 14
        jr      z, mn_sa_addr
        ld      hl, INOCPY + 24
mn_sa_addr:
        add     hl, de
        ret

; mn_slot_off: c = slot/entry index (low byte) ->
; de = byte offset (x2 v1, x4 v2/v3).
mn_slot_off:
        ld      a, c
        add     a, a
        ld      e, a
        ld      d, 0
        call    mn_isv1
        ret     z
        sla     e
        rl      d
        ret

; mn_ptr_at: hl = zone slot address -> hl = zone
; number.  v2/v3 high word must be 0 on this
; medium; nonzero is corrupt (carry).
mn_ptr_at:
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        call    mn_isv1
        jr      z, mn_pa_done
        inc     hl
        ld      a, (hl)
        inc     hl
        or      (hl)
        jp      nz, mn_bad
mn_pa_done:
        ex      de, hl
        or      a
        ret

; mn_zone_ok: hl = zone -> carry unless 0 (hole) or
; firstdata <= zone < zones.
mn_zone_ok:
        ld      a, h
        or      l
        ret     z
        ex      de, hl
        ld      hl, (g_first)
        or      a
        sbc     hl, de
        jr      z, mn_zo_hi
        jp      nc, mn_bad
mn_zo_hi:
        ld      hl, (g_zones)
        or      a
        sbc     hl, de
        jp      c, mn_bad
        jp      z, mn_bad
        ex      de, hl
        or      a
        ret

; mn_ind_rec: hl = indirect zone, de = entry index
; -> IDXBUF holds the record, hl = entry pointer,
; (mn_bmrec) = record (write modes).  Carry = I/O.
mn_ind_rec:
        ld      (mn_idx), de
        call    mn_zone_rec
        ld      (mn_rec), hl
        ld      hl, (mn_idx)
        call    mn_isv1
        jr      nz, mn_ir2_64
        ld      b, 7
        jr      mn_ir2_sh
mn_ir2_64:
        ld      b, 6
mn_ir2_sh:
        srl     h
        rr      l
        djnz    mn_ir2_sh
        ld      de, (mn_rec)
        add     hl, de
        ex      de, hl
        IF      MNX_MODE > 1
        ld      (mn_bmrec), de
        ENDIF
        ld      hl, IDXBUF
        call    mn_rd_hl
        ret     c
        ld      a, (mn_idx)
        ld      c, a
        call    mn_isv1
        jr      nz, mn_ir2_m64
        ld      a, c
        and     127
        ld      c, a
        jr      mn_ir2_off
mn_ir2_m64:
        ld      a, c
        and     63
        ld      c, a
mn_ir2_off:
        call    mn_slot_off
        ld      hl, IDXBUF
        add     hl, de
        or      a
        ret

; mn_ind_entry: hl = indirect zone, de = entry index
; -> hl = zone number.  Carry = corrupt / I/O.
mn_ind_entry:
        push    de
        call    mn_zone_ok
        pop     de
        ret     c
        ld      a, h
        or      l
        ret     z                       ; hole indirect
        call    mn_ind_rec
        ret     c
        call    mn_ptr_at
        ret     c
        jp      mn_zone_ok

; mn_decomp: hl = logical zone index -> a = class:
; 0 direct (hl = slot), 1 single indirect ((mn_idx)
; entry), 2 double indirect ((mn_outer)/(mn_inner)
; entries).  Carry = beyond double indirect (corrupt
; on this medium).
mn_decomp:
        ld      (mn_bidx), hl
        ld      de, 7
        or      a
        sbc     hl, de
        jr      nc, mn_dc_ind
        ld      hl, (mn_bidx)
        xor     a
        ret
mn_dc_ind:
        ld      de, 256
        call    mn_isv1
        jr      nz, mn_dc_ppb
        ld      de, 512
mn_dc_ppb:
        ld      (mn_ppb), de
        ld      hl, (mn_bidx)
        ld      de, 7
        or      a
        sbc     hl, de
        ld      (mn_idx), hl
        ld      de, (mn_ppb)
        or      a
        sbc     hl, de
        jr      nc, mn_dc_dbl
        ld      a, 1
        or      a               ; clear sbc carry
        ret
mn_dc_dbl:
        ld      hl, (mn_idx)
        ld      de, (mn_ppb)
        or      a
        sbc     hl, de
        call    mn_isv1
        jr      nz, mn_dc_d256
        ld      a, l
        ld      (mn_inner), a
        ld      a, h
        and     1
        ld      (mn_inner + 1), a
        ld      a, h
        srl     a
        ld      l, a
        ld      h, 0
        jr      mn_dc_outer
mn_dc_d256:
        ld      a, l
        ld      (mn_inner), a
        xor     a
        ld      (mn_inner + 1), a
        ld      l, h
        ld      h, 0
mn_dc_outer:
        ld      de, (mn_ppb)
        push    hl
        or      a
        sbc     hl, de
        pop     hl
        jp      nc, mn_bad
        ld      (mn_outer), hl
        ld      a, 2
        or      a               ; clear sbc carry
        ret

; mn_zone_at: hl = logical zone index, INOCPY =
; inode -> hl = zone number (0 = hole).  Carry =
; corrupt.  Clobbers IDXBUF.  INOCPY preserved.
mn_zone_at:
        call    mn_decomp
        ret     c
        or      a
        jr      z, mn_za_direct
        cp      1
        jr      z, mn_za_single
        ld      a, 8
        call    mn_zone_ptr
        ret     c
        ld      de, (mn_outer)
        call    mn_ind_entry
        ret     c
        ld      de, (mn_inner)
        jp      mn_ind_entry
mn_za_single:
        ld      a, 7
        call    mn_zone_ptr
        ret     c
        ld      de, (mn_idx)
        jp      mn_ind_entry
mn_za_direct:
        ld      a, l
        call    mn_zone_ptr
        ret     c
        jp      mn_zone_ok

; --- names / directory scan ---
; mn_comp holds the requested component (mn_clen
; bytes, no terminator), mn_cand the candidate name
; from a directory entry (mn_candlen bytes).  Both
; are 60 B body buffers: minix names reach 60.
; mn_upcase: a -> upper case.
mn_upcase:
        cp      'a'
        ret     c
        cp      'z' + 1
        ret     nc
        sub     32
        ret

; mn_pb_comp: PB name (16 B, space padded) ->
; mn_comp / mn_clen.  Carry = empty / illegal char.
mn_pb_comp:
        ld      hl, FSMPB + PB_NAME
; mn_ptr_comp: hl -> 16 B name (space/NUL padded).
mn_ptr_comp:
        ld      de, mn_comp
        ld      b, 16
        ld      c, 0
mn_pc_lp:
        ld      a, (hl)
        cp      ' '
        jr      z, mn_pc_end
        or      a
        jr      z, mn_pc_end
        call    mn_name_char
        ret     c
        ld      a, (hl)
        ld      (de), a
        inc     hl
        inc     de
        inc     c
        djnz    mn_pc_lp
mn_pc_end:
        ld      a, c
        or      a
        jp      z, mn_bad
        ld      (mn_clen), a
        or      a
        ret

; mn_name_char: a = char; carry = illegal in a
; component (control, DEL, '/', '\', ':').
mn_name_char:
        cp      021h
        jr      c, mn_nc_bad
        cp      07fh
        jr      z, mn_nc_bad
        cp      '/'
        jr      z, mn_nc_bad
        cp      05ch
        jr      z, mn_nc_bad
        cp      ':'
        jr      z, mn_nc_bad
        or      a
        ret
mn_nc_bad:
        scf
        ret

; mn_entsz_shift: -> b = log2(g_entsz).
mn_entsz_shift:
        ld      a, (g_entsz)
        cp      16
        jr      z, mn_es_4
        cp      32
        jr      z, mn_es_5
        ld      b, 6
        ret
mn_es_4:
        ld      b, 4
        ret
mn_es_5:
        ld      b, 5
        ret
; mn_entry_off: hl = entry index -> (mn_off)/
; (mn_off3) byte offset (index * entsz).
mn_entry_off:
        push    hl
        call    mn_entsz_shift
        pop     hl
        xor     a
        ld      (mn_off3), a
mn_eo_shlp:
        add     hl, hl
        ld      a, (mn_off3)
        rla
        ld      (mn_off3), a
        djnz    mn_eo_shlp
        ld      (mn_off), hl
        ret
; mn_off_zone: (mn_off)/(mn_off3) -> hl = logical
; zone index, (mn_bidx) set.
mn_off_zone:
        ld      a, (g_logz)
        add     a, 10
        ld      b, a
        ld      hl, (mn_off)
        ld      a, (mn_off3)
mn_oz_sh:
        srl     a
        rr      h
        rr      l
        djnz    mn_oz_sh
        ld      (mn_bidx), hl
        ret
; mn_off_rec: hl = zone -> de = record holding
; (mn_off).
mn_off_rec:
        call    mn_zone_rec
        ld      a, (mn_off + 1)
        ld      c, a
        ld      a, (g_logz)
        ld      e, a
        ld      d, 0
        push    hl
        ld      hl, mn_masks
        add     hl, de
        ld      a, (hl)
        pop     hl
        and     c
        ld      e, a
        ld      d, 0
        add     hl, de
        ex      de, hl
        ret

; mn_dir_entry: (mn_dirino) directory, hl = entry
; index -> (mn_fndino) + mn_cand/mn_candlen.
; Carry = past the end / corrupt / I/O.  Reloads
; the directory inode every call, so the caller may
; read candidate inodes between calls.  A hole zone
; in a directory reads as empty entries; an entry
; with inode 0 is a deleted slot (returned as-is,
; the caller skips it).
mn_dir_entry:
        ld      (mn_eidx), hl
        ld      hl, (mn_dirino)
        call    mn_inode
        ret     c
        ld      a, (mn_mode + 1)
        and     0f0h
        cp      040h
        jp      nz, mn_bad
        ; offset = index * entsz (16/32/64: shifts);
        ; must be < directory size (low 3 bytes; a
        ; directory over 16 MB is corrupt here)
        ld      a, (mn_size + 3)
        or      a
        jp      nz, mn_bad
        ld      hl, (mn_eidx)
        call    mn_entry_off
        ; compare offset (off3:off) < size (3 bytes)
        ld      a, (mn_off3)
        ld      hl, mn_size + 2
        cp      (hl)
        jr      c, mn_de_in
        jp      nz, mn_bad
        ld      hl, (mn_off)
        ld      de, (mn_size)
        or      a
        sbc     hl, de
        jp      nc, mn_bad
mn_de_in:
        call    mn_off_zone
        call    mn_zone_at
        ret     c
        ld      a, h
        or      l
        jr      z, mn_de_hole
        call    mn_off_rec
        call    mn_rd_dir
        ret     c
        ld      a, (mn_off)
        ld      e, a
        ld      d, 0
        ld      hl, DIRBUF
        add     hl, de                  ; entry pointer
        ; inode field
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        inc     hl
        ld      a, (g_ver)
        cp      3
        jr      nz, mn_de_ino
        ld      a, (hl)
        inc     hl
        or      (hl)
        inc     hl
        jp      nz, mn_bad              ; inode > 65535
mn_de_ino:
        ex      de, hl
        ld      (mn_fndino), hl
        ex      de, hl
        ; name: namelen bytes, NUL padded
        ld      de, mn_cand
        ld      a, (g_namelen)
        IF      MNX_MODE > 1
        cp      33
        jr      c, mn_de_ncap
        ld      a, 32                   ; write modes only
                                        ; match PB names
mn_de_ncap:
        ENDIF
        ld      c, a
        ld      b, 0
        ldir
        ld      hl, mn_cand
        ld      b, a
        ld      c, 0
mn_de_nm:
        ld      a, (hl)
        or      a
        jr      z, mn_de_nmend
        inc     hl
        inc     c
        djnz    mn_de_nm
mn_de_nmend:
        ld      a, c
        ld      (mn_candlen), a
        or      a
        ret
mn_de_hole:
        ld      hl, 0
        ld      (mn_fndino), hl
        xor     a
        ld      (mn_candlen), a
        ret

; mn_name_eq: mn_comp vs mn_cand under (mn_fold):
; 0 exact, 1 case-folded, 2 compat truncated form.
mn_name_eq:
        ld      a, (mn_fold)
        cp      2
        jr      z, mn_ne_trunc
        ld      a, (mn_clen)
        ld      hl, mn_candlen
        cp      (hl)
        jp      nz, mn_bad
        ld      b, a
        jr      mn_ne_go
mn_ne_trunc:
        ld      a, (mn_candlen)
        cp      11
        jp      c, mn_bad                ; short: exact pass
        ld      a, (mn_clen)
        cp      10
        jp      nz, mn_bad
        ld      b, 10
mn_ne_go:
        ld      hl, mn_comp
        ld      de, mn_cand
mn_ne_lp:
        ld      a, (de)
        ld      c, a
        ld      a, (mn_fold)
        or      a
        ld      a, c
        jr      z, mn_ne_raw
        call    mn_upcase
        ld      c, a
        ld      a, (hl)
        call    mn_upcase
        jr      mn_ne_cmp
mn_ne_raw:
        ld      a, (hl)
mn_ne_cmp:
        cp      c
        jp      nz, mn_bad
        inc     hl
        inc     de
        djnz    mn_ne_lp
        or      a
        ret

        IF      MNX_MODE < 2
; mn_scan: (mn_dirino) + mn_comp + (mn_fold) ->
; (mn_fndino) + mn_cand of the match.  Carry =
; absent / corrupt.  First match wins.
mn_scan:
        ld      hl, 0
        ld      (mn_eidx), hl
mn_sc_lp:
        ld      hl, (mn_eidx)
        call    mn_dir_entry
        ret     c
        ld      hl, (mn_fndino)
        ld      a, h
        or      l
        jr      z, mn_sc_nx
        call    mn_name_eq
        ret     nc
mn_sc_nx:
        ld      hl, (mn_eidx)
        inc     hl
        ld      (mn_eidx), hl
        jr      mn_sc_lp

; mn_lookup: (mn_dirino) + mn_comp -> (mn_fndino),
; exact pass then case-folded pass.
mn_lookup:
        xor     a
        ld      (mn_fold), a
        call    mn_scan
        ret     nc
        ld      a, 1
        ld      (mn_fold), a
        jp      mn_scan

; mn_handle: hl = inode -> hl = PB handle (root
; inode 1 normalises to 0).  mn_unhandle: PB handle
; -> inode (0 and 1 are the root).
mn_handle:
        ld      a, h
        or      a
        ret     nz
        ld      a, l
        cp      1
        ret     nz
        ld      hl, 0
        ret
        ENDIF
mn_unhandle:
        ld      a, h
        or      l
        ret     nz
        ld      hl, 1
        ret

        IF      MNX_MODE < 2
; --- mtime: epoch seconds -> FAT packed ---
; mn_mtime: (mn_epoch) -> hl = FAT time, de = FAT
; date (both 0 when before 1980 or after 2107).
; UTC; no timezone conversion.
mn_mtime:
        ; epoch < 315532800 (1980-01-01) -> unknown
        ld      hl, (mn_epoch + 2)
        ld      de, 012ceh      ; 315532800 >> 16
        or      a
        sbc     hl, de
        jp      c, mn_mt_zero
        jr      nz, mn_mt_go
        ld      hl, (mn_epoch)
        ld      de, 0a600h      ; 315532800 & 0ffffh
        or      a
        sbc     hl, de
        jp      c, mn_mt_zero
mn_mt_go:
        ld      hl, mn_epoch
        ld      de, mn_divd
        ld      bc, 4
        ldir
        ld      hl, 05180h      ; 86400 & 0ffffh
        ld      (mn_divsor), hl
        ld      a, 1            ; 86400 >> 16
        ld      (mn_divsor + 2), a
        call    mn_div32
        ; quotient = days since 1970, remainder secs
        ld      hl, (mn_divq + 2)
        ld      a, h
        or      l
        jp      nz, mn_mt_zero          ; far future
        ld      hl, (mn_divq)
        ld      de, 3652                ; 1970..1979 days
        or      a
        sbc     hl, de
        ld      (mn_days), hl
        ; year loop from 1980
        ld      hl, 1980
        ld      (mn_year), hl
mn_mt_y:
        ld      hl, (mn_year)
        ld      de, 2108
        or      a
        sbc     hl, de
        jp      nc, mn_mt_zero
        call    mn_leap                ; hl = 365 or 366
        ld      (mn_ylen), hl
        ld      hl, (mn_days)
        ld      de, (mn_ylen)
        or      a
        sbc     hl, de
        jr      c, mn_mt_mon
        ld      (mn_days), hl
        ld      hl, (mn_year)
        inc     hl
        ld      (mn_year), hl
        jr      mn_mt_y
mn_mt_mon:
        ld      a, 1
        ld      (mn_mon), a
        ld      hl, mn_mdays
        ld      (mn_mptr), hl
mn_mt_mlp:
        ld      hl, (mn_mptr)
        ld      a, (hl)
        ld      e, a
        ld      d, 0
        ld      a, (mn_mon)
        cp      2
        jr      nz, mn_mt_mlen
        ld      hl, (mn_ylen)
        ld      a, l
        cp      06eh            ; 366 & 0ffh
        jr      nz, mn_mt_mlen
        inc     de                      ; Feb 29
mn_mt_mlen:
        ld      hl, (mn_days)
        or      a
        sbc     hl, de
        jr      c, mn_mt_day
        ld      (mn_days), hl
        ld      a, (mn_mon)
        inc     a
        ld      (mn_mon), a
        ld      hl, (mn_mptr)
        inc     hl
        ld      (mn_mptr), hl
        jr      mn_mt_mlp
mn_mt_day:
        ld      a, (mn_days)
        inc     a
        ld      (mn_day), a
        ; time of day: secs / 3600, remainder / 60
        ld      hl, mn_divr
        ld      de, mn_divd
        ld      bc, 3
        ldir
        xor     a
        ld      (de), a
        ld      hl, 3600
        ld      (mn_divsor), hl
        xor     a
        ld      (mn_divsor + 2), a
        call    mn_div32
        ld      a, (mn_divq)
        ld      (mn_hour), a
        ld      hl, (mn_divr)
        ld      (mn_divd), hl
        ld      hl, 0
        ld      (mn_divd + 2), hl
        ld      hl, 60
        ld      (mn_divsor), hl
        call    mn_div32
        ld      a, (mn_divq)
        ld      (mn_min), a
        ld      a, (mn_divr)
        ld      (mn_sec), a
        ; pack date: ((year-1980)<<9)|(mon<<5)|day
        ld      hl, (mn_year)
        ld      de, 1980
        or      a
        sbc     hl, de
        ld      b, 9
        call    mn_shl16
        ld      a, (mn_mon)
        ld      b, 5
        call    mn_pack_add
        ld      a, (mn_day)
        ld      b, 0
        call    mn_pack_add
        ld      (mn_fdate), hl
        ; pack time: (hour<<11)|(min<<5)|(sec/2)
        ld      a, (mn_hour)
        ld      l, a
        ld      h, 0
        ld      b, 11
        call    mn_shl16
        ld      a, (mn_min)
        ld      b, 5
        call    mn_pack_add
        ld      a, (mn_sec)
        srl     a
        ld      b, 0
        call    mn_pack_add
        ld      de, (mn_fdate)
        or      a
        ret
; mn_pack_add: hl += a << b.
mn_pack_add:
        push    hl
        ld      l, a
        ld      h, 0
        call    mn_shl16
        pop     de
        add     hl, de
        ret
mn_mt_zero:
        ld      hl, 0
        ld      de, 0
        or      a
        ret
mn_mdays:
        db      31, 28, 31, 30, 31, 30
        db      31, 31, 30, 31, 30, 31

; mn_leap: (mn_year) -> hl = 366 if leap else 365.
mn_leap:
        ld      hl, (mn_year)
        ld      a, l
        and     3
        jr      nz, mn_lp_no
        ; divisible by 4; century years need /400:
        ; in 1980..2107 only 2000 (leap) and 2100
        ld      hl, (mn_year)
        ld      de, 2100
        or      a
        sbc     hl, de
        jr      z, mn_lp_no
        ld      hl, 366
        ret
mn_lp_no:
        ld      hl, 365
        ret

; mn_div32: (mn_divd) 32-bit / (mn_divsor) 24-bit
; -> (mn_divq) quotient, (mn_divr) remainder.
; Shift-subtract, 32 iterations.
mn_div32:
        ld      hl, 0
        ld      (mn_divq), hl
        ld      (mn_divq + 2), hl
        ld      (mn_divr), hl
        ld      (mn_divr + 2), hl
        ld      a, 32
        ld      (mn_divn), a
mn_dv_lp:
        ; shift dividend left into remainder, then
        ; quotient <<= 1 (the subtraction test below
        ; sets bit 0, so shift first)
        ld      hl, mn_divd
        ld      b, 4
        call    mn_shlmem
        ld      hl, mn_divr
        ld      b, 3
        call    mn_shlmem1
        ld      hl, mn_divq
        ld      b, 4
        call    mn_shlmem
        ; if remainder >= divisor: subtract, q |= 1
        ld      a, (mn_divr + 2)
        ld      hl, mn_divsor + 2
        cp      (hl)
        jr      c, mn_dv_nx
        jr      nz, mn_dv_sub
        ld      hl, (mn_divr)
        ld      de, (mn_divsor)
        or      a
        sbc     hl, de
        jr      c, mn_dv_nx
mn_dv_sub:
        ld      hl, (mn_divr)
        ld      de, (mn_divsor)
        or      a
        sbc     hl, de
        ld      (mn_divr), hl
        ld      a, (mn_divr + 2)
        ld      hl, mn_divsor + 2
        sbc     a, (hl)
        ld      (mn_divr + 2), a
        ld      hl, mn_divq
        set     0, (hl)
mn_dv_nx:
        ld      a, (mn_divn)
        dec     a
        ld      (mn_divn), a
        jr      nz, mn_dv_lp
        ret

; --- PB fill ---
; mn_attr: mn_mode + mn_cand -> a = FS2 attr
; (bit0 directory, bit1 read-only when no write
; permission bit is set, bit2 hidden dotfile).
mn_attr:
        ld      c, 0
        ld      a, (mn_mode + 1)
        and     0f0h
        cp      040h
        jr      nz, mn_at_ro
        set     0, c
mn_at_ro:
        ld      a, (mn_mode)
        and     092h                    ; owner/group/other w
        jr      nz, mn_at_hid
        set     1, c
mn_at_hid:
        ld      a, (mn_cand)
        cp      '.'
        jr      nz, mn_at_done
        ld      a, (mn_candlen)
        cp      3
        jr      c, mn_at_dot
        jr      mn_at_set
mn_at_dot:
        cp      1
        jr      z, mn_at_done
        ld      a, (mn_cand + 1)
        cp      '.'
        jr      z, mn_at_done
mn_at_set:
        set     2, c
mn_at_done:
        ld      a, c
        ret

; mn_fill: (mn_fndino) + mn_cand -> PB start/size/
; load/mtime/attr + SYNENT, hl = SYNENT.  Directory
; start is the directory handle (inode, root 0);
; file start is the first data record (0 for an
; empty or fully sparse file).  Carry = corrupt.
mn_fill:
        call    mn_fnd_inode
        ret     c
        ld      a, (mn_mode + 1)
        and     0f0h
        cp      040h
        jr      z, mn_fl_dir
        ld      hl, 0
        ld      (mn_start), hl
        cp      0a0h
        jr      z, mn_fl_st              ; symlink itself:
                                        ; no data start
        ld      a, (mn_size)
        ld      hl, mn_size + 1
        or      (hl)
        inc     hl
        or      (hl)
        inc     hl
        or      (hl)
        jr      z, mn_fl_st
        ld      hl, 0
        call    mn_zone_at
        ret     c
        ld      a, h
        or      l
        jr      z, mn_fl_st
        call    mn_zone_rec
        ld      (mn_start), hl
        jr      mn_fl_st
mn_fl_dir:
        ld      hl, (mn_fndino)
        call    mn_handle
        ld      (mn_start), hl
mn_fl_st:
        ld      hl, (mn_start)
        ld      (FSMPB + PB_START), hl
        ld      hl, 0
        ld      (FSMPB + PB_START + 2), hl
        ld      hl, mn_size
        ld      de, FSMPB + PB_SIZE
        ld      bc, 4
        ldir
        ld      hl, 4000h
        ld      (FSMPB + PB_LOAD), hl
        call    mn_mtime
        ld      (FSMPB + PB_MTIME), hl
        ld      (FSMPB + PB_MTIME + 2), de
        call    mn_attr
        ld      (mn_attrv), a
        ld      (FSMPB + PB_ATTR), a
        ; synthetic entry
        ld      hl, SYNENT
        ld      b, 16
        ld      a, ' '
        call    mn_fillbuf
        ld      b, 16
        xor     a
        call    mn_fillbuf
        ld      a, (mn_candlen)
        cp      17
        jr      c, mn_fl_nlen
        ld      a, 16
mn_fl_nlen:
        or      a
        jr      z, mn_fl_attr
        ld      c, a
        ld      b, 0
        ld      hl, mn_cand
        ld      de, SYNENT
        ldir
mn_fl_attr:
        ld      a, (mn_attrv)
        ld      (SYNENT + 16), a
        ld      hl, 4000h
        ld      (SYNENT + 18), hl
        ld      hl, (mn_start)
        ld      (SYNENT + 20), hl
        ld      hl, mn_size
        ld      de, SYNENT + 24
        ld      bc, 4
        ldir
        ld      hl, FSMPB + PB_MTIME
        ld      de, SYNENT + 28
        ld      bc, 4
        ldir
        ld      hl, SYNENT
        or      a
        ret

        ENDIF
        IF      MNX_MODE = 0
; --- symlink target / path walk ---
; mn_target: INOCPY is a symlink inode -> mn_tgt
; NUL-terminated target, (mn_tgtlen).  Block-stored
; form (first zone in the data range) and inline
; form (target bytes in the zone-pointer area) are
; both read.  Carry = corrupt / too long.
mn_target:
        ld      a, (mn_size + 2)
        ld      hl, mn_size + 3
        or      (hl)
        jp      nz, mn_bad
        ld      hl, (mn_size)
        ld      a, h
        or      l
        jp      z, mn_bad
        ld      de, 101
        or      a
        sbc     hl, de
        jp      nc, mn_bad
        ld      hl, (mn_size)
        ld      (mn_tgtlen), hl
        ; raw first zone word (no validation yet: an
        ; inline target's first bytes are not a zone)
        call    mn_isv1
        jr      nz, mn_tg_z2
        ld      hl, (INOCPY + 14)
        jr      mn_tg_z
mn_tg_z2:
        ld      hl, (INOCPY + 24)
mn_tg_z:
        ld      (mn_tzone), hl
        call    mn_zone_ok
        jr      c, mn_tg_inline
        ld      hl, (mn_tzone)
        ld      a, h
        or      l
        jr      z, mn_tg_inline
        ; block form has every later zone slot zero;
        ; an inline target longer than the first slot
        ; leaves text there, so it is not mistaken
        ; for a block pointer
        call    mn_isv1
        jr      nz, mn_tg_chk2
        ld      hl, INOCPY + 16
        ld      b, 16
        jr      mn_tg_chk
mn_tg_chk2:
        ld      hl, INOCPY + 28
        ld      b, 36
mn_tg_chk:
        ld      a, (hl)
        or      a
        jr      nz, mn_tg_inline
        inc     hl
        djnz    mn_tg_chk
        ld      hl, (mn_tzone)
        call    mn_zone_rec
        ex      de, hl
        call    mn_rd_dir
        ret     c
        ld      hl, DIRBUF
        jr      mn_tg_copy
mn_tg_inline:
        call    mn_isv1
        jr      nz, mn_tg_in2
        ld      a, (mn_tgtlen)
        cp      19
        jp      nc, mn_bad
        ld      hl, INOCPY + 14
        jr      mn_tg_copy
mn_tg_in2:
        ld      a, (mn_tgtlen)
        cp      41
        jp      nc, mn_bad
        ld      hl, INOCPY + 24
mn_tg_copy:
        ld      de, mn_tgt
        ld      bc, (mn_tgtlen)
        ldir
        xor     a
        ld      (de), a
        ; validate: no control characters
        ld      hl, mn_tgt
        ld      bc, (mn_tgtlen)
        ld      a, c
        ld      b, a
mn_tg_vlp:
        ld      a, (hl)
        cp      021h
        jp      c, mn_bad
        cp      07fh
        jp      z, mn_bad
        inc     hl
        djnz    mn_tg_vlp
        or      a
        ret

; mn_walk: hl = path string (NUL or space
; terminated), (mn_dirino) = start directory,
; (mn_fflag) = follow a final symlink,
; (mn_ldepth) = symlink depth so far.  Out:
; (mn_fndino), (mn_parino), mn_comp/mn_cand of the
; last component.  Carry with (mn_werr) 0 = absent
; (parent/name valid), 1 = error.  Intermediate
; symlinks are always followed; splicing restarts
; the walk with target + remainder.
mn_walk:
        ld      de, mn_pbuf
        ld      b, 99
mn_w_cp:
        ld      a, (hl)
        or      a
        jr      z, mn_w_cpend
        cp      ' '
        jr      z, mn_w_cpend
        ld      (de), a
        inc     hl
        inc     de
        djnz    mn_w_cp
        jp      mn_w_err                ; path too long
mn_w_cpend:
        xor     a
        ld      (de), a
mn_w_restart:
        ld      hl, mn_pbuf
        ld      (mn_src), hl
        ld      a, (hl)
        cp      '/'
        jr      z, mn_w_abs
        cp      05ch
        jr      nz, mn_w_loop
mn_w_abs:
        ld      hl, 1
        ld      (mn_dirino), hl
mn_w_loop:
        ; skip separators
        ld      hl, (mn_src)
mn_w_skip:
        ld      a, (hl)
        cp      '/'
        jr      z, mn_w_skip1
        cp      05ch
        jr      nz, mn_w_comp
mn_w_skip1:
        inc     hl
        jr      mn_w_skip
mn_w_comp:
        ld      (mn_src), hl
        ld      a, (hl)
        or      a
        jr      nz, mn_w_extract
        ; no component: the directory itself
        ld      hl, (mn_dirino)
        ld      (mn_fndino), hl
        ld      (mn_parino), hl
        ld      a, '.'
        ld      (mn_comp), a
        ld      (mn_cand), a
        ld      a, 1
        ld      (mn_clen), a
        ld      (mn_candlen), a
        or      a
        ret
mn_w_extract:
        ld      de, mn_comp
        ld      c, 0
mn_w_exlp:
        ld      a, (hl)
        or      a
        jr      z, mn_w_exend
        cp      '/'
        jr      z, mn_w_exend
        cp      05ch
        jr      z, mn_w_exend
        call    mn_name_char
        jp      c, mn_w_err
        ld      a, c
        cp      60
        jp      nc, mn_w_err
        ld      a, (hl)
        ld      (de), a
        inc     hl
        inc     de
        inc     c
        jr      mn_w_exlp
mn_w_exend:
        ld      (mn_src), hl            ; at delimiter
        ld      a, c
        ld      (mn_clen), a
        ; intermediate? more non-separator text ahead
        xor     a
        ld      (mn_inter), a
mn_w_peek:
        ld      a, (hl)
        or      a
        jr      z, mn_w_lookup
        cp      '/'
        jr      z, mn_w_peek1
        cp      05ch
        jr      nz, mn_w_isinter
mn_w_peek1:
        inc     hl
        jr      mn_w_peek
mn_w_isinter:
        ld      a, 1
        ld      (mn_inter), a
mn_w_lookup:
        call    mn_lookup
        jr      nc, mn_w_found
        ld      hl, (mn_dirino)
        ld      (mn_parino), hl
        xor     a
        ld      (mn_werr), a
        scf
        ret
mn_w_found:
        call    mn_fnd_inode
        jp      c, mn_w_err
        ld      a, (mn_mode + 1)
        and     0f0h
        cp      0a0h
        jr      nz, mn_w_notlink
        ld      a, (mn_inter)
        or      a
        jr      nz, mn_w_splice
        ld      a, (mn_fflag)
        or      a
        jr      nz, mn_w_splice
        jr      mn_w_final
mn_w_notlink:
        ld      a, (mn_inter)
        or      a
        jr      z, mn_w_final
        ld      a, (mn_mode + 1)
        and     0f0h
        cp      040h
        jp      nz, mn_w_err             ; not a directory
        ld      hl, (mn_fndino)
        ld      (mn_dirino), hl
        jp      mn_w_loop
mn_w_final:
        ld      hl, (mn_dirino)
        ld      (mn_parino), hl
        or      a
        ret
mn_w_splice:
        ld      a, (mn_ldepth)
        inc     a
        ld      (mn_ldepth), a
        cp      9
        jp      nc, mn_w_err             ; symlink loop
        call    mn_target
        jp      c, mn_w_err
        ; mn_pbuf2 already holds the target (mn_tgt
        ; alias); append the remainder after it
        ld      hl, mn_pbuf2
        ld      bc, (mn_tgtlen)
        add     hl, bc
        ex      de, hl
        ld      hl, (mn_src)
        ld      a, (hl)
        or      a
        jr      z, mn_w_spend
        ; remainder starts with a separator; add one
        ; unless the target already ends with it
        dec     de
        ld      a, (de)
        inc     de
        cp      '/'
        jr      z, mn_w_sprem
        cp      05ch
        jr      z, mn_w_sprem
        ld      a, '/'
        ld      (de), a
        inc     de
mn_w_sprem:
        ld      hl, (mn_src)
        ld      a, (mn_tgtlen)
        ld      (mn_splen), a
mn_w_sprlp:
        ld      a, (hl)
        or      a
        jr      z, mn_w_spend
        ld      (de), a
        inc     hl
        inc     de
        ld      a, (mn_splen)
        inc     a
        ld      (mn_splen), a
        cp      98
        jp      nc, mn_w_err
        jr      mn_w_sprlp
mn_w_spend:
        xor     a
        ld      (de), a
        ld      hl, mn_pbuf2
        ld      de, mn_pbuf
        ld      bc, 100
        ldir
        ; relative target: start from the link parent
        ; (mn_dirino still holds it); absolute target
        ; is handled at restart
        jp      mn_w_restart
mn_w_err:
        ld      a, 1
        ld      (mn_werr), a
        scf
        ret

; mn_follow: (mn_fndino) + (mn_parino) -> follow a
; final symlink chain.  Carry = absent / error
; ((mn_werr) as mn_walk).
mn_follow:
        call    mn_fnd_inode
        jr      c, mn_fo_err
        ld      a, (mn_mode + 1)
        and     0f0h
        cp      0a0h
        jr      z, mn_fo_link
        or      a
        ret
mn_fo_link:
        call    mn_target
        jr      c, mn_fo_err
        ld      a, (mn_tgt)
        cp      '/'
        jr      z, mn_fo_root
        cp      05ch
        jr      z, mn_fo_root
        ld      hl, (mn_parino)
        ld      (mn_dirino), hl
        jr      mn_fo_walk
mn_fo_root:
        ld      hl, 1
        ld      (mn_dirino), hl
mn_fo_walk:
        ld      a, 1
        ld      (mn_fflag), a
        ld      (mn_ldepth), a
        ld      hl, mn_tgt
        jp      mn_walk
mn_fo_err:
        ld      a, 1
        ld      (mn_werr), a
        scf
        ret

; --- find / path entries ---
mn_find:
        call    mn_open
        ret     c
        call    mn_pb_comp
        ret     c
        ld      hl, (FSMPB + PB_DIR)
        call    mn_unhandle
        ld      (mn_dirino), hl
        ld      (mn_parino), hl
        call    mn_lookup
        ret     c
        call    mn_follow
        ret     c
        jp      mn_fill

; mn_path: PB+36 -> path string, PB+18 cwd handle
; in.  Out: PB name/parent/flag (bit0 exists, bit1
; directory, bit2 trailing slash) and start/size/
; load/attr/mtime when present.  Carry with A=0
; absent, A=1 error.
mn_path:
        call    mn_open
        jp      c, mn_pa_err
        ld      hl, (FSMPB + PB_PTR)
        ld      (mn_src), hl
        ; trailing slash pre-scan
        xor     a
        ld      (mn_trail), a
        ld      b, 0
mn_pa_scan:
        ld      a, (hl)
        or      a
        jr      z, mn_pa_scend
        cp      ' '
        jr      z, mn_pa_scend
        inc     hl
        inc     b
        jr      mn_pa_scan
mn_pa_scend:
        ld      a, b
        cp      2
        jr      c, mn_pa_pfx
        dec     hl
        ld      a, (hl)
        cp      '/'
        jr      z, mn_pa_trail
        cp      05ch
        jr      nz, mn_pa_pfx
mn_pa_trail:
        ld      a, 1
        ld      (mn_trail), a
mn_pa_pfx:
        ; drive prefix ?D<digit>: only FD0: is ours
        ld      hl, (mn_src)
        inc     hl
        ld      a, (hl)
        call    mn_upcase
        cp      'D'
        jr      nz, mn_pa_body
        inc     hl
        ld      a, (hl)
        cp      '0'
        jr      c, mn_pa_body
        cp      '9' + 1
        jr      nc, mn_pa_body
        inc     hl
        ld      a, (hl)
        cp      ':'
        jr      nz, mn_pa_body
        ld      hl, (mn_src)
        ld      a, (hl)
        call    mn_upcase
        cp      'F'
        jp      nz, mn_pa_err
        inc     hl
        inc     hl
        ld      a, (hl)
        cp      '0'
        jp      nz, mn_pa_err
        inc     hl
        inc     hl
        ld      (mn_src), hl
mn_pa_body:
        ld      hl, (FSMPB + PB_DIR)
        call    mn_unhandle
        ld      (mn_dirino), hl
        ld      a, 1
        ld      (mn_fflag), a
        xor     a
        ld      (mn_ldepth), a
        ld      hl, (mn_src)
        call    mn_walk
        jr      c, mn_pa_carry
        ; present: PB name/parent, then fill
        call    mn_pa_name
        ld      hl, (mn_parino)
        call    mn_handle
        ld      (FSMPB + PB_DIR), hl
        ld      hl, 0
        ld      (FSMPB + PB_DIR + 2), hl
        call    mn_fill
        jp      c, mn_pa_err
        ld      a, (FSMPB + PB_ATTR)
        and     1
        jr      nz, mn_pa_isdir
        ld      a, (mn_trail)
        or      a
        jr      nz, mn_pa_absent         ; file with /
        ld      a, 1
        ld      (FSMPB + PB_FLAG), a
        or      a
        ret
mn_pa_isdir:
        ld      a, (mn_trail)
        add     a, a
        add     a, a
        or      3
        ld      (FSMPB + PB_FLAG), a
        or      a
        ret
mn_pa_carry:
        ld      a, (mn_werr)
        or      a
        jp      nz, mn_pa_err
        call    mn_pa_name
        ld      hl, (mn_parino)
        call    mn_handle
        ld      (FSMPB + PB_DIR), hl
        ld      hl, 0
        ld      (FSMPB + PB_DIR + 2), hl
mn_pa_absent:
        ld      a, (mn_trail)
        add     a, a
        add     a, a
        ld      (FSMPB + PB_FLAG), a
        xor     a
        scf
        ret
mn_pa_err:
        ld      a, 1
        scf
        ret
; mn_pa_name: mn_comp -> PB name (16 B, truncated,
; space padded).
mn_pa_name:
        ld      hl, FSMPB + PB_NAME
        ld      b, 16
        ld      a, ' '
        call    mn_fillbuf
        ld      a, (mn_clen)
        cp      17
        jr      c, mn_pn_len
        ld      a, 16
mn_pn_len:
        or      a
        ret     z
        ld      c, a
        ld      b, 0
        ld      hl, mn_comp
        ld      de, FSMPB + PB_NAME
        ldir
        ret

; --- compat entries ---
; mn_clocate: PB name in the root, exact/folded
; then 10-character truncation fallback, final
; symlink followed.  Out (mn_fndino) + mn_cand.
mn_clocate:
        call    mn_open
        ret     c
        call    mn_pb_comp
        ret     c
        ld      hl, 1
        ld      (mn_dirino), hl
        ld      (mn_parino), hl
        call    mn_lookup
        jr      nc, mn_cl_follow
        ld      a, 2
        ld      (mn_fold), a
        ld      hl, 1
        ld      (mn_dirino), hl
        call    mn_scan
        ret     c
mn_cl_follow:
        jp      mn_follow

; mn_cfind: synthetic 16 B entry at DIRBUF+16
; (name 10 truncated / start / size / load).
mn_cfind:
        call    mn_clocate
        ret     c
        call    mn_fill
        ret     c
        ld      a, (FSMPB + PB_ATTR)
        and     1
        jp      nz, mn_bad              ; directory
        ld      a, (mn_size + 2)
        ld      hl, mn_size + 3
        or      (hl)
        jp      nz, mn_bad              ; over 64 KB
        ld      hl, DIRBUF + 16
        ld      b, 16
        xor     a
        call    mn_fillbuf
        ld      hl, DIRBUF + 16
        ld      b, 10
        ld      a, ' '
        call    mn_fillbuf
        ld      a, (mn_candlen)
        cp      11
        jr      c, mn_cf_nlen
        ld      a, 10
mn_cf_nlen:
        or      a
        jr      z, mn_cf_fields
        ld      c, a
        ld      b, 0
        ld      hl, mn_cand
        ld      de, DIRBUF + 16
        ldir
mn_cf_fields:
        ld      hl, (FSMPB + PB_START)
        ld      (DIRBUF + 26), hl
        ld      hl, (mn_size)
        ld      (DIRBUF + 28), hl
        ld      hl, 4000h
        ld      (DIRBUF + 30), hl
        ld      hl, DIRBUF + 16
        or      a
        ret

; mn_cload: load the PB root file to 4000h (or
; PB+30 when flag bit3), following the zone map;
; holes read as zeros.
mn_cload:
        ld      hl, (FSMPB + PB_LOAD)
        ld      (mn_ovr), hl
        ld      a, (FSMPB + PB_FLAG)
        ld      (mn_cflag), a
        call    mn_clocate
        ret     c
        call    mn_fill
        ret     c
        ld      a, (mn_mode + 1)
        and     0f0h
        cp      080h
        jp      nz, mn_bad              ; regular only
        ld      a, (mn_size + 2)
        ld      hl, mn_size + 3
        or      (hl)
        jp      nz, mn_bad
        ld      hl, 4000h
        ld      a, (mn_cflag)
        and     8
        jr      z, mn_cl_dst
        ld      hl, (mn_ovr)
mn_cl_dst:
        ld      (mn_ptr), hl
        ld      (FSMPB + PB_LOAD), hl
        ld      hl, (mn_size)
        ld      (mn_rem), hl
        ld      hl, 0
        ld      (mn_off), hl            ; byte offset
mn_cl_lp:
        ld      hl, (mn_rem)
        ld      a, h
        or      l
        ret     z
        ; zone index = offset >> (10 + logz)
        ld      hl, (mn_off)
        ld      a, (g_logz)
        add     a, 10
        ld      b, a
mn_cl_zsh:
        srl     h
        rr      l
        djnz    mn_cl_zsh
        call    mn_zone_at
        ret     c
        ld      (mn_zone), hl
        ; chunk = min(rem, 256)
        ld      hl, (mn_rem)
        ld      a, h
        or      a
        jr      nz, mn_cl_full
        ld      a, l
        ld      (mn_chunk), a
        jr      mn_cl_read
mn_cl_full:
        xor     a
        ld      (mn_chunk), a           ; 0 = 256
mn_cl_read:
        ld      hl, (mn_zone)
        ld      a, h
        or      l
        jr      z, mn_cl_hole
        call    mn_zone_rec
        ; record within zone: (offset>>8) & mask
        ld      a, (mn_off + 1)
        ld      c, a
        ld      a, (g_logz)
        ld      e, a
        ld      d, 0
        push    hl
        ld      hl, mn_masks
        add     hl, de
        ld      a, (hl)
        pop     hl
        and     c
        ld      e, a
        ld      d, 0
        add     hl, de
        ex      de, hl
        ld      a, (mn_chunk)
        or      a
        jr      nz, mn_cl_piece
        ld      hl, (mn_ptr)
        call    mn_rd_hl
        ret     c
        jr      mn_cl_adv
mn_cl_piece:
        call    mn_rd_dir
        ret     c
        ld      a, (mn_chunk)
        ld      c, a
        ld      b, 0
        ld      hl, DIRBUF
        ld      de, (mn_ptr)
        ldir
        jr      mn_cl_adv
mn_cl_hole:
        ld      hl, (mn_ptr)
        ld      a, (mn_chunk)
        ld      b, a
        xor     a
mn_cl_hz:
        ld      (hl), a
        inc     hl
        djnz    mn_cl_hz
mn_cl_adv:
        ld      a, (mn_chunk)
        or      a
        jr      nz, mn_cl_advn
        ld      hl, (mn_ptr)
        inc     h
        ld      (mn_ptr), hl
        ld      hl, (mn_off)
        inc     h
        ld      (mn_off), hl
        ld      hl, (mn_rem)
        dec     h
        ld      (mn_rem), hl
        jp      mn_cl_lp
mn_cl_advn:
        ld      e, a
        ld      d, 0
        ld      hl, (mn_ptr)
        add     hl, de
        ld      (mn_ptr), hl
        ld      hl, (mn_off)
        add     hl, de
        ld      (mn_off), hl
        ld      hl, 0
        ld      (mn_rem), hl
        jp      mn_cl_lp
        ENDIF

        IF      MNX_MODE = 1
; --- enum ---
; PB+18 directory handle, PB+36 buffer, PB+26
; capacity, PB+22 start index.  Out: PB+26 returned,
; PB+22 next or 0FFFFh, PB+1 bit0 more, PB+32 free
; 256 B units (zone bitmap).  Deleted slots, "."
; and ".." are excluded; symlinks list as
; themselves; entries whose inode is corrupt are
; skipped.  Names over 16 characters present
; truncated (see mnxmod.z80).
mn_enum:
        call    mn_open
        ret     c
        ld      hl, (FSMPB + PB_START)
        ld      (mn_skip), hl
        ld      (mn_startidx), hl
        ld      hl, (FSMPB + PB_SIZE)
        ld      (mn_cap), hl
        ld      hl, (FSMPB + PB_PTR)
        ld      (mn_buf), hl
        ld      hl, 0
        ld      (mn_out), hl
        ld      (mn_seen), hl
        ld      hl, (FSMPB + PB_DIR)
        call    mn_unhandle
        ld      (mn_dirino), hl
        ; validate the directory up front
        call    mn_inode
        ret     c
        ld      a, (mn_mode + 1)
        and     0f0h
        cp      040h
        jp      nz, mn_bad
        ld      hl, 0
        ld      (mn_eidx), hl
mn_en_lp:
        ld      hl, (mn_eidx)
        call    mn_dir_entry
        jr      c, mn_en_done
        ld      hl, (mn_eidx)
        inc     hl
        ld      (mn_eidx), hl
        ld      hl, (mn_fndino)
        ld      a, h
        or      l
        jr      z, mn_en_lp
        ld      a, (mn_cand)
        cp      '.'
        jr      nz, mn_en_elig
        ld      a, (mn_candlen)
        cp      1
        jr      z, mn_en_lp
        cp      2
        jr      nz, mn_en_elig
        ld      a, (mn_cand + 1)
        cp      '.'
        jr      z, mn_en_lp
mn_en_elig:
        ld      hl, (mn_skip)
        ld      a, h
        or      l
        jr      z, mn_en_take
        dec     hl
        ld      (mn_skip), hl
        jr      mn_en_count
mn_en_take:
        ld      hl, (mn_out)
        ld      de, (mn_cap)
        or      a
        sbc     hl, de
        jr      nc, mn_en_count
        call    mn_fill
        jr      c, mn_en_lp             ; corrupt: skip
        ld      hl, SYNENT
        ld      de, (mn_buf)
        ld      bc, 32
        ldir
        ld      (mn_buf), de
        ld      hl, (mn_out)
        inc     hl
        ld      (mn_out), hl
mn_en_count:
        ld      hl, (mn_seen)
        inc     hl
        ld      (mn_seen), hl
        jr      mn_en_lp
mn_en_done:
        ld      hl, (mn_out)
        ld      (FSMPB + PB_SIZE), hl
        ld      hl, 0
        ld      (FSMPB + PB_SIZE + 2), hl
        ld      (FSMPB + PB_START + 2), hl
        xor     a
        ld      (FSMPB + PB_FLAG), a
        ld      hl, (mn_seen)
        ld      de, (mn_out)
        or      a
        sbc     hl, de
        jr      z, mn_en_end
        ld      hl, (mn_out)
        ld      de, (mn_cap)
        or      a
        sbc     hl, de
        jr      c, mn_en_end
        ld      a, 1
        ld      (FSMPB + PB_FLAG), a
        ld      hl, (mn_startidx)
        ld      de, (mn_out)
        add     hl, de
        ld      (FSMPB + PB_START), hl
        jr      mn_en_free
mn_en_end:
        ld      hl, 0ffffh
        ld      (FSMPB + PB_START), hl
mn_en_free:
        jp      mn_free_rec

; mn_free_rec: count clear zone-bitmap bits (bit i,
; i >= 1, is zone firstdata+i-1) -> PB+32 free
; 256 B units.
mn_free_rec:
        ld      hl, 0
        ld      (mn_free), hl
        ld      (mn_bitidx), hl
        ; zmap starts at block 2 + imap
        ld      hl, 2
        ld      de, (g_imap)
        add     hl, de
        add     hl, hl
        add     hl, hl
        ld      (mn_rec), hl
        ld      hl, (g_zmap)
        add     hl, hl
        add     hl, hl
        ld      (mn_nrec), hl
mn_fr_rec:
        ld      hl, (mn_nrec)
        ld      a, h
        or      l
        jr      z, mn_fr_done
        dec     hl
        ld      (mn_nrec), hl
        ld      de, (mn_rec)
        ld      hl, IDXBUF
        call    mn_rd_hl
        ret     c
        ld      hl, (mn_rec)
        inc     hl
        ld      (mn_rec), hl
        ld      hl, IDXBUF
        ld      (mn_bptr), hl
        ld      a, 0
        ld      (mn_bcnt), a            ; 256 bytes
mn_fr_byte:
        ld      hl, (mn_bptr)
        ld      a, (hl)
        ld      (mn_bval), a
        inc     hl
        ld      (mn_bptr), hl
        ld      a, 8
        ld      (mn_bitcnt), a
mn_fr_bit:
        ld      hl, (mn_bitidx)
        ld      a, h
        or      l
        jr      z, mn_fr_skip            ; bit 0 is dummy
        ; bit i valid while i <= zones - firstdata
        ld      hl, (g_zones)
        ld      de, (g_first)
        or      a
        sbc     hl, de
        ld      de, (mn_bitidx)
        or      a
        sbc     hl, de
        jr      c, mn_fr_done           ; past the end
        ld      a, (mn_bval)
        and     1
        jr      nz, mn_fr_skip
        ld      hl, (mn_free)
        inc     hl
        ld      (mn_free), hl
mn_fr_skip:
        ld      a, (mn_bval)
        srl     a
        ld      (mn_bval), a
        ld      hl, (mn_bitidx)
        inc     hl
        ld      (mn_bitidx), hl
        ld      a, (mn_bitcnt)
        dec     a
        ld      (mn_bitcnt), a
        jr      nz, mn_fr_bit
        ld      a, (mn_bcnt)
        dec     a
        ld      (mn_bcnt), a
        jr      nz, mn_fr_byte
        jp      mn_fr_rec
mn_fr_done:
        ld      hl, (mn_free)
        ld      a, (g_logz)
        add     a, 2
        ld      b, a
mn_fr_sh:
        add     hl, hl
        djnz    mn_fr_sh
        ld      (FSMPB + PB_MTIME), hl
        ld      hl, 0
        ld      (FSMPB + PB_MTIME + 2), hl
        or      a
        ret
        ENDIF

        IF      MNX_MODE > 1
; --- write side (MNXWRT/MNXCMT/MNXDEL/MNXMKL/
; MNXFMT/MNXRB) ---
; Overwrite is copy-on-write: ALLOC reserves a
; contiguous zone run (marked in the zone bitmap at
; once, so an abandoned reservation is recovered by
; REBUILD's bitmap recompute) and the caller streams
; records into it; COMMIT builds a fresh inode over
; the run, swaps the directory entry, frees the run
; tail and drops the old inode (a hard link to the
; old content keeps it: the link is broken, as in
; FS1 ver.1).  Pending state is in PB+43: 'M',
; run start zone, reserved zones, old inode; the
; name and parent stay in PB+2/+18 (the PB must not
; be destroyed between ALLOC and COMMIT, spec
; 3.7.2).  New files are mode 0100644 (0100444 with
; PB attr bit1), directories 040755 (040555);
; overwriting preserves the old mode/uid/gid.
; Times stamp from the RTC as epoch seconds
; (1980-01-01 when no clock).  Writing through a
; symlink or over a directory is refused.
C_DWRITE        equ     IOCS_BASE + 3 * 16
C_RTGET         equ     IOCS_BASE + 3 * 22

mn_wr_dir:
        IF      MNX_MODE = 7
        ld      a, (FSMPB)              ; rebuild loops
        ld      b, a                    ; clobber b (drive)
        ENDIF
        ld      hl, DIRBUF
        jp      C_DWRITE
mn_rd_idx:
        ld      hl, IDXBUF
        jp      C_DREAD
mn_wr_idx:
        ld      hl, IDXBUF
        jp      C_DWRITE
; mn_zero_dirbuf: DIRBUF = 256 zero bytes.
mn_zero_dirbuf:
        ld      hl, DIRBUF
        ld      b, 0
        xor     a
mn_zd_lp:
        ld      (hl), a
        inc     hl
        djnz    mn_zd_lp
        ret

        IF      MNX_MODE > 1 AND MNX_MODE < 6
; --- bitmaps ---
; mn_bm_rec: (mn_bmstart) bitmap start block,
; hl = bit -> de = record, a = byte offset in the
; record, c = bit mask.  (mn_bit) = bit.
mn_bm_rec:
        ld      (mn_bit), hl
        ld      b, 3
mn_br_sh:
        srl     h
        rr      l
        djnz    mn_br_sh
        ld      a, l
        ld      (mn_bmoff), a
        ld      e, h
        ld      d, 0
        ld      hl, (mn_bmstart)
        add     hl, hl
        add     hl, hl
        add     hl, de
        ex      de, hl
        ld      a, (mn_bit)
        and     7
        ld      b, a
        ld      a, 1
        inc     b
mn_br_mask:
        dec     b
        jr      z, mn_br_done
        add     a, a
        jr      mn_br_mask
mn_br_done:
        ld      c, a
        ld      a, (mn_bmoff)
        ret
; mn_bm_bit: hl = bit, a = op (0 test -> a = 0/1,
; 1 set, 2 clear).  Carry = I/O error.
mn_bm_bit:
        ld      (mn_bmop), a
        call    mn_bm_rec
        ld      (mn_bmrec), de
        ld      a, c
        ld      (mn_bmmask), a
        call    mn_rd_idx
        ret     c
        ld      a, (mn_bmoff)
        ld      e, a
        ld      d, 0
        ld      hl, IDXBUF
        add     hl, de
        ld      a, (mn_bmmask)
        and     (hl)
        ld      b, a
        ld      a, (mn_bmop)
        or      a
        jr      z, mn_bb_test
        cp      1
        jr      z, mn_bb_set
        ld      a, (mn_bmmask)
        cpl
        and     (hl)
        ld      (hl), a
        jr      mn_bb_wr
mn_bb_set:
        ld      a, (mn_bmmask)
        or      (hl)
        ld      (hl), a
mn_bb_wr:
        ld      de, (mn_bmrec)
        jr      mn_wr_idx
mn_bb_test:
        ld      a, b
        or      a
        ret     z
        ld      a, 1
        ret
        IF      MNX_MODE = 3 OR MNX_MODE = 5
; mn_bm_alloc: (mn_bmstart)/(mn_bmmax) -> hl = first
; clear bit in 1..max, set.  Carry = none / I/O.
mn_bm_alloc:
        ld      hl, 1
        ld      (mn_bit), hl
mn_ba_lp:
        ld      hl, (mn_bit)
        ld      de, (mn_bmmax)
        or      a
        sbc     hl, de
        jr      c, mn_ba_go
        jr      z, mn_ba_go
        jp      mn_bad
mn_ba_go:
        ld      hl, (mn_bit)
        xor     a
        call    mn_bm_bit
        ret     c
        or      a
        jr      nz, mn_ba_nx
        ld      hl, (mn_bit)
        ld      a, 1
        call    mn_bm_bit
        ret     c
        ld      hl, (mn_bit)
        or      a
        ret
mn_ba_nx:
        ld      hl, (mn_bit)
        inc     hl
        ld      (mn_bit), hl
        jr      mn_ba_lp
        ENDIF
        IF      MNX_MODE = 2 OR MNX_MODE = 3
; mn_bm_range: hl = start bit, de = count,
; a = op (1 set / 2 clear), (mn_bmstart) set.
mn_bm_range:
        ld      (mn_bit), hl
        ld      (mn_cnt), de
        ld      (mn_bmop), a
mn_bgr_lp:
        ld      hl, (mn_cnt)
        ld      a, h
        or      l
        ret     z
        ld      hl, (mn_bit)
        ld      a, (mn_bmop)
        call    mn_bm_bit
        ret     c
        ld      hl, (mn_bit)
        inc     hl
        ld      (mn_bit), hl
        ld      hl, (mn_cnt)
        dec     hl
        ld      (mn_cnt), hl
        jr      mn_bgr_lp
        ENDIF
; mn_zmap_start: (mn_bmstart) = zone bitmap block.
mn_zmap_start:
        ld      hl, 2
        ld      de, (g_imap)
        add     hl, de
        ld      (mn_bmstart), hl
        ret
        ENDIF
        IF      MNX_MODE = 3 OR MNX_MODE = 5
; mn_alloc_zone: -> hl = zone, marked used.
mn_alloc_zone:
        call    mn_zmap_start
        ld      hl, (g_zones)
        ld      de, (g_first)
        or      a
        sbc     hl, de
        ld      (mn_bmmax), hl
        call    mn_bm_alloc
        ret     c
        ld      de, (g_first)
        add     hl, de
        dec     hl
        or      a
        ret
        ENDIF
        IF      MNX_MODE = 3 OR MNX_MODE = 4
; mn_free_zone: hl = zone -> clear its bit (0 = hole,
; nothing).  Carry = corrupt / I/O.
mn_free_zone:
        call    mn_zone_ok
        ret     c
        ld      a, h
        or      l
        ret     z
        ld      de, (g_first)
        or      a
        sbc     hl, de
        inc     hl
        push    hl
        call    mn_zmap_start
        pop     hl
        ld      a, 2
        jp      mn_bm_bit
        ENDIF
        IF      MNX_MODE = 3 OR MNX_MODE = 5
; mn_zero_zone: hl = zone -> zero all its records.
mn_zero_zone:
        call    mn_zone_rec
        ld      (mn_rec), hl
        ld      a, (g_logz)
        ld      b, a
        ld      a, 4
        inc     b
mn_zz_cnt:
        dec     b
        jr      z, mn_zz_go
        add     a, a
        jr      mn_zz_cnt
mn_zz_go:
        ld      (mn_cnt), a
        xor     a
        ld      (mn_cnt + 1), a
        call    mn_zero_dirbuf
mn_zz_lp:
        ld      de, (mn_rec)
        call    mn_wr_dir
        ret     c
        ld      hl, (mn_rec)
        inc     hl
        ld      (mn_rec), hl
        ld      hl, (mn_cnt)
        dec     hl
        ld      (mn_cnt), hl
        ld      a, h
        or      l
        jr      nz, mn_zz_lp
        or      a
        ret

        ENDIF
        IF      (MNX_MODE > 2 AND MNX_MODE < 6) OR MNX_MODE = 7
; --- inode writeback / fields ---
; mn_zero_inocpy: INOCPY = isz zero bytes.
mn_zero_inocpy:
        ld      hl, INOCPY
        ld      a, (g_isz)
        ld      b, a
        xor     a
mn_zi_lp:
        ld      (hl), a
        inc     hl
        djnz    mn_zi_lp
        ret
; mn_inode_write: INOCPY -> (mn_curino) slot.
mn_inode_write:
        call    mn_ino_rec
        ld      (mn_bmrec), de
        call    mn_rd_dir
        ret     c
        ld      a, (mn_off)
        ld      e, a
        ld      d, 0
        ld      hl, DIRBUF
        add     hl, de
        ex      de, hl
        ld      hl, INOCPY
        ld      a, (g_isz)
        ld      c, a
        ld      b, 0
        ldir
        ld      de, (mn_bmrec)
        jp      mn_wr_dir
        ENDIF
        IF      MNX_MODE = 3 OR MNX_MODE = 5
; mn_alloc_inode: -> hl = new inode (imap bit set,
; INOCPY zeroed, (mn_curino) set).  The caller fills
; and writes back; on later failure the inode leaks
; until REBUILD.
mn_alloc_inode:
        ld      hl, 2
        ld      (mn_bmstart), hl
        ld      hl, (g_ninodes)
        ld      (mn_bmmax), hl
        call    mn_bm_alloc
        ret     c
        ld      (mn_curino), hl
        push    hl
        call    mn_zero_inocpy
        pop     hl
        or      a
        ret
        ENDIF
        IF      MNX_MODE = 3 OR MNX_MODE = 4
; mn_free_inode: (mn_curino) -> zeroed writeback +
; imap bit clear.
mn_free_inode:
        call    mn_zero_inocpy
        call    mn_inode_write
        ret     c
        ld      hl, 2
        ld      (mn_bmstart), hl
        ld      hl, (mn_curino)
        ld      a, 2
        jp      mn_bm_bit
        ENDIF
        IF      MNX_MODE = 3 OR MNX_MODE = 5
; mn_nlinks_set: a = count -> INOCPY.
mn_nlinks_set:
        ld      c, a
        call    mn_isv1
        jr      nz, mn_ns_2
        ld      a, c
        ld      (INOCPY + 13), a
        ret
mn_ns_2:
        ld      a, c
        ld      (INOCPY + 2), a
        xor     a
        ld      (INOCPY + 3), a
        ret
        ENDIF
        IF      MNX_MODE > 2 AND MNX_MODE < 6
; mn_nlinks_add: a = 1 / 0FFh -> INOCPY count += a;
; a = 0 iff the new count is 0.  Carry = overflow /
; underflow.
mn_nlinks_add:
        ld      c, a
        call    mn_isv1
        jr      nz, mn_na_2
        ld      a, c
        cp      1
        jr      z, mn_na_v1inc
        ld      a, (INOCPY + 13)
        or      a
        jp      z, mn_bad               ; 0 - 1 underflow
        dec     a
        ld      (INOCPY + 13), a
        ret                             ; a = new count
mn_na_v1inc:
        ld      a, (INOCPY + 13)
        inc     a
        jp      z, mn_bad               ; 255 + 1 overflow
        ld      (INOCPY + 13), a
        ret                             ; a = new count
mn_na_2:
        ld      hl, (INOCPY + 2)
        ld      a, c
        cp      1
        jr      z, mn_na_inc
        ld      a, h
        or      l
        jp      z, mn_bad
        dec     hl
        jr      mn_na_st
mn_na_inc:
        inc     hl
        ld      a, h
        or      l
        jp      z, mn_bad
mn_na_st:
        ld      (INOCPY + 2), hl
        ld      a, h
        or      l
        ret
        ENDIF
        IF      MNX_MODE = 3
; mn_size_set_pb: INOCPY size = PB size.
mn_size_set_pb:
        call    mn_isv1
        ld      de, INOCPY + 4
        jr      z, mn_ss_go
        ld      de, INOCPY + 8
mn_ss_go:
        ld      hl, FSMPB + PB_SIZE
        ld      bc, 4
        ldir
        ret
        ENDIF
        IF      (MNX_MODE > 2 AND MNX_MODE < 6) OR MNX_MODE = 7
; mn_size_add: a = amount -> INOCPY size += a.
mn_size_add:
        ld      c, a
        call    mn_isv1
        ld      hl, INOCPY + 4
        jr      z, mn_sa_go
        ld      hl, INOCPY + 8
mn_sa_go:
        ld      a, (hl)
        add     a, c
        ld      (hl), a
        ret     nc
        inc     hl
        inc     (hl)
        ret     nz
        inc     hl
        inc     (hl)
        ret     nz
        inc     hl
        inc     (hl)
        ret
        ENDIF
        IF      MNX_MODE = 3 OR MNX_MODE = 5
; mn_times_set: INOCPY atime/mtime/ctime = mn_epoch
; (v1: mtime only).  mn_ctime_set: ctime only
; (v1: nothing; its single time field is mtime).
mn_times_set:
        call    mn_isv1
        jr      nz, mn_ts_2
        ld      hl, mn_epoch
        ld      de, INOCPY + 8
        ld      bc, 4
        ldir
        ret
mn_ts_2:
        ld      hl, mn_epoch
        ld      de, INOCPY + 12
        ld      bc, 4
        ldir
        ld      hl, INOCPY + 12
        ld      de, INOCPY + 16
        ld      bc, 8
        ldir
        ret
mn_ctime_set:
        call    mn_isv1
        ret     z
        ld      hl, mn_epoch
        ld      de, INOCPY + 20
        ld      bc, 4
        ldir
        ret
        ENDIF
        IF      MNX_MODE = 3 OR MNX_MODE = 5 OR MNX_MODE = 6
; mn_now: mn_epoch = RTC epoch seconds (the RTC
; reading taken as UTC), 1980-01-01 with no clock.
mn_now:
        ld      hl, mn_rtbuf
        call    C_RTGET
        jp      c, mn_now_def
        ld      hl, mn_rtbuf
        ld      de, mn_rtlim
        ld      b, 6
mn_now_val:
        ld      a, (de)
        cp      (hl)
        jp      c, mn_now_def
        jp      z, mn_now_def
        inc     hl
        inc     de
        djnz    mn_now_val
        ld      a, (mn_rtbuf + 1)
        or      a
        jp      z, mn_now_def
        ld      a, (mn_rtbuf + 2)
        or      a
        jp      z, mn_now_def
        ; days = 10957 + yy*365 + (yy+3)/4 + yday
        ld      hl, 10957
        ld      a, (mn_rtbuf)
        ld      b, a
        or      a
        jr      z, mn_now_leap
        ld      de, 365
mn_now_yy:
        add     hl, de
        djnz    mn_now_yy
mn_now_leap:
        ld      a, (mn_rtbuf)
        add     a, 3
        srl     a
        srl     a
        ld      e, a
        ld      d, 0
        add     hl, de
        ld      a, (mn_rtbuf + 1)
        dec     a
        jr      z, mn_now_mdone
        ld      b, a
        ld      de, mn_mdays2
mn_now_mlp:
        push    bc
        ld      a, (de)
        ld      c, a
        ld      b, 0
        add     hl, bc
        inc     de
        pop     bc
        djnz    mn_now_mlp
mn_now_mdone:
        ld      a, (mn_rtbuf + 2)
        dec     a
        ld      e, a
        ld      d, 0
        add     hl, de
        ld      (mn_days2), hl
        ld      a, (mn_rtbuf + 1)
        cp      3
        jr      c, mn_now_secs
        ld      a, (mn_rtbuf)
        and     3
        jr      nz, mn_now_secs
        ld      hl, (mn_days2)
        inc     hl
        ld      (mn_days2), hl
mn_now_secs:
        ld      hl, 0
        ld      (mn_epoch), hl
        ld      (mn_epoch + 2), hl
        ; days*86400, hour*3600, min*60, sec: shift
        ; tables (86400 = 2^16+2^14+2^12+2^8+2^7 etc.)
        ld      hl, (mn_days2)
        ld      (mn_tmp), hl
        ld      hl, mn_sh_days
        call    mn_now_shifts
        ld      a, (mn_rtbuf + 3)
        call    mn_now_val2
        ld      hl, mn_sh_hour
        call    mn_now_shifts
        ld      a, (mn_rtbuf + 4)
        call    mn_now_val2
        ld      hl, mn_sh_min
        call    mn_now_shifts
        ld      a, (mn_rtbuf + 5)
        ld      l, a
        ld      h, 0
        xor     a
        jr      mn_add_shift
mn_now_val2:
        ld      l, a
        ld      h, 0
        ld      (mn_tmp), hl
        ret
mn_now_shifts:
        ld      a, (hl)
        inc     hl
        cp      0ffh
        ret     z
        push    hl
        push    af
        ld      hl, (mn_tmp)
        pop     af
        call    mn_add_shift
        pop     hl
        jr      mn_now_shifts
mn_now_def:
        ld      hl, 0a600h
        ld      (mn_epoch), hl
        ld      hl, 012ceh
        ld      (mn_epoch + 2), hl
        ret
mn_rtlim:
        db      100, 13, 32, 24, 60, 60
mn_mdays2:
        db      31, 28, 31, 30, 31, 30
        db      31, 31, 30, 31, 30
mn_sh_days:
        db      16, 14, 12, 8, 7, 0ffh
mn_sh_hour:
        db      11, 10, 9, 4, 0ffh
mn_sh_min:
        db      5, 4, 3, 2, 0ffh
; mn_add_shift: mn_epoch += hl << a.
mn_add_shift:
        ld      (mn_shift), a
        ld      (mn_tmp4), hl
        ld      hl, 0
        ld      (mn_tmp4 + 2), hl
        ld      a, (mn_shift)
        or      a
        jr      z, mn_as_add
        ld      b, a
mn_as_sh:
        push    bc
        ld      hl, mn_tmp4
        ld      b, 4
        call    mn_shlmem
        pop     bc
        djnz    mn_as_sh
mn_as_add:
        ld      hl, (mn_epoch)
        ld      de, (mn_tmp4)
        add     hl, de
        ld      (mn_epoch), hl
        ld      hl, (mn_epoch + 2)
        ld      de, (mn_tmp4 + 2)
        adc     hl, de
        ld      (mn_epoch + 2), hl
        ret
        ENDIF
        IF      MNX_MODE = 3 OR MNX_MODE = 5
; mn_zone_set: a = slot, hl = zone -> INOCPY slot.
mn_zone_set:
        ld      (mn_tmp), hl
        call    mn_slot_addr
        ex      de, hl
        ld      hl, (mn_tmp)
        ld      a, l
        ld      (de), a
        inc     de
        ld      a, h
        ld      (de), a
        call    mn_isv1
        ret     z
        inc     de
        xor     a
        ld      (de), a
        inc     de
        ld      (de), a
        ret

        ENDIF
        IF      MNX_MODE = 2 OR MNX_MODE = 3 OR MNX_MODE = 4 OR MNX_MODE = 7
; mn_ppb_set: (mn_ppb) = pointers per indirect block.
mn_ppb_set:
        ld      de, 256
        call    mn_isv1
        jr      nz, mn_pp_st
        ld      de, 512
mn_pp_st:
        ld      (mn_ppb), de
        ret
        ENDIF
        IF      MNX_MODE = 3
; mn_ensure_ind: a = slot (7/8) -> hl = indirect
; zone, allocating and zeroing it when the slot is 0
; (INOCPY updated in memory; caller writes back).
mn_ensure_ind:
        ld      (mn_slot), a
        call    mn_zone_ptr
        ret     c
        ld      a, h
        or      l
        ret     nz
        call    mn_alloc_zone
        ret     c
        ld      (mn_tmp), hl
        call    mn_zero_zone
        ret     c
        ld      a, (mn_slot)
        ld      hl, (mn_tmp)
        call    mn_zone_set
        ld      hl, (mn_tmp)
        or      a
        ret
; mn_ind_set: hl = indirect zone, (mn_eidx2) = entry
; index, de = value zone.
mn_ind_set:
        ld      (mn_tmp), de
        push    hl
        call    mn_zone_ok
        pop     hl
        ret     c
        ld      de, (mn_eidx2)
        call    mn_ind_rec
        ret     c
        ex      de, hl
        ld      hl, (mn_tmp)
        ld      a, l
        ld      (de), a
        inc     de
        ld      a, h
        ld      (de), a
        call    mn_isv1
        jr      z, mn_is_wr
        inc     de
        xor     a
        ld      (de), a
        inc     de
        ld      (de), a
mn_is_wr:
        ld      de, (mn_bmrec)
        jp      mn_wr_idx
; mn_set_zone_at: INOCPY = (mn_curino) inode,
; hl = logical zone index, de = zone.  Indirect
; blocks are allocated and zeroed as needed; INOCPY
; is updated in memory (caller writes back).
mn_set_zone_at:
        ld      (mn_zone2), de
        call    mn_decomp
        ret     c
        or      a
        jr      z, mn_sza_direct
        cp      1
        jr      z, mn_sza_single
        ld      a, 8
        call    mn_ensure_ind
        ret     c
        ld      (mn_indzone), hl
        ld      de, (mn_outer)
        call    mn_ind_entry
        ret     c
        ld      a, h
        or      l
        jr      nz, mn_sza_setinner
        call    mn_alloc_zone
        ret     c
        ld      (mn_innerzone), hl
        call    mn_zero_zone
        ret     c
        ld      hl, (mn_indzone)
        ld      de, (mn_outer)
        ld      (mn_eidx2), de
        ld      de, (mn_innerzone)
        call    mn_ind_set
        ret     c
        ld      hl, (mn_innerzone)
mn_sza_setinner:
        ld      de, (mn_inner)
        ld      (mn_eidx2), de
        ld      de, (mn_zone2)
        jp      mn_ind_set
mn_sza_single:
        ld      a, 7
        call    mn_ensure_ind
        ret     c
        ld      de, (mn_idx)
        ld      (mn_eidx2), de
        ld      de, (mn_zone2)
        jp      mn_ind_set
mn_sza_direct:
        ld      a, l
        ld      hl, (mn_zone2)
        jp      mn_zone_set
        ENDIF
        IF      MNX_MODE = 3 OR MNX_MODE = 4 OR MNX_MODE = 7
; mn_free_one: hl = zone (0 = hole).  Commit/delete
; clear its bitmap bit; rebuild (mn_freemode 2)
; marks the buffer bitmap at (mn_rbbuf), refusing a
; double reference (freemode 0 = validate only).
mn_free_one:
        ld      a, h
        or      l
        ret     z
        call    mn_zone_ok
        ret     c
        IF      MNX_MODE = 7
        ld      a, (mn_freemode)
        or      a
        ret     z
        cp      1
        jp      z, mn_bad               ; rebuild never frees
        ld      de, (g_first)
        or      a
        sbc     hl, de
        inc     hl
        ld      (mn_bit), hl
        ld      b, 3
mn_fo_sh:
        srl     h
        rr      l
        djnz    mn_fo_sh
        ld      de, (mn_rbbuf)
        add     hl, de
        ld      a, (mn_bit)
        and     7
        ld      b, a
        ld      a, 1
        inc     b
mn_fo_mask:
        dec     b
        jr      z, mn_fo_test
        add     a, a
        jr      mn_fo_mask
mn_fo_test:
        ld      c, a
        and     (hl)
        jp      nz, mn_bad
        ld      a, c
        or      (hl)
        ld      (hl), a
        or      a
        ret
        ELSE
        jp      mn_free_zone
        ENDIF
; mn_free_ind: hl = indirect zone -> free its
; entries, then itself (0 = nothing).
mn_free_ind:
        ld      (mn_indzone2), hl
        ld      a, h
        or      l
        ret     z
        call    mn_zone_ok
        ret     c
        ld      hl, 0
        ld      (mn_eidx2), hl
mn_fi_lp:
        ld      hl, (mn_eidx2)
        ld      de, (mn_ppb)
        or      a
        sbc     hl, de
        jr      nc, mn_fi_done
        ld      hl, (mn_indzone2)
        ld      de, (mn_eidx2)
        call    mn_ind_entry
        ret     c
        call    mn_free_one
        ret     c
        ld      hl, (mn_eidx2)
        inc     hl
        ld      (mn_eidx2), hl
        jr      mn_fi_lp
mn_fi_done:
        ld      hl, (mn_indzone2)
        jr      mn_free_one
; mn_free_tree: INOCPY inode -> free (or validate /
; mark, by mn_freemode) every data and indirect
; zone.  A symlink's inline target holds no zone;
; its block form holds one.  Triple indirect (v2
; slot 9) is corrupt on this medium.
mn_free_tree:
        call    mn_ppb_set
        ld      a, (mn_mode + 1)
        and     0f0h
        cp      0a0h
        jr      z, mn_ft_link
        call    mn_isv1
        jr      z, mn_ft_direct
        ld      a, 9
        call    mn_zone_ptr
        ret     c
        ld      a, h
        or      l
        jp      nz, mn_bad
mn_ft_direct:
        xor     a
        ld      (mn_slot), a
mn_ft_dlp:
        ld      a, (mn_slot)
        cp      7
        jr      nc, mn_ft_single
        call    mn_zone_ptr
        ret     c
        call    mn_free_one
        ret     c
        ld      a, (mn_slot)
        inc     a
        ld      (mn_slot), a
        jr      mn_ft_dlp
mn_ft_single:
        ld      a, 7
        call    mn_zone_ptr
        ret     c
        call    mn_free_ind
        ret     c
        ld      a, 8
        call    mn_zone_ptr
        ret     c
        ld      (mn_indzone), hl
        ld      a, h
        or      l
        ret     z
        call    mn_zone_ok
        ret     c
        ld      hl, 0
        ld      (mn_outer), hl
mn_ft_olp:
        ld      hl, (mn_outer)
        ld      de, (mn_ppb)
        or      a
        sbc     hl, de
        jr      nc, mn_ft_odone
        ld      hl, (mn_indzone)
        ld      de, (mn_outer)
        call    mn_ind_entry
        ret     c
        call    mn_free_ind
        ret     c
        ld      hl, (mn_outer)
        inc     hl
        ld      (mn_outer), hl
        jr      mn_ft_olp
mn_ft_odone:
        ld      hl, (mn_indzone)
        jp      mn_free_one
mn_ft_link:
        ; block form: first zone in range, rest zero
        call    mn_isv1
        jr      nz, mn_ft_l2
        ld      hl, (INOCPY + 14)
        ld      (mn_tmp), hl
        ld      hl, INOCPY + 16
        ld      b, 16
        jr      mn_ft_lchk
mn_ft_l2:
        ld      hl, (INOCPY + 24)
        ld      (mn_tmp), hl
        ld      hl, INOCPY + 28
        ld      b, 36
mn_ft_lchk:
        ld      a, (hl)
        or      a
        jr      nz, mn_ft_inline
        inc     hl
        djnz    mn_ft_lchk
        ld      hl, (mn_tmp)
        call    mn_zone_ok
        jr      c, mn_ft_inline
        ld      hl, (mn_tmp)
        ld      a, h
        or      l
        jr      z, mn_ft_inline
        jp      mn_free_one
mn_ft_inline:
        ; inline target: size must fit the slot area
        ld      a, (mn_size + 1)
        ld      hl, mn_size + 2
        or      (hl)
        inc     hl
        or      (hl)
        jp      nz, mn_bad
        call    mn_isv1
        ld      a, (mn_size)
        jr      nz, mn_ft_in2
        cp      19
        jp      nc, mn_bad
        or      a
        ret
mn_ft_in2:
        cp      41
        jp      nc, mn_bad
        or      a
        ret
        ENDIF
        IF      MNX_MODE = 3 OR MNX_MODE = 4
; mn_drop_inode: (mn_oldino) -> nlinks--, freeing
; the tree and inode at zero, else ctime writeback.
mn_drop_inode:
        ld      hl, (mn_oldino)
        ld      (mn_curino), hl
        call    mn_inode
        ret     c
        ld      a, 0ffh
        call    mn_nlinks_add
        ret     c
        or      a
        jr      nz, mn_di_wb
        call    mn_free_tree
        ret     c
        jp      mn_free_inode
mn_di_wb:
        IF      MNX_MODE = 3
        call    mn_now
        call    mn_ctime_set
        ENDIF
        jp      mn_inode_write

        ENDIF
        IF      (MNX_MODE > 1 AND MNX_MODE < 6) OR MNX_MODE = 7
; --- directory locate / entry write ---
; mn_parent: PB directory handle -> (mn_dirino),
; validated as a directory.  mn_parent_hl: hl is
; the handle.
mn_parent:
        ld      hl, (FSMPB + PB_DIR)
mn_parent_hl:
        call    mn_unhandle
        ld      (mn_dirino), hl
        ld      (mn_parino), hl
        call    mn_inode
        ret     c
        ld      a, (mn_mode + 1)
        and     0f0h
        cp      040h
        jp      nz, mn_bad
        or      a
        ret
; mn_wname: PB name -> mn_comp; refuse "." / ".."
; and names over the volume name length.
mn_wname:
        call    mn_pb_comp
        ret     c
; mn_name_ok: mn_comp/mn_clen within the volume
; name length and not "." / "..".
mn_name_ok:
        ld      a, (mn_clen)
        ld      hl, g_namelen
        cp      (hl)
        jr      c, mn_wn_dot
        jr      z, mn_wn_dot
        jp      mn_bad
mn_wn_dot:
        ld      a, (mn_comp)
        cp      '.'
        jr      nz, mn_wn_ok
        ld      a, (mn_clen)
        cp      1
        jp      z, mn_bad
        cp      2
        jr      nz, mn_wn_ok
        ld      a, (mn_comp + 1)
        cp      '.'
        jp      z, mn_bad
mn_wn_ok:
        or      a
        ret
; mn_locate: (mn_dirino) + mn_comp, exact then
; case-folded.  Carry = absent ((mn_lerr) 0) or
; error ((mn_lerr) 1).  Out: (mn_fndino),
; (mn_foundidx), (mn_freeslot) first deleted slot
; or 0FFFFh, (mn_nentries), (mn_appendok).
mn_locate:
        xor     a
        ld      (mn_fold), a
        call    mn_loc_pass
        ret     nc
        ld      a, (mn_lerr)
        or      a
        ret     nz
        ld      a, 1
        ld      (mn_fold), a
        jr      mn_loc_pass
mn_loc_pass:
        ld      hl, (mn_dirino)
        call    mn_inode
        jp      c, mn_lp_err
        ld      a, (mn_mode + 1)
        and     0f0h
        cp      040h
        jp      nz, mn_lp_err
        ld      a, (mn_size + 2)
        ld      hl, mn_size + 3
        or      (hl)
        jp      nz, mn_lp_err
        ld      hl, (mn_size)
        push    hl
        call    mn_entsz_shift
        pop     hl
mn_lp_sh:
        srl     h
        rr      l
        djnz    mn_lp_sh
        ld      (mn_nentries), hl
        ld      a, (g_entsz)
        dec     a
        ld      c, a
        ld      a, (mn_size)
        and     c
        ld      a, 1
        jr      z, mn_lp_app
        xor     a
mn_lp_app:
        ld      (mn_appendok), a
        ld      hl, 0ffffh
        ld      (mn_freeslot), hl
        ld      hl, 0
        ld      (mn_eidx), hl
mn_lp_lp:
        ld      hl, (mn_eidx)
        ld      de, (mn_nentries)
        or      a
        sbc     hl, de
        jr      nc, mn_lp_absent
        ld      hl, (mn_eidx)
        call    mn_dir_entry
        jr      c, mn_lp_err
        ld      hl, (mn_fndino)
        ld      a, h
        or      l
        jr      nz, mn_lp_live
        ld      hl, (mn_freeslot)
        ld      a, h
        and     l
        inc     a
        jr      nz, mn_lp_nx
        ld      hl, (mn_eidx)
        ld      (mn_freeslot), hl
        jr      mn_lp_nx
mn_lp_live:
        call    mn_name_eq
        jr      c, mn_lp_nx
        ld      hl, (mn_eidx)
        ld      (mn_foundidx), hl
        or      a
        ret
mn_lp_nx:
        ld      hl, (mn_eidx)
        inc     hl
        ld      (mn_eidx), hl
        jr      mn_lp_lp
mn_lp_absent:
        xor     a
        jr      mn_lp_lerr
mn_lp_err:
        ld      a, 1
mn_lp_lerr:
        ld      (mn_lerr), a
        scf
        ret
        ENDIF
        IF      (MNX_MODE > 2 AND MNX_MODE < 6) OR MNX_MODE = 7
; mn_entry_write: (mn_dirino), hl = entry index,
; de = inode (0 deletes; the name is mn_comp when
; de <> 0).  Appending (index = nentries) grows the
; directory size; a hole zone is allocated and
; zeroed.
mn_entry_write:
        ld      (mn_eidx), hl
        ld      (mn_entval), de
        ld      hl, (mn_dirino)
        ld      (mn_curino), hl
        call    mn_inode
        ret     c
        ld      hl, (mn_eidx)
        call    mn_entry_off
        call    mn_off_zone
        call    mn_zone_at
        ret     c
        ld      a, h
        or      l
        jr      nz, mn_ew_have
        IF      MNX_MODE = 3
        call    mn_alloc_zone
        ret     c
        ld      (mn_tmp), hl
        call    mn_zero_zone
        ret     c
        ld      hl, (mn_bidx)
        ld      de, (mn_tmp)
        call    mn_set_zone_at
        ret     c
        call    mn_inode_write
        ret     c
        ld      hl, (mn_tmp)
        ELSE
        jp      mn_bad                  ; hole zone: only
                                        ; COMMIT grows into
                                        ; one (see MNXMKL)
        ENDIF
mn_ew_have:
        call    mn_off_rec
        ld      (mn_bmrec), de
        call    mn_rd_dir
        ret     c
        ld      a, (mn_off)
        ld      e, a
        ld      d, 0
        ld      hl, DIRBUF
        add     hl, de
        push    hl
        ld      a, (g_entsz)
        ld      b, a
        xor     a
mn_ew_zero:
        ld      (hl), a
        inc     hl
        djnz    mn_ew_zero
        pop     hl
        ld      de, (mn_entval)
        ld      (hl), e
        inc     hl
        ld      (hl), d
        inc     hl
        ld      a, (g_ver)
        cp      3
        jr      nz, mn_ew_name
        inc     hl                      ; v3 inode high
        inc     hl                      ; (already zeroed)
mn_ew_name:
        ld      de, (mn_entval)
        ld      a, d
        or      e
        jr      z, mn_ew_wr
        ex      de, hl
        ld      hl, mn_comp
        ld      a, (mn_clen)
        ld      c, a
        ld      b, 0
        ldir
mn_ew_wr:
        ld      de, (mn_bmrec)
        call    mn_wr_dir
        ret     c
        ld      hl, (mn_eidx)
        ld      de, (mn_nentries)
        or      a
        sbc     hl, de
        jr      nz, mn_ew_done
        ld      hl, (mn_dirino)
        ld      (mn_curino), hl
        call    mn_inode
        ret     c
        ld      a, (g_entsz)
        call    mn_size_add
        jp      mn_inode_write
mn_ew_done:
        or      a
        ret
        ENDIF
        IF      MNX_MODE = 3 OR MNX_MODE = 5 OR MNX_MODE = 7
; mn_insert: (mn_dirino) + mn_comp + hl = inode,
; absent confirmed by mn_locate: deleted slot or
; append.
mn_insert:
        push    hl
        ld      hl, (mn_freeslot)
        ld      a, h
        and     l
        inc     a
        jr      nz, mn_ins_go
        ld      a, (mn_appendok)
        or      a
        jr      nz, mn_ins_app
        pop     hl
        jp      mn_bad
mn_ins_app:
        ld      hl, (mn_nentries)
mn_ins_go:
        pop     de
        jp      mn_entry_write
        ENDIF
        IF      MNX_MODE = 2 OR MNX_MODE = 5
; mn_space_check: after an absent mn_locate, an
; insert must have somewhere to go.
mn_space_check:
        ld      hl, (mn_freeslot)
        ld      a, h
        and     l
        inc     a
        jr      nz, mn_sc_ok
        ld      a, (mn_appendok)
        or      a
        jp      z, mn_bad
mn_sc_ok:
        or      a
        ret
        ENDIF
        IF      MNX_MODE = 2 OR MNX_MODE = 3
; mn_need_zones: PB size -> (mn_need) zones.
; Carry = larger than the medium.
mn_need_zones:
        ld      hl, FSMPB + PB_SIZE
        ld      de, mn_tmp4
        ld      bc, 4
        ldir
        xor     a
        ld      (mn_remflag), a
        ld      a, (g_logz)
        add     a, 10
        ld      b, a
mn_nz_sh:
        push    bc
        ld      a, (mn_tmp4)
        and     1
        jr      z, mn_nz_norem
        ld      (mn_remflag), a
mn_nz_norem:
        ld      hl, mn_tmp4 + 3
        srl     (hl)
        dec     hl
        rr      (hl)
        dec     hl
        rr      (hl)
        dec     hl
        rr      (hl)
        pop     bc
        djnz    mn_nz_sh
        ld      a, (mn_tmp4 + 2)
        ld      hl, mn_tmp4 + 3
        or      (hl)
        jp      nz, mn_bad
        ld      hl, (mn_tmp4)
        ld      a, (mn_remflag)
        or      a
        jr      z, mn_nz_st
        inc     hl
mn_nz_st:
        ld      (mn_need), hl
        ld      hl, (g_zones)
        ld      de, (g_first)
        or      a
        sbc     hl, de
        ld      de, (mn_need)
        or      a
        sbc     hl, de
        jp      c, mn_bad
        or      a
        ret
        ENDIF
        IF      MNX_MODE = 2
; mn_indirect_need: (mn_need) -> hl = indirect
; blocks a file of that many zones requires.
mn_indirect_need:
        ld      hl, (mn_need)
        ld      de, 7
        or      a
        sbc     hl, de
        jr      c, mn_in_zero
        jr      z, mn_in_zero
        ld      (mn_tmp), hl
        call    mn_ppb_set
        ld      hl, (mn_tmp)
        ld      de, (mn_ppb)
        or      a
        sbc     hl, de
        jr      c, mn_in_one
        jr      z, mn_in_one
        call    mn_isv1
        jr      nz, mn_in_d256
        ld      de, 511
        add     hl, de
        ld      b, 9
        jr      mn_in_dsh
mn_in_d256:
        ld      de, 255
        add     hl, de
        ld      b, 8
mn_in_dsh:
        srl     h
        rr      l
        djnz    mn_in_dsh
        inc     hl
        inc     hl
        or      a
        ret
mn_in_one:
        ld      hl, 1
        or      a
        ret
mn_in_zero:
        ld      hl, 0
        or      a
        ret
; mn_zscan: scan the zone bitmap.  Out:
; (mn_freetot) clear bits, (mn_beststart)/
; (mn_bestlen) longest clear run (zone numbers),
; (mn_runstart) first run of at least (mn_need)
; zones (0 = none; mn_need 0 = largest only).
mn_zscan:
        ld      hl, 0
        ld      (mn_freetot), hl
        ld      (mn_bestlen), hl
        ld      (mn_beststart), hl
        ld      (mn_runstart), hl
        ld      (mn_curlen), hl
        ld      hl, 1
        ld      (mn_bit), hl
mn_zs_lp:
        ld      hl, (g_zones)
        ld      de, (g_first)
        or      a
        sbc     hl, de
        ld      de, (mn_bit)
        or      a
        sbc     hl, de
        jr      c, mn_zs_done
        call    mn_zmap_start
        ld      hl, (mn_bit)
        xor     a
        call    mn_bm_bit
        ret     c
        or      a
        jr      nz, mn_zs_used
        ld      hl, (mn_freetot)
        inc     hl
        ld      (mn_freetot), hl
        ld      hl, (mn_curlen)
        ld      a, h
        or      l
        jr      nz, mn_zs_cur
        ld      hl, (g_first)
        ld      de, (mn_bit)
        add     hl, de
        dec     hl
        ld      (mn_curstart), hl
mn_zs_cur:
        ld      hl, (mn_curlen)
        inc     hl
        ld      (mn_curlen), hl
        ld      hl, (mn_runstart)
        ld      a, h
        or      l
        jr      nz, mn_zs_nx
        ld      hl, (mn_need)
        ld      a, h
        or      l
        jr      z, mn_zs_nx
        ld      de, (mn_curlen)
        or      a
        sbc     hl, de
        jr      c, mn_zs_fit
        jr      z, mn_zs_fit
        jr      mn_zs_nx
mn_zs_fit:
        ld      hl, (mn_curstart)
        ld      (mn_runstart), hl
        jr      mn_zs_nx
mn_zs_used:
        call    mn_zs_close
mn_zs_nx:
        ld      hl, (mn_bit)
        inc     hl
        ld      (mn_bit), hl
        jr      mn_zs_lp
mn_zs_done:
        call    mn_zs_close
        or      a
        ret
mn_zs_close:
        ld      hl, (mn_curlen)
        ld      de, (mn_bestlen)
        or      a
        sbc     hl, de
        jr      c, mn_zc_done
        jr      z, mn_zc_done
        ld      hl, (mn_curlen)
        ld      (mn_bestlen), hl
        ld      hl, (mn_curstart)
        ld      (mn_beststart), hl
mn_zc_done:
        ld      hl, 0
        ld      (mn_curlen), hl
        ret
        ENDIF
        IF      MNX_MODE = 2
; --- alloc ---
mn_alloc:
        call    mn_open
        ret     c
        call    mn_parent
        ret     c
        call    mn_wname
        ret     c
        ld      hl, 0
        ld      (mn_oldino), hl
        call    mn_locate
        jr      nc, mn_al_found
        ld      a, (mn_lerr)
        or      a
        jp      nz, mn_bad
        call    mn_space_check
        ret     c
        jr      mn_al_size
mn_al_found:
        ld      hl, (mn_fndino)
        ld      (mn_oldino), hl
        call    mn_fnd_inode
        ret     c
        ld      a, (mn_mode + 1)
        and     0f0h
        cp      080h
        jp      nz, mn_bad
        ld      a, (mn_mode)
        ld      (mn_oldmode), a
        ld      a, (mn_mode + 1)
        ld      (mn_oldmode + 1), a
        call    mn_isv1
        jr      nz, mn_al_ids2
        ld      a, (INOCPY + 2)
        ld      (mn_olduid), a
        xor     a
        ld      (mn_olduid + 1), a
        ld      a, (INOCPY + 12)
        ld      (mn_oldgid), a
        xor     a
        ld      (mn_oldgid + 1), a
        jr      mn_al_size
mn_al_ids2:
        ld      hl, (INOCPY + 4)
        ld      (mn_olduid), hl
        ld      hl, (INOCPY + 6)
        ld      (mn_oldgid), hl
mn_al_size:
        ld      a, (FSMPB + PB_FLAG)
        and     2
        jr      nz, mn_al_max
        call    mn_need_zones
        ret     c
        call    mn_indirect_need
        ld      (mn_indneed), hl
        call    mn_zscan
        ret     c
        ld      hl, (mn_runstart)
        ld      a, h
        or      l
        jp      z, mn_bad
        ld      hl, (mn_freetot)
        ld      de, (mn_need)
        or      a
        sbc     hl, de
        jp      c, mn_bad
        ld      de, (mn_indneed)
        or      a
        sbc     hl, de
        jp      c, mn_bad
        ld      hl, (mn_runstart)
        ld      (mn_run), hl
        ld      hl, (mn_need)
        ld      (mn_res), hl
        jr      mn_al_mark
mn_al_max:
        ld      hl, 0
        ld      (mn_need), hl
        call    mn_zscan
        ret     c
        ld      hl, (mn_beststart)
        ld      (mn_run), hl
        ld      hl, (mn_bestlen)
        ld      (mn_res), hl
mn_al_shrink:
        ld      hl, (mn_res)
        ld      (mn_need), hl
        call    mn_indirect_need
        ld      (mn_indneed), hl
        ld      hl, (mn_freetot)
        ld      de, (mn_res)
        or      a
        sbc     hl, de
        ld      de, (mn_indneed)
        or      a
        sbc     hl, de
        jr      nc, mn_al_mark
        ld      hl, (mn_res)
        ld      a, h
        or      l
        jp      z, mn_bad
        dec     hl
        ld      (mn_res), hl
        jr      mn_al_shrink
mn_al_mark:
        ld      hl, (mn_res)
        ld      a, h
        or      l
        jr      z, mn_al_pend
        ld      hl, (mn_run)
        ld      de, (g_first)
        or      a
        sbc     hl, de
        inc     hl
        ld      de, (mn_res)
        push    hl
        push    de
        call    mn_zmap_start
        pop     de
        pop     hl
        ld      a, 1
        call    mn_bm_range
        ret     c
mn_al_pend:
        ld      a, 'M'
        ld      (FSMPB + PB_STATE), a
        ld      hl, (mn_run)
        ld      (FSMPB + PB_STATE + 1), hl
        ld      hl, (mn_res)
        ld      (FSMPB + PB_STATE + 3), hl
        ld      hl, (mn_oldino)
        ld      (FSMPB + PB_STATE + 5), hl
        ld      a, (mn_oldmode)
        ld      (FSMPB + PB_STATE + 7), a
        ld      a, (mn_oldmode + 1)
        ld      (FSMPB + PB_STATE + 8), a
        ld      hl, (mn_olduid)
        ld      (FSMPB + PB_STATE + 9), hl
        ld      hl, (mn_oldgid)
        ld      (FSMPB + PB_STATE + 11), hl
        ; PB size = reserved zones * zone bytes
        ld      hl, (mn_res)
        ld      (mn_tmp4), hl
        ld      hl, 0
        ld      (mn_tmp4 + 2), hl
        ld      a, (g_logz)
        add     a, 10
        ld      b, a
mn_al_szsh:
        push    bc
        ld      hl, mn_tmp4
        ld      b, 4
        call    mn_shlmem
        pop     bc
        djnz    mn_al_szsh
        ld      hl, mn_tmp4
        ld      de, FSMPB + PB_SIZE
        ld      bc, 4
        ldir
        ld      hl, (mn_res)
        ld      a, h
        or      l
        ld      hl, (mn_run)
        jr      nz, mn_al_rec
        ld      hl, (g_first)
mn_al_rec:
        call    mn_zone_rec
        ld      (FSMPB + PB_START), hl
        ld      hl, 0
        ld      (FSMPB + PB_START + 2), hl
        ; hl = start record, de = reserved records
        ld      hl, (mn_res)
        ld      a, (g_logz)
        add     a, 2
        ld      b, a
mn_al_rsh:
        add     hl, hl
        djnz    mn_al_rsh
        ex      de, hl
        ld      hl, (FSMPB + PB_START)
        or      a
        ret

        ENDIF
        IF      MNX_MODE = 3
; --- commit ---
mn_commit:
        call    mn_open
        ret     c
        ld      a, (FSMPB + PB_STATE)
        cp      'M'
        jp      nz, mn_bad
        ld      hl, (FSMPB + PB_STATE + 1)
        ld      (mn_run), hl
        ld      hl, (FSMPB + PB_STATE + 3)
        ld      (mn_res), hl
        ld      hl, (FSMPB + PB_STATE + 5)
        ld      (mn_oldino), hl
        call    mn_need_zones
        ret     c
        ld      hl, (mn_res)
        ld      de, (mn_need)
        or      a
        sbc     hl, de
        jp      c, mn_bad
        call    mn_parent
        ret     c
        call    mn_wname
        ret     c
        call    mn_alloc_inode
        ret     c
        ld      (mn_newino), hl
        ; mode / uid / gid
        ld      hl, (mn_oldino)
        ld      a, h
        or      l
        jr      z, mn_cm_newmode
        ld      hl, (FSMPB + PB_STATE + 7)
        ld      (INOCPY), hl
        jr      mn_cm_ids
mn_cm_newmode:
        ld      a, (FSMPB + PB_ATTR)
        and     2
        jr      nz, mn_cm_ro
        ld      a, 0a4h
        jr      mn_cm_mst
mn_cm_ro:
        ld      a, 024h
mn_cm_mst:
        ld      (INOCPY), a
        ld      a, 081h
        ld      (INOCPY + 1), a
mn_cm_ids:
        call    mn_isv1
        jr      nz, mn_cm_ids2
        ld      a, (FSMPB + PB_STATE + 9)
        ld      (INOCPY + 2), a
        ld      a, (FSMPB + PB_STATE + 11)
        ld      (INOCPY + 12), a
        jr      mn_cm_fields
mn_cm_ids2:
        ld      hl, (FSMPB + PB_STATE + 9)
        ld      (INOCPY + 4), hl
        ld      hl, (FSMPB + PB_STATE + 11)
        ld      (INOCPY + 6), hl
mn_cm_fields:
        ld      a, 1
        call    mn_nlinks_set
        call    mn_size_set_pb
        call    mn_now
        call    mn_times_set
        ; zone map over the reserved run
        ld      hl, 0
        ld      (mn_bidx), hl
mn_cm_zlp:
        ld      hl, (mn_bidx)
        ld      de, (mn_need)
        or      a
        sbc     hl, de
        jr      nc, mn_cm_zdone
        ld      hl, (mn_run)
        ld      de, (mn_bidx)
        add     hl, de
        ex      de, hl
        ld      hl, (mn_bidx)
        call    mn_set_zone_at
        ret     c
        ld      hl, (mn_bidx)
        inc     hl
        ld      (mn_bidx), hl
        jr      mn_cm_zlp
mn_cm_zdone:
        ld      hl, (mn_newino)
        ld      (mn_curino), hl
        call    mn_inode_write
        ret     c
        ; directory entry: replace or insert
        call    mn_locate
        jr      nc, mn_cm_have
        ld      a, (mn_lerr)
        or      a
        jp      nz, mn_bad
        ld      hl, (mn_newino)
        call    mn_insert
        ret     c
        jr      mn_cm_tail
mn_cm_have:
        ld      hl, (mn_fndino)
        ld      de, (mn_oldino)
        or      a
        sbc     hl, de
        jp      nz, mn_bad
        ld      hl, (mn_foundidx)
        ld      de, (mn_newino)
        call    mn_entry_write
        ret     c
mn_cm_tail:
        ; free the reserved tail
        ld      hl, (mn_res)
        ld      de, (mn_need)
        or      a
        sbc     hl, de
        ld      (mn_cnt), hl
        ld      a, h
        or      l
        jr      z, mn_cm_drop
        ld      hl, (mn_run)
        ld      de, (mn_need)
        add     hl, de
        ld      de, (g_first)
        or      a
        sbc     hl, de
        inc     hl
        push    hl
        call    mn_zmap_start
        pop     hl
        ld      de, (mn_cnt)
        ld      a, 2
        call    mn_bm_range
        ret     c
mn_cm_drop:
        ld      hl, (mn_oldino)
        ld      a, h
        or      l
        ret     z
        jp      mn_drop_inode

        ENDIF
        IF      MNX_MODE = 4
; --- delete ---
mn_delete:
        call    mn_open
        ret     c
        call    mn_parent
        ret     c
        call    mn_wname
        ret     c
        call    mn_locate
        jp      c, mn_bad
        ld      hl, (mn_fndino)
        ld      (mn_oldino), hl
        call    mn_fnd_inode
        ret     c
        ld      a, (mn_mode + 1)
        and     0f0h
        cp      040h
        jp      z, mn_bad
        ld      hl, (mn_foundidx)
        ld      de, 0
        call    mn_entry_write
        ret     c
        jp      mn_drop_inode

        ENDIF
        IF      MNX_MODE = 5
; --- mkdir ---
mn_mkdir:
        call    mn_open
        ret     c
        call    mn_parent
        ret     c
        call    mn_wname
        ret     c
        call    mn_locate
        jr      c, mn_mk_absent
        jp      mn_bad
mn_mk_absent:
        ld      a, (mn_lerr)
        or      a
        jp      nz, mn_bad
        call    mn_space_check
        ret     c
        ld      hl, (mn_parino)
        ld      (mn_parsave), hl
        call    mn_alloc_zone
        ret     c
        ld      (mn_tmp), hl
        call    mn_zero_zone
        ret     c
        call    mn_alloc_inode
        ret     c
        ld      (mn_newino), hl
        ld      a, (FSMPB + PB_ATTR)
        and     2
        jr      nz, mn_mk_ro
        ld      a, 0edh
        jr      mn_mk_mst
mn_mk_ro:
        ld      a, 06dh
mn_mk_mst:
        ld      (INOCPY), a
        ld      a, 041h
        ld      (INOCPY + 1), a
        ld      a, 2
        call    mn_nlinks_set
        ld      a, (g_entsz)
        add     a, a
        ld      c, a
        call    mn_isv1
        ld      hl, INOCPY + 4
        jr      z, mn_mk_size
        ld      hl, INOCPY + 8
mn_mk_size:
        ld      (hl), c
        ld      hl, (mn_tmp)            ; mn_now clobbers
        push    hl                      ; mn_tmp
        call    mn_now
        call    mn_times_set
        pop     hl
        ld      (mn_tmp), hl
        xor     a
        call    mn_zone_set
        ld      hl, (mn_newino)
        ld      (mn_curino), hl
        call    mn_inode_write
        ret     c
        ; "." and ".." entries in the new zone
        ld      hl, (mn_tmp)
        call    mn_zone_rec
        ld      (mn_bmrec), hl
        ex      de, hl
        call    mn_rd_dir
        ret     c
        ld      hl, DIRBUF
        ld      de, (mn_newino)
        ld      (hl), e
        inc     hl
        ld      (hl), d
        inc     hl
        ld      a, (g_ver)
        cp      3
        jr      nz, mn_mk_dot
        inc     hl
        inc     hl
mn_mk_dot:
        ld      (hl), '.'
        ld      a, (g_entsz)
        ld      e, a
        ld      d, 0
        ld      hl, DIRBUF
        add     hl, de
        ld      de, (mn_parsave)
        ld      (hl), e
        inc     hl
        ld      (hl), d
        inc     hl
        ld      a, (g_ver)
        cp      3
        jr      nz, mn_mk_ddot
        inc     hl
        inc     hl
mn_mk_ddot:
        ld      (hl), '.'
        inc     hl
        ld      (hl), '.'
        ld      de, (mn_bmrec)
        call    mn_wr_dir
        ret     c
        ; insert into the parent, parent nlinks++
        ld      hl, (mn_parsave)
        ld      (mn_dirino), hl
        ld      hl, (mn_newino)
        call    mn_insert
        ret     c
        ld      hl, (mn_parsave)
        ld      (mn_fndino), hl
        call    mn_fnd_inode
        ret     c
        ld      a, 1
        call    mn_nlinks_add
        ret     c
        call    mn_now
        call    mn_ctime_set
        jp      mn_inode_write

        ENDIF
        IF      MNX_MODE = 4
; --- rmdir ---
mn_rmdir:
        call    mn_open
        ret     c
        call    mn_parent
        ret     c
        call    mn_wname
        ret     c
        call    mn_locate
        jp      c, mn_bad
        ld      hl, (mn_fndino)
        ld      (mn_oldino), hl
        ld      de, 1
        or      a
        sbc     hl, de
        jp      z, mn_bad
        call    mn_fnd_inode
        ret     c
        ld      a, (mn_mode + 1)
        and     0f0h
        cp      040h
        jp      nz, mn_bad
        ; empty check: live entries other than . / ..
        ld      hl, (mn_oldino)
        ld      (mn_dirino), hl
        ld      a, 1
        ld      (mn_clen), a
        ld      a, '.'
        ld      (mn_comp), a
        call    mn_locate
        jp      c, mn_bad
        ld      hl, (mn_nentries)
        ld      (mn_tmp), hl
        ld      hl, 0
        ld      (mn_eidx), hl
mn_rm_lp:
        ld      hl, (mn_eidx)
        ld      de, (mn_tmp)
        or      a
        sbc     hl, de
        jr      nc, mn_rm_empty
        ld      hl, (mn_eidx)
        call    mn_dir_entry
        ret     c
        ld      hl, (mn_fndino)
        ld      a, h
        or      l
        jr      z, mn_rm_nx
        ld      a, (mn_cand)
        cp      '.'
        jp      nz, mn_bad
        ld      a, (mn_cand + 1)
        or      a
        jr      z, mn_rm_nx
        cp      '.'
        jp      nz, mn_bad
        ld      a, (mn_cand + 2)
        or      a
        jp      nz, mn_bad
mn_rm_nx:
        ld      hl, (mn_eidx)
        inc     hl
        ld      (mn_eidx), hl
        jr      mn_rm_lp
mn_rm_empty:
        ; remove from the parent (re-locate: mn_comp
        ; was clobbered by the empty check)
        call    mn_parent
        ret     c
        call    mn_wname
        ret     c
        call    mn_locate
        jp      c, mn_bad
        ld      hl, (mn_foundidx)
        ld      de, 0
        call    mn_entry_write
        ret     c
        ; parent nlinks--
        ld      hl, (mn_parino)
        ld      (mn_fndino), hl
        call    mn_fnd_inode
        ret     c
        ld      a, 0ffh
        call    mn_nlinks_add
        ret     c
        call    mn_inode_write
        ret     c
        ; free the directory itself (nlinks 2)
        ld      hl, (mn_oldino)
        ld      (mn_fndino), hl
        call    mn_fnd_inode
        ret     c
        call    mn_free_tree
        ret     c
        jp      mn_free_inode

        ENDIF
        IF      MNX_MODE = 5
; --- link ---
mn_link:
        call    mn_open
        ret     c
        call    mn_parent
        ret     c
        call    mn_wname
        ret     c
        call    mn_locate
        jp      c, mn_bad
        ld      hl, (mn_fndino)
        ld      (mn_oldino), hl
        call    mn_fnd_inode
        ret     c
        ld      a, (mn_mode + 1)
        and     0f0h
        cp      040h
        jp      z, mn_bad
        ld      hl, (FSMPB + PB_PTR)
        call    mn_ptr_comp
        ret     c
        call    mn_name_ok
        ret     c
        ld      hl, (FSMPB + PB_DIR2)
        call    mn_parent_hl
        ret     c
        call    mn_locate
        jr      c, mn_lk_absent
        jp      mn_bad
mn_lk_absent:
        ld      a, (mn_lerr)
        or      a
        jp      nz, mn_bad
        ld      hl, (mn_oldino)
        call    mn_insert
        ret     c
        ld      hl, (mn_oldino)
        ld      (mn_fndino), hl
        call    mn_fnd_inode
        ret     c
        ld      a, 1
        call    mn_nlinks_add
        ret     c
        call    mn_now
        call    mn_ctime_set
        jp      mn_inode_write

        ENDIF
        IF      MNX_MODE = 6
; --- format (explicit ID 5: minix v2, 30-char
; names, the host minixfs / mkfs.minix default) ---
mn_format:
        ld      a, (FSMPB + PB_STATE + 1)
        cp      5
        jp      nz, mn_bad
        ld      hl, (FSMPB + PB_SIZE + 2)
        ld      a, h
        or      l
        jp      nz, mn_bad
        ld      hl, (FSMPB + PB_SIZE)
        ld      a, h
        or      l
        jr      z, mn_fm_2d
        ld      de, 1280
        or      a
        sbc     hl, de
        jr      z, mn_fm_2d
        ld      hl, (FSMPB + PB_SIZE)
        ld      de, 2464
        or      a
        sbc     hl, de
        jp      nz, mn_bad
        ; 2HD: 616 blocks, 208 inodes, itab 13,
        ; first data zone 17
        ld      hl, 616
        ld      (mn_zones2), hl
        ld      hl, 208
        ld      (mn_nino2), hl
        ld      a, 13
        ld      (mn_itab2), a
        ld      a, 17
        jr      mn_fm_go
mn_fm_2d:
        ; 2D: 320 blocks, 112 inodes, itab 7,
        ; first data zone 11
        ld      hl, 320
        ld      (mn_zones2), hl
        ld      hl, 112
        ld      (mn_nino2), hl
        ld      a, 7
        ld      (mn_itab2), a
        ld      a, 11
mn_fm_go:
        ld      (mn_first2), a
        ; zero blocks 0..firstdata (boot, superblock,
        ; bitmaps, inode table, root directory zone);
        ; the TOSD descriptor record lies inside.
        call    mn_zero_dirbuf
        ld      hl, 0
        ld      (mn_rec), hl
mn_fm_zlp:
        ld      a, (mn_first2)
        add     a, a
        add     a, a
        add     a, 4
        ld      e, a
        ld      d, 0
        ld      hl, (mn_rec)
        or      a
        sbc     hl, de
        jr      nc, mn_fm_super
        ld      de, (mn_rec)
        call    mn_wr_dir
        ret     c
        ld      hl, (mn_rec)
        inc     hl
        ld      (mn_rec), hl
        jr      mn_fm_zlp
mn_fm_super:
        ; superblock at block 1 (records 4..7)
        call    mn_zero_dirbuf
        ld      hl, (mn_nino2)
        ld      (DIRBUF), hl
        ld      a, 1
        ld      (DIRBUF + 4), a         ; imap blocks
        ld      (DIRBUF + 6), a         ; zmap blocks
        ld      a, (mn_first2)
        ld      (DIRBUF + 8), a
        ld      hl, 0ffffh
        ld      (DIRBUF + 12), hl
        ld      hl, 07fffh
        ld      (DIRBUF + 14), hl       ; max size
        ld      hl, 02478h
        ld      (DIRBUF + 16), hl       ; magic v2/30
        ld      a, 1
        ld      (DIRBUF + 18), a        ; state clean
        ld      hl, (mn_zones2)
        ld      (DIRBUF + 20), hl       ; zones
        ld      de, 4
        call    mn_wr_dir
        ret     c
        ; inode bitmap at block 2: bit0 + root inode,
        ; padding bits set
        ld      hl, (mn_nino2)
        inc     hl
        ld      a, 2
        call    mn_fm_bitmap
        ret     c
        ; zone bitmap at block 3: bit0 + root zone,
        ; padding bits set
        ld      hl, (mn_zones2)
        ld      de, (mn_first2)
        ld      d, 0
        or      a
        sbc     hl, de
        inc     hl
        inc     hl
        ld      a, 3
        call    mn_fm_bitmap
        ret     c
        ; root inode (inode table block 4, record 16)
        call    mn_zero_dirbuf
        ld      a, 0edh
        ld      (DIRBUF), a
        ld      a, 041h
        ld      (DIRBUF + 1), a
        ld      a, 2
        ld      (DIRBUF + 2), a          ; nlinks
        ld      a, 64
        ld      (DIRBUF + 8), a          ; size 2*32
        call    mn_now
        ld      hl, mn_epoch
        ld      de, DIRBUF + 12
        ld      bc, 4
        ldir
        ld      hl, DIRBUF + 12
        ld      de, DIRBUF + 16
        ld      bc, 8
        ldir
        ld      a, (mn_first2)
        ld      (DIRBUF + 24), a         ; zone[0]
        ld      de, 16
        call    mn_wr_dir
        ret     c
        ; root directory zone: "." and ".."
        call    mn_zero_dirbuf
        ld      a, 1
        ld      (DIRBUF), a
        ld      (DIRBUF + 32), a
        ld      a, '.'
        ld      (DIRBUF + 2), a
        ld      (DIRBUF + 34), a
        ld      (DIRBUF + 35), a
        ld      a, (mn_first2)
        add     a, a
        add     a, a
        ld      e, a
        ld      d, 0
        call    mn_wr_dir
        ret

; mn_fm_bitmap: a = bitmap block, hl = first
; padding bit (< 2048 in both shapes).  Bit0 and
; bit1 are used; padding bits are set.
mn_fm_bitmap:
        ld      (mn_rbblk), a
        xor     a
        ld      (mn_rbblk + 1), a
        ld      (mn_bit), hl
        call    mn_zero_dirbuf
        ld      a, 3
        ld      (DIRBUF), a
        ld      hl, (mn_bit)
        ld      b, 3
mn_fmb_sh:
        srl     h
        rr      l
        djnz    mn_fmb_sh
        ld      de, DIRBUF
        add     hl, de
        ld      a, (mn_bit)
        and     7
        ld      b, a
        ld      a, 0ffh
        inc     b
mn_fmb_mask:
        dec     b
        jr      z, mn_fmb_set
        add     a, a
        jr      mn_fmb_mask
mn_fmb_set:
        or      (hl)
        ld      (hl), a
        inc     hl
mn_fmb_fill:
        ld      de, DIRBUF + 256
        push    hl
        or      a
        sbc     hl, de
        pop     hl
        jr      nc, mn_fmb_wr0
        ld      (hl), 0ffh
        inc     hl
        jr      mn_fmb_fill
mn_fmb_wr0:
        ld      hl, (mn_rbblk)
        add     hl, hl
        add     hl, hl
        ex      de, hl
        call    mn_wr_dir
        ret     c
        ld      hl, DIRBUF
        ld      b, 0
        ld      a, 0ffh
mn_fmb_ff:
        ld      (hl), a
        inc     hl
        djnz    mn_fmb_ff
        ld      a, 1
        ld      (mn_rbq), a
mn_fmb_lp:
        ld      a, (mn_rbq)
        cp      4
        ret     nc
        ld      hl, (mn_rbblk)
        add     hl, hl
        add     hl, hl
        ld      e, a
        ld      d, 0
        add     hl, de
        ex      de, hl
        call    mn_wr_dir
        ret     c
        ld      a, (mn_rbq)
        inc     a
        ld      (mn_rbq), a
        jr      mn_fmb_lp

        ENDIF
        IF      MNX_MODE = 7
; --- rename ---
mn_rename:
        call    mn_open
        ret     c
        call    mn_parent
        ret     c
        ld      hl, (mn_parino)
        ld      (mn_parsave), hl
        call    mn_wname
        ret     c
        call    mn_locate
        jp      c, mn_bad
        ld      hl, (mn_fndino)
        ld      (mn_oldino), hl
        ld      hl, (mn_foundidx)
        ld      (mn_oldidx), hl
        call    mn_fnd_inode
        ret     c
        ld      a, (mn_mode + 1)
        and     0f0h
        ld      (mn_oldtype), a
        ; new name / parent
        ld      hl, (FSMPB + PB_PTR)
        call    mn_ptr_comp
        ret     c
        call    mn_name_ok
        ret     c
        ld      hl, (FSMPB + PB_DIR2)
        call    mn_parent_hl
        ret     c
        ld      a, (mn_oldtype)
        cp      040h
        jr      nz, mn_rn_chk
        ld      hl, (mn_parino)
        ld      de, (mn_parsave)
        or      a
        sbc     hl, de
        jp      nz, mn_bad
mn_rn_chk:
        call    mn_locate
        jr      c, mn_rn_absent
        jp      mn_bad
mn_rn_absent:
        ld      a, (mn_lerr)
        or      a
        jp      nz, mn_bad
        ld      hl, (mn_oldino)
        call    mn_insert
        ret     c
        ; remove the old entry
        ld      hl, (mn_parsave)
        ld      (mn_dirino), hl
        call    mn_wname
        ret     c
        ld      hl, (mn_oldidx)
        ld      de, 0
        jp      mn_entry_write

; --- rebuild: structural check + bitmap repair ---
; mn_rb_set: hl = bit, (mn_rbbuf) base -> set.
mn_rb_set:
        ld      (mn_bit), hl
        ld      b, 3
mn_rbs_sh:
        srl     h
        rr      l
        djnz    mn_rbs_sh
        ld      de, (mn_rbbuf)
        add     hl, de
        ld      a, (mn_bit)
        and     7
        ld      b, a
        ld      a, 1
        inc     b
mn_rbs_mask:
        dec     b
        jr      z, mn_rbs_go
        add     a, a
        jr      mn_rbs_mask
mn_rbs_go:
        or      (hl)
        ld      (hl), a
        ret
mn_rebuild:
        call    mn_open
        ret     c
        ld      hl, (FSMPB + PB_PTR)
        ld      (mn_rbwork), hl
        ; zero the 1024 B work buffer
        ld      b, 4
mn_rb_zpg:
        push    bc
        ld      b, 0
        xor     a
mn_rb_zlp:
        ld      (hl), a
        inc     hl
        djnz    mn_rb_zlp
        pop     bc
        djnz    mn_rb_zpg
        ; zmap image at +0 (128 B), imap image +128
        ld      hl, (mn_rbwork)
        ld      (mn_rbbuf), hl
        ld      hl, 0
        call    mn_rb_set
        ld      hl, (mn_rbwork)
        ld      de, 128
        add     hl, de
        ld      (mn_rbbuf), hl
        ld      hl, 0
        call    mn_rb_set
        ld      hl, 1
        ld      (mn_curino), hl
mn_rb_iloop:
        ld      hl, (mn_curino)
        ld      de, (g_ninodes)
        or      a
        sbc     hl, de
        jr      c, mn_rb_igo
        jr      z, mn_rb_igo
        jp      mn_rb_write
mn_rb_igo:
        ld      hl, (mn_curino)
        ld      (mn_fndino), hl
        call    mn_fnd_inode
        ret     c
        ld      a, (mn_mode)
        ld      hl, mn_mode + 1
        or      (hl)
        jp      z, mn_rb_inext
        ld      a, (mn_mode + 1)
        and     0f0h
        cp      080h
        jr      z, mn_rb_used
        cp      040h
        jr      z, mn_rb_used
        cp      0a0h
        jr      z, mn_rb_used
        cp      020h
        jr      z, mn_rb_used
        cp      060h
        jr      z, mn_rb_used
        cp      010h
        jr      z, mn_rb_used
        cp      0c0h
        jp      nz, mn_bad
mn_rb_used:
        ld      hl, (mn_rbwork)
        ld      de, 128
        add     hl, de
        ld      (mn_rbbuf), hl
        ld      hl, (mn_curino)
        call    mn_rb_set
        ld      hl, (mn_rbwork)
        ld      (mn_rbbuf), hl
        ld      a, 2
        ld      (mn_freemode), a
        call    mn_free_tree
        ret     c
        ld      a, (mn_mode + 1)
        and     0f0h
        cp      040h
        jr      nz, mn_rb_inext
        ; directory: entry inode numbers in range
        ld      hl, (mn_curino)
        ld      (mn_dirino), hl
        ld      a, 1
        ld      (mn_clen), a
        ld      a, '.'
        ld      (mn_comp), a
        call    mn_locate
        jp      c, mn_bad
        ld      hl, (mn_nentries)
        ld      (mn_tmp), hl
        ld      hl, 0
        ld      (mn_eidx), hl
mn_rb_dlp:
        ld      hl, (mn_eidx)
        ld      de, (mn_tmp)
        or      a
        sbc     hl, de
        jr      nc, mn_rb_inext
        ld      hl, (mn_eidx)
        call    mn_dir_entry
        ret     c
        ld      hl, (mn_fndino)
        ld      a, h
        or      l
        jr      z, mn_rb_dnx
        ld      de, (g_ninodes)
        or      a
        sbc     hl, de
        jr      c, mn_rb_dnx
        jr      z, mn_rb_dnx
        jp      mn_bad
mn_rb_dnx:
        ld      hl, (mn_eidx)
        inc     hl
        ld      (mn_eidx), hl
        jr      mn_rb_dlp
mn_rb_inext:
        ld      hl, (mn_curino)
        inc     hl
        ld      (mn_curino), hl
        jp      mn_rb_iloop
mn_rb_write:
        ; padding bits: imap ninodes+1..imapbits-1,
        ; zmap zones-first+2..zmapbits-1
        ld      hl, 4096                ; image bits
        ld      (mn_bmmax), hl
        ld      hl, (mn_rbwork)
        ld      de, 128
        add     hl, de
        ld      (mn_rbbuf), hl
        ld      hl, (g_ninodes)
        inc     hl
        ld      (mn_bit), hl
mn_rb_ipad:
        ld      hl, (mn_bit)
        ld      de, (mn_bmmax)
        or      a
        sbc     hl, de
        jr      nc, mn_rb_zpad0
        call    mn_rb_set
        ld      hl, (mn_bit)
        inc     hl
        ld      (mn_bit), hl
        jr      mn_rb_ipad
mn_rb_zpad0:
        ld      hl, 1024                ; image bits
        ld      (mn_bmmax), hl
        ld      hl, (mn_rbwork)
        ld      (mn_rbbuf), hl
        ld      hl, (g_zones)
        ld      de, (g_first)
        or      a
        sbc     hl, de
        inc     hl
        inc     hl
        ld      (mn_bit), hl
mn_rb_zpad:
        ld      hl, (mn_bit)
        ld      de, (mn_bmmax)
        or      a
        sbc     hl, de
        jr      nc, mn_rb_flush
        call    mn_rb_set
        ld      hl, (mn_bit)
        inc     hl
        ld      (mn_bit), hl
        jr      mn_rb_zpad
mn_rb_flush:
        ; write imap blocks, then zmap blocks
        ld      hl, (mn_rbwork)
        ld      de, 128
        add     hl, de
        ld      (mn_rbsrc), hl
        ld      hl, 2
        ld      (mn_rbblk), hl
        ld      hl, (g_imap)
        ld      (mn_cnt), hl
        ld      hl, 512
        ld      (mn_rbimglen), hl
        call    mn_rb_wrblocks
        ret     c
        ld      hl, (mn_rbwork)
        ld      (mn_rbsrc), hl
        ld      hl, 2
        ld      de, (g_imap)
        add     hl, de
        ld      (mn_rbblk), hl
        ld      hl, (g_zmap)
        ld      (mn_cnt), hl
        ld      hl, 128
        ld      (mn_rbimglen), hl
        call    mn_rb_wrblocks
        ret     c
        ; free 256 B units from the rebuilt zmap
        ld      hl, 0
        ld      (mn_freetot), hl
        ld      hl, 1
        ld      (mn_bit), hl
mn_rb_flp:
        ld      hl, (g_zones)
        ld      de, (g_first)
        or      a
        sbc     hl, de
        ld      de, (mn_bit)
        or      a
        sbc     hl, de
        jr      c, mn_rb_fdone
        ld      hl, (mn_bit)
        ld      b, 3
mn_rb_fsh:
        srl     h
        rr      l
        djnz    mn_rb_fsh
        ld      de, (mn_rbwork)
        add     hl, de
        ld      a, (mn_bit)
        and     7
        ld      b, a
        ld      a, 1
        inc     b
mn_rb_fmask:
        dec     b
        jr      z, mn_rb_ftest
        add     a, a
        jr      mn_rb_fmask
mn_rb_ftest:
        and     (hl)
        jr      nz, mn_rb_fnx
        ld      hl, (mn_freetot)
        inc     hl
        ld      (mn_freetot), hl
mn_rb_fnx:
        ld      hl, (mn_bit)
        inc     hl
        ld      (mn_bit), hl
        jr      mn_rb_flp
mn_rb_fdone:
        ld      hl, (mn_freetot)
        ld      a, (g_logz)
        add     a, 2
        ld      b, a
mn_rb_ush:
        add     hl, hl
        djnz    mn_rb_ush
        ld      (FSMPB + PB_MTIME), hl
        ld      hl, 0
        ld      (FSMPB + PB_MTIME + 2), hl
        or      a
        ret
; mn_rb_wrblocks: (mn_rbsrc) image of
; (mn_rbimglen) bytes -> (mn_rbblk) block,
; (mn_cnt) blocks; records past the image are
; padding (all ones).
mn_rb_wrblocks:
        xor     a
        ld      (mn_rbq), a
        ld      (mn_rboff), a
        ld      (mn_rboff + 1), a
mn_rb_wlp:
        ld      hl, (mn_cnt)
        ld      a, h
        or      l
        ret     z
        ld      hl, (mn_rboff)
        ld      de, (mn_rbimglen)
        or      a
        sbc     hl, de
        jr      nc, mn_rb_wff
        ; copy the image tail, FF-fill the rest
        ld      hl, DIRBUF
        ld      b, 0
        ld      a, 0ffh
mn_rb_wpre:
        ld      (hl), a
        inc     hl
        djnz    mn_rb_wpre
        ld      hl, (mn_rbimglen)
        ld      de, (mn_rboff)
        or      a
        sbc     hl, de
        ld      de, 256
        or      a
        sbc     hl, de
        jr      c, mn_rb_wtail
        ld      bc, 256
        jr      mn_rb_wcopy
mn_rb_wtail:
        add     hl, de
        ld      c, l
        ld      b, h
mn_rb_wcopy:
        ld      hl, (mn_rbsrc)
        ld      de, DIRBUF
        ldir
        ld      (mn_rbsrc), hl
        jr      mn_rb_wwr
mn_rb_wff:
        ld      hl, DIRBUF
        ld      b, 0
        ld      a, 0ffh
mn_rb_wfflp:
        ld      (hl), a
        inc     hl
        djnz    mn_rb_wfflp
mn_rb_wwr:
        ld      hl, (mn_rbblk)
        add     hl, hl
        add     hl, hl
        ld      a, (mn_rbq)
        ld      e, a
        ld      d, 0
        add     hl, de
        ex      de, hl
        call    mn_wr_dir
        ret     c
        ld      hl, (mn_rboff)
        ld      de, 256
        add     hl, de
        ld      (mn_rboff), hl
        ld      a, (mn_rbq)
        inc     a
        and     3
        ld      (mn_rbq), a
        jr      nz, mn_rb_wlp
        ld      hl, (mn_rbblk)
        inc     hl
        ld      (mn_rbblk), hl
        ld      hl, (mn_cnt)
        dec     hl
        ld      (mn_cnt), hl
        jp      mn_rb_wlp
        ENDIF
        ENDIF

; --- variables ---
mn_broken:      db      0
mn_skipf:       db      0
g_ver:          db      0
g_namelen:      db      0
g_isz:          db      0
g_entsz:        db      0
g_logz:         db      0
g_ninodes:      dw      0
g_imap:         dw      0
g_zmap:         dw      0
g_first:        dw      0
g_zones:        dw      0
g_itab:         dw      0
g_iblocks:      dw      0
g_totalrec:     dw      0
mn_curino:      dw      0
mn_dirino:      dw      0
mn_fndino:      dw      0
mn_parino:      dw      0
mn_mode:        dw      0
mn_size:        ds      4
mn_epoch:       ds      4
mn_eidx:        dw      0
mn_off:         dw      0
mn_off3:        db      0
mn_clen:        db      0
mn_candlen:     db      0
mn_fold:        db      0
        IF      MNX_MODE < 2
mn_attrv:       db      0
mn_start:       dw      0
        ENDIF
mn_bidx:        dw      0
mn_idx:         dw      0
mn_ppb:         dw      0
mn_inner:       dw      0
mn_outer:       dw      0
        IF      MNX_MODE < 2
mn_days:        dw      0
mn_year:        dw      0
mn_ylen:        dw      0
mn_mon:         db      0
mn_day:         db      0
mn_hour:        db      0
mn_min:         db      0
mn_sec:         db      0
mn_fdate:       dw      0
mn_mptr:        dw      0
mn_divd:        ds      4
mn_divsor:      ds      3
mn_divq:        ds      4
mn_divr:        ds      3
mn_divn:        db      0
        ENDIF
        IF      MNX_MODE = 0
mn_inter:       db      0
mn_fflag:       db      0
mn_ldepth:      db      0
mn_werr:        db      0
mn_trail:       db      0
mn_tgtlen:      dw      0
mn_tzone:       dw      0
mn_ovr:         dw      0
mn_cflag:       db      0
mn_chunk:       db      0
mn_splen:       db      0
mn_zone:        dw      0
mn_pbuf:        ds      100
mn_pbuf2:       ds      100
mn_tgt          equ     mn_pbuf2       ; symlink target
                                        ; shares the splice
                                        ; buffer (see walk)
        ENDIF
        IF      MNX_MODE = 1
mn_skip:        dw      0
mn_startidx:    dw      0
mn_cap:         dw      0
mn_buf:         dw      0
mn_out:         dw      0
mn_seen:        dw      0
mn_free:        dw      0
mn_bitidx:      dw      0
mn_nrec:        dw      0
mn_bptr:        dw      0
mn_bcnt:        db      0
mn_bval:        db      0
mn_bitcnt:        db      0
        ENDIF
        IF      MNX_MODE = 0
mn_src:         dw      0
        ENDIF
mn_tmp:         dw      0
        IF      MNX_MODE > 1
mn_comp:        ds      16
mn_cand:        ds      32
        ELSE
mn_comp:        ds      60
mn_cand:        ds      60
        ENDIF
; Tail cells live in the FSMSCR hole past SYNENT
; (+96..+140), not in the module body: the body may
; end near the seat top (0DF80h) and the call stack
; descends from 0E000h into it on deep IOCS paths
; (the FATMOD measured lesson).
mn_rec          equ     FSMSCR + 96
mn_ptr          equ     FSMSCR + 98
mn_rem          equ     FSMSCR + 100

        IF      MNX_MODE > 1
mn_bmstart:     dw      0
mn_bmmax:       dw      0
mn_bmrec:       dw      0
mn_bmoff:       db      0
mn_bmmask:      db      0
mn_bmop:        db      0
mn_bit:         dw      0
mn_cnt:         dw      0
        IF      MNX_MODE = 3 OR MNX_MODE = 5 OR MNX_MODE = 6
mn_rtbuf:       ds      8
mn_days2:       dw      0
mn_shift:       db      0
        ENDIF
        IF      MNX_MODE = 2 OR MNX_MODE = 3 OR MNX_MODE = 5 OR MNX_MODE = 6
mn_tmp4:        ds      4
        ENDIF
        IF      MNX_MODE = 3 OR MNX_MODE = 4 OR MNX_MODE = 7
mn_slot:        db      0
        ENDIF
mn_indzone:     dw      0
mn_indzone2:    dw      0
mn_innerzone:   dw      0
        IF      MNX_MODE = 3 OR MNX_MODE = 4 OR MNX_MODE = 7
mn_eidx2:       dw      0
        ENDIF
mn_zone2:       dw      0
        IF      MNX_MODE = 7
mn_freemode:    db      0
        ENDIF
        IF      MNX_MODE = 7
mn_rbbuf:       dw      0
        ENDIF
        IF      MNX_MODE = 5 OR MNX_MODE = 7
mn_parsave:     dw      0
        ENDIF
mn_lerr:        db      0
mn_foundidx:    dw      0
mn_freeslot:    dw      0
mn_nentries:    dw      0
mn_appendok:    db      0
mn_entval:      dw      0
        IF      MNX_MODE = 2 OR MNX_MODE = 3
mn_need:        dw      0
mn_remflag:     db      0
        ENDIF
        IF      MNX_MODE = 2
mn_indneed:     dw      0
        ENDIF
        IF      MNX_MODE = 2 OR MNX_MODE = 7
mn_freetot:     dw      0
        ENDIF
        IF      MNX_MODE = 2
mn_beststart:   dw      0
mn_bestlen:     dw      0
mn_runstart:    dw      0
mn_curstart:    dw      0
mn_curlen:      dw      0
        ENDIF
        IF      MNX_MODE = 2 OR MNX_MODE = 3
mn_run:         dw      0
mn_res:         dw      0
        ENDIF
mn_oldino:      dw      0
        IF      MNX_MODE = 3 OR MNX_MODE = 5
mn_newino:      dw      0
        ENDIF
        IF      MNX_MODE = 2
mn_oldmode:     dw      0
mn_olduid:      dw      0
mn_oldgid:      dw      0
        ENDIF
        IF      MNX_MODE = 7
mn_oldidx:      dw      0
mn_oldtype:     db      0
        ENDIF
        IF      MNX_MODE = 6
mn_zones2:      dw      0
mn_nino2:       dw      0
mn_itab2:       db      0
mn_first2:      db      0
        ENDIF
        IF      MNX_MODE = 6 OR MNX_MODE = 7
mn_rbwork:      dw      0
mn_rbsrc:       dw      0
mn_rbblk:       dw      0
mn_rbq:         db      0
mn_rboff:       dw      0
mn_rbimglen:    dw      0
        ENDIF
        ENDIF
