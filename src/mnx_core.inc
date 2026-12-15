; mnx_core.inc - shared body of MNXMOD (main) and
; MNXUTL (utility: ENUM), the minix-fs foreign-format
; FSMOD modules (spec 3.7.3 format ID 5), read-only
; first stage.  See mnxmod.z80 for the format
; definition and the entry contract.  The split
; mirrors FS2MOD/FS2UTL: the utility entries live in
; a second module sharing this core (MNX_UTL
; defined).  No routine in this file writes to the
; volume: the only physical operation is DREAD.
mn_bad:
        scf
        ret

; mn_fillbuf: hl = dest, b = count, a = byte.
mn_fillbuf:
        ld      (hl), a
        inc     hl
        djnz    mn_fillbuf
        ret

; --- physical layer: de = record, hl = buffer (FD) ---
mn_rd_dir:
        ld      hl, DIRBUF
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
        ld      a, (hl)
        ld      (g_ver), a
        inc     hl
        ld      a, (hl)
        ld      (g_namelen), a
        inc     hl
        ld      a, (hl)
        ld      (g_isz), a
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
        ld      b, 0
        add     hl, bc
        call    mn_op_cpw               ; imap (de=g_imap)
        inc     hl
        inc     hl
        call    mn_op_cpw               ; zmap
        inc     hl
        inc     hl
        call    mn_op_cpw               ; firstdata
        inc     hl
        inc     hl
        ld      a, (hl)
        ld      (g_logz), a
        inc     hl
        ld      a, (hl)
        or      a
        jp      nz, mn_op_broken
        ld      a, (g_ver)
        cp      1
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
        ld      a, (g_ver)
        cp      3
        ld      a, (g_namelen)
        jr      nz, mn_op_ent2
        add     a, 4
        jr      mn_op_ent
mn_op_ent2:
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
        ; inode table blocks = ceil(ninodes*isz/1024):
        ; isz 32 -> (ninodes+31)/32, isz 64 -> +15)/16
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
        ; firstdata = 2 + imap + zmap + iblocks
        ld      de, 2
        add     hl, de
        ld      de, (g_imap)
        add     hl, de
        ld      de, (g_zmap)
        add     hl, de
        ld      (g_itab), hl            ; provisional below
        ld      de, (g_first)
        or      a
        sbc     hl, de
        jp      nz, mn_op_broken
        ; inode table starts at 2 + imap + zmap
        ld      hl, 2
        ld      de, (g_imap)
        add     hl, de
        ld      de, (g_zmap)
        add     hl, de
        ld      (g_itab), hl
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
        ; root inode must be a directory
        ld      hl, 1
        call    mn_inode
        jp      c, mn_op_broken
        ld      a, (mn_mode + 1)
        and     0f0h
        cp      040h
        jp      nz, mn_op_broken
        or      a
        ret
mn_op_broken:
        ld      a, 1
        ld      (mn_broken), a
        scf
        ret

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
        ld      hl, (mn_curino)
        dec     hl                      ; index
        ld      a, (g_isz)
        cp      32
        jr      nz, mn_in_64
        ; 8 inodes per record, offset (idx&7)*32
        ld      a, l
        and     7
        add     a, a
        add     a, a
        add     a, a
        add     a, a
        add     a, a
        ld      (mn_off), a
        ld      b, 3
        jr      mn_in_rec
mn_in_64:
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
mn_in_rec:
        srl     h
        rr      l
        djnz    mn_in_rec
        ld      de, (g_itab)
        ex      de, hl
        add     hl, hl
        add     hl, hl                  ; itab block -> record
        add     hl, de                  ; + record in table
        ex      de, hl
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
        ld      a, (g_ver)
        cp      1
        jr      nz, mn_in_v2
        ld      hl, INOCPY + 4
        ld      de, mn_size
        ld      bc, 4
        ldir
        ld      hl, INOCPY + 8
        ld      de, mn_epoch
        ld      bc, 4
        ldir
        jr      mn_in_mode
mn_in_v2:
        ld      hl, INOCPY + 8
        ld      de, mn_size
        ld      bc, 4
        ldir
        ld      hl, INOCPY + 16
        ld      de, mn_epoch
        ld      bc, 4
        ldir
mn_in_mode:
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
        ld      c, a
        call    mn_slot_off
        ld      a, (g_ver)
        cp      1
        ld      hl, INOCPY + 14
        jr      z, mn_zp_addr
        ld      hl, INOCPY + 24
mn_zp_addr:
        add     hl, de
        jp      mn_ptr_at

; mn_slot_off: c = slot/entry index (low byte) ->
; de = byte offset (x2 v1, x4 v2/v3).
mn_slot_off:
        ld      a, c
        add     a, a
        ld      e, a
        ld      d, 0
        ld      a, (g_ver)
        cp      1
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
        ld      a, (g_ver)
        cp      1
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

; mn_ind_entry: hl = indirect zone, de = entry index
; -> hl = zone number.  Reads one record of the
; indirect block into IDXBUF.  Carry = corrupt / I/O.
mn_ind_entry:
        ld      (mn_idx), de
        call    mn_zone_ok
        ret     c
        ld      a, h
        or      l
        ret     z                       ; hole indirect
        call    mn_zone_rec
        ld      (mn_rec), hl
        ; entries per record: v1 128, v2/v3 64
        ld      hl, (mn_idx)
        ld      a, (g_ver)
        cp      1
        jr      nz, mn_ie_64
        ld      b, 7
        jr      mn_ie_sh
mn_ie_64:
        ld      b, 6
mn_ie_sh:
        srl     h
        rr      l
        djnz    mn_ie_sh
        ld      de, (mn_rec)
        add     hl, de
        ex      de, hl
        ld      hl, IDXBUF
        call    C_DREAD
        ret     c
        ld      a, (mn_idx)
        ld      c, a
        ld      a, (g_ver)
        cp      1
        jr      nz, mn_ie_m64
        ld      a, c
        and     127
        ld      c, a
        jr      mn_ie_off
mn_ie_m64:
        ld      a, c
        and     63
        ld      c, a
mn_ie_off:
        call    mn_slot_off
        ld      hl, IDXBUF
        add     hl, de
        call    mn_ptr_at
        ret     c
        jp      mn_zone_ok

; mn_zone_at: hl = file block index, INOCPY = inode
; -> hl = zone number (0 = hole).  Direct 7, single
; and double indirect.  Carry = beyond double
; indirect (corrupt on this medium) / corrupt zone.
; Clobbers IDXBUF.  INOCPY is preserved.
mn_zone_at:
        ld      (mn_bidx), hl
        ld      de, 7
        or      a
        sbc     hl, de
        jr      nc, mn_za_ind
        ld      a, (mn_bidx)
        call    mn_zone_ptr
        ret     c
        jp      mn_zone_ok
mn_za_ind:
        ; ppb = pointers per block: v1 512, v2/v3 256
        ld      hl, (mn_bidx)
        ld      de, 7
        or      a
        sbc     hl, de                  ; hl = idx - 7
        ld      (mn_idx), hl
        ld      de, 256
        ld      a, (g_ver)
        cp      1
        jr      nz, mn_za_ppb
        ld      de, 512
mn_za_ppb:
        ld      (mn_ppb), de
        or      a
        sbc     hl, de
        jr      nc, mn_za_dbl
        ld      a, 7
        call    mn_zone_ptr
        ret     c
        ld      de, (mn_idx)
        jp      mn_ind_entry
mn_za_dbl:
        ld      hl, (mn_idx)
        ld      de, (mn_ppb)
        or      a
        sbc     hl, de                  ; idx - 7 - ppb
        ; outer = hl / ppb, inner = hl % ppb (ppb is
        ; 256 or 512: shifts)
        ld      (mn_idx), hl
        ld      a, (g_ver)
        cp      1
        jr      nz, mn_za_d256
        ld      a, l
        ld      (mn_inner), a
        ld      a, h
        and     1
        ld      (mn_inner + 1), a
        ld      a, h
        srl     a                       ; outer = idx >> 9
        ld      l, a
        ld      h, 0
        jr      mn_za_outer
mn_za_d256:
        ld      a, l
        ld      (mn_inner), a
        xor     a
        ld      (mn_inner + 1), a
        ld      l, h
        ld      h, 0
mn_za_outer:
        ; hl = outer; must be < ppb
        ld      de, (mn_ppb)
        push    hl
        or      a
        sbc     hl, de
        pop     hl
        jp      nc, mn_bad              ; triple range
        ld      (mn_outer), hl
        ld      a, 8
        call    mn_zone_ptr
        ret     c
        ld      de, (mn_outer)
        call    mn_ind_entry
        ret     c
        ld      de, (mn_inner)
        jp      mn_ind_entry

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
        ld      a, (g_entsz)
        cp      16
        jr      z, mn_de_sh4
        cp      32
        jr      z, mn_de_sh5
        ld      b, 6
        jr      mn_de_sh
mn_de_sh4:
        ld      b, 4
        jr      mn_de_sh
mn_de_sh5:
        ld      b, 5
mn_de_sh:
        xor     a
        ld      (mn_off3), a
mn_de_shlp:
        add     hl, hl
        ld      a, (mn_off3)
        rla
        ld      (mn_off3), a
        djnz    mn_de_shlp
        ld      (mn_off), hl            ; offset low 16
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
        ; block index = offset >> 10 (24-bit offset)
        ld      a, (mn_off + 1)
        srl     a
        srl     a
        ld      l, a
        ld      a, (mn_off3)
        add     a, a
        add     a, a
        add     a, a
        add     a, a
        add     a, a
        add     a, a
        or      l
        ld      l, a
        ld      a, (mn_off3)
        srl     a
        srl     a
        ld      h, a
        call    mn_zone_at
        ret     c
        ld      a, h
        or      l
        jr      z, mn_de_hole
        call    mn_zone_rec
        ; record within the zone: (offset & 1023)>>8
        ld      a, (mn_off + 1)
        and     3
        ld      e, a
        ld      d, 0
        add     hl, de
        ex      de, hl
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
mn_unhandle:
        ld      a, h
        or      l
        ret     nz
        ld      hl, 1
        ret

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
; mn_shl16: hl <<= b.  mn_pack_add: hl += a << b.
mn_shl16:
        ld      a, b
        or      a
        ret     z
mn_sh16_lp:
        add     hl, hl
        djnz    mn_sh16_lp
        ret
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
mn_masks:
        db      3, 7, 15, 31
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

        IF      NOT DEFINED MNX_UTL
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
        ld      a, (g_ver)
        cp      1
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
        ld      a, (g_ver)
        cp      1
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
        ld      a, (g_ver)
        cp      1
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
; (mn_fndino), (mn_parent), mn_comp/mn_cand of the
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
        ld      (mn_parent), hl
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
        ld      (mn_parent), hl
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
        ld      (mn_parent), hl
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

; mn_follow: (mn_fndino) + (mn_parent) -> follow a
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
        ld      hl, (mn_parent)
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
        ld      (mn_parent), hl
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
        ld      hl, (mn_parent)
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
        ld      hl, (mn_parent)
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
        ld      (mn_parent), hl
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
        call    C_DREAD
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

        IF      DEFINED MNX_UTL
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
        call    C_DREAD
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

; --- variables ---
mn_broken:      db      0
mn_skipf:       db      0
g_ver:          db      0
g_namelen:      db      0
g_entsz:        db      0
g_isz:          db      0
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
mn_parent:      dw      0
mn_mode:        dw      0
mn_size:        ds      4
mn_epoch:       ds      4
mn_eidx:        dw      0
mn_off:         dw      0
mn_off3:        db      0
mn_clen:        db      0
mn_candlen:     db      0
mn_fold:        db      0
mn_attrv:       db      0
mn_start:       dw      0
mn_bidx:        dw      0
mn_idx:         dw      0
mn_ppb:         dw      0
mn_inner:       dw      0
mn_outer:       dw      0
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
        IF      NOT DEFINED MNX_UTL
mn_src:         dw      0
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
        IF      DEFINED MNX_UTL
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
mn_comp:        ds      60
mn_cand:        ds      60
; Tail cells live in the FSMSCR hole past SYNENT
; (+96..+140), not in the module body: the body may
; end near the seat top (0DF80h) and the call stack
; descends from 0E000h into it on deep IOCS paths
; (the FATMOD measured lesson).
mn_rec          equ     FSMSCR + 96
mn_ptr          equ     FSMSCR + 98
mn_rem          equ     FSMSCR + 100
