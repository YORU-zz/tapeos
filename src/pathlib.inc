; pathlib.inc - PATH/LIBPATH search + cwd helpers for
; standalone consumers (spec 3.7.4).  Rides the ENV
; service (RST 08H 5Fh) for state and the FSMOD FS2
; services for ver.1 volumes; ver.0/legacy volumes are
; searched at the root only through the compat FS_FIND.
; The including program defines IOCS_BASE and DIRBUF
; (256B) before the include.  The nucleus PL_NAMEBUF cell
; is always the X1 work-page 0xE358 (PL_NAMEBUF), even
; when the including program carries its own NAMEBUF
; label for its embedded layer (fs1prog.inc).
;
; Search order (spec 3.7.4): a name containing ':' or
; a separator resolves directly (no search).  A bare
; name tries the current drive's cwd first (the legacy
; root behaviour when cwd is root), then each
; PATH/LIBPATH entry in order (';'-separated directory
; paths in the FD0:/BIN grammar; an empty entry means
; the cwd).  Entries naming a drive that does not
; exist, a blank/foreign volume, or a subdirectory of
; a ver.0 volume are skipped.  The search never writes
; to a volume (MINFO gate before any FS_BEGIN).
;
; PL_HDIO (2026-12-23, HD0: file layer, spec 2.17):
; with it defined, HD0: is a search drive like FD0:/
; RD0: -- direct HD0:/BIN/NAME, PATH/LIBPATH entries
; HD0:/BIN, and pl_load sector reads ride the
; resident HDDRV by name resolution.  MINFO has no
; drive 3, so the descriptor block 0 is read through
; HDDRV instead; a non-FS2 HD volume is not searched
; (no compat root path).  HD0: has no ENV cwd cell:
; relative resolution is root-relative.  Only
; PATHRUN defines it for now; the other includers
; (ddmap at its seat cap, use/ovlmgr/procmgr/
; pagebin/fsutil) keep HD0: as a defined not-found.
PL_NAMEBUF      equ     0e358h
        IF      NOT DEFINED CUR_DRV
CUR_DRV         equ     0e904h          ; shared cell cur_drv
        ENDIF
PL_PB           equ     0e9c0h          ; FSMPB (spec 3.7.2)

; pl_env_path / pl_env_lib: -> hl = PATH / LIBPATH
; string (state block; do not write).  Carry set on a
; kernel without the ENV service (pre-v7): hl then
; points at the built-in defaults, so search still
; works read-only.
pl_env_path:
        xor     a
        ld      de, pl_def_path
        jr      pl_env
pl_env_lib:
        ld      a, 2
        ld      de, pl_def_lib
        jr      pl_env
pl_def_path:
        db      "FD0:/BIN;RD0:/BIN", 0
pl_def_lib:
        db      "FD0:/SHARE;FD0:/LIB;RD0:/SHARE;RD0:/LIB", 0

; pl_cwd: b = drive -> hl = cwd LE32 cell (0 = root),
; carry = no ENV service / bad drive (hl = pl_zero).
pl_cwd:
        IF      DEFINED PL_HDIO
        ld      a, b
        cp      3
        jr      nz, pl_cwd_env
        ld      hl, pl_zero             ; HD0: root-relative
        or      a
        ret
pl_cwd_env:
        ENDIF
        ld      a, 4
        ld      de, pl_zero
pl_env:                                 ; a = ENV op, de = default
        rst     008h
        db      05fh                    ; ENV service
        ret     nc
        ex      de, hl
        scf
        ret
pl_zero:
        db      0, 0, 0, 0

; pl_search: hl = name text, a = 0 PATH / 1 LIBPATH,
; b = current drive.  Carry clear = found:
;   (pl_f_drv) drive, (pl_f_ver1) 1 = ver.1 (PB also
;   filled), (pl_f_start) LE32, (pl_f_size) LE32,
;   (pl_f_load) LE16 recorded load, (pl_f_name) name16.
; Carry set = not found.  Clobbers DIRBUF, NAMEBUF,
; FSMPB and the fs layer state (re-established for
; CUR_DRV on exit when it was moved).
pl_search:
        ld      (pl_name_ptr), hl
        ld      (pl_kind), a
        ld      a, b
        ld      (pl_cur), a
        ; direct form?  ':' or separator in the name
        ld      hl, (pl_name_ptr)
pl_direct_scan:
        ld      a, (hl)
        or      a
        jp      z, pl_bare
        cp      ':'
        jr      z, pl_direct
        cp      '/'
        jr      z, pl_direct
        cp      05ch
        jr      z, pl_direct
        inc     hl
        jr      pl_direct_scan
pl_direct:
        ld      a, (pl_cur)
        ld      (pl_try_drv), a
        ld      hl, (pl_name_ptr)
        ld      a, (hl)
        call    pl_upcase
        cp      'F'
        jr      z, pl_direct_fd
        IF      DEFINED PL_HDIO
        cp      'H'
        jr      z, pl_direct_hd
        ENDIF
        cp      'R'
        jr      nz, pl_direct_go
        inc     hl
        ld      a, (hl)
        call    pl_upcase
        cp      'D'
        jr      nz, pl_direct_go
        inc     hl
        ld      a, (hl)
        cp      '0'
        jr      nz, pl_direct_go
        inc     hl
        ld      a, (hl)
        cp      ':'
        jr      nz, pl_direct_go
        ld      a, 1
        ld      (pl_try_drv), a
        jr      pl_direct_go
pl_direct_fd:
        inc     hl
        ld      a, (hl)
        call    pl_upcase
        cp      'D'
        jr      nz, pl_direct_go
        inc     hl
        ld      a, (hl)
        cp      '0'
        jr      nz, pl_direct_go
        inc     hl
        ld      a, (hl)
        cp      ':'
        jr      nz, pl_direct_go
        xor     a
        ld      (pl_try_drv), a
        IF      DEFINED PL_HDIO
pl_direct_hd:
        inc     hl
        ld      a, (hl)
        call    pl_upcase
        cp      'D'
        jr      nz, pl_direct_go
        inc     hl
        ld      a, (hl)
        cp      '0'
        jr      nz, pl_direct_go        ; HD1:: FS2_PATH refuses
        inc     hl
        ld      a, (hl)
        cp      ':'
        jr      nz, pl_direct_go
        ld      a, 3
        ld      (pl_try_drv), a
        ENDIF
pl_direct_go:
        ld      a, 1
        ld      (pl_root_ok), a         ; FS2_PATH judges
        ld      hl, (pl_name_ptr)
        call    pl_resolve
        ret     nc
        scf
        ret
pl_bare:
        ; 1: current drive cwd (legacy root when root)
        ld      a, (pl_cur)
        ld      (pl_try_drv), a
        ld      a, 1
        ld      (pl_root_ok), a
        ld      hl, (pl_name_ptr)
        call    pl_resolve
        ret     nc
        ; 2: PATH/LIBPATH entries
        ld      a, (pl_kind)
        or      a
        jr      z, pl_entries_path
        call    pl_env_lib
        jr      pl_entries
pl_entries_path:
        call    pl_env_path
pl_entries:
        ld      (pl_ent_ptr), hl
pl_ent_loop:
        ld      hl, (pl_ent_ptr)
        ld      a, (hl)
        or      a
        jp      z, pl_notfound
        ; build candidate: entry ['/'] name into pl_cand;
        ; entry drive from FD0:/RD0: prefix, else current
        ld      a, (pl_cur)
        ld      (pl_try_drv), a
        ld      de, pl_cand
        ld      b, 40
pl_ent_copy:
        ld      a, (hl)
        or      a
        jr      z, pl_ent_done
        cp      ';'
        jr      z, pl_ent_done
        ld      (de), a
        inc     hl
        inc     de
        djnz    pl_ent_copy
        ; entry longer than the 40-char candidate cap
        ; (a PATH string may now run to 127 chars):
        ; the candidate is truncated, but pl_ent_next
        ; must still land on the real ';' / NUL, not
        ; mid-entry, or the tail would be retried as
        ; a bogus entry of its own.
pl_ent_scan:
        ld      a, (hl)
        or      a
        jr      z, pl_ent_done
        cp      ';'
        jr      z, pl_ent_done
        inc     hl
        jr      pl_ent_scan
pl_ent_done:
        ld      (pl_ent_next), hl       ; at ';' or NUL
        xor     a
        ld      (de), a
        ; drive prefix?  cand[0..3] = FD0: / RD0:
        ld      hl, pl_cand
        ld      a, (hl)
        call    pl_upcase
        cp      'F'
        jr      z, pl_ent_fd
        IF      DEFINED PL_HDIO
        cp      'H'
        jr      z, pl_ent_hd
        ENDIF
        cp      'R'
        jr      nz, pl_ent_nodrv
        inc     hl
        ld      a, (hl)
        call    pl_upcase
        cp      'D'
        jr      nz, pl_ent_nodrv
        inc     hl
        ld      a, (hl)
        cp      '0'
        jr      z, pl_ent_rd0
        cp      '1'
        jp      nz, pl_ent_skip         ; RD2+: no device
        inc     hl
        ld      a, (hl)
        cp      ':'
        jr      nz, pl_ent_nodrv
        ld      a, 2
        ld      (pl_try_drv), a
        jr      pl_ent_join
pl_ent_rd0:
        inc     hl
        ld      a, (hl)
        cp      ':'
        jr      nz, pl_ent_nodrv
        ld      a, 1
        ld      (pl_try_drv), a
        jr      pl_ent_join
pl_ent_fd:
        inc     hl
        ld      a, (hl)
        call    pl_upcase
        cp      'D'
        jr      nz, pl_ent_nodrv
        inc     hl
        ld      a, (hl)
        cp      '0'
        jp      nz, pl_ent_skip         ; FD1: no device
        inc     hl
        ld      a, (hl)
        cp      ':'
        jr      nz, pl_ent_nodrv
        xor     a
        ld      (pl_try_drv), a
        jr      pl_ent_join
        IF      DEFINED PL_HDIO
pl_ent_hd:
        inc     hl
        ld      a, (hl)
        call    pl_upcase
        cp      'D'
        jr      nz, pl_ent_nodrv
        inc     hl
        ld      a, (hl)
        cp      '0'
        jp      nz, pl_ent_skip          ; HD1: no device
        inc     hl
        ld      a, (hl)
        cp      ':'
        jr      nz, pl_ent_nodrv
        ld      a, 3
        ld      (pl_try_drv), a
        jr      pl_ent_join
        ENDIF
pl_ent_nodrv:
        ; a ':' anywhere else names an unknown device
        ld      hl, pl_cand
pl_ent_colon:
        ld      a, (hl)
        or      a
        jr      z, pl_ent_join
        cp      ':'
        jr      z, pl_ent_skip
        inc     hl
        jr      pl_ent_colon
pl_ent_join:
        ; root-ok for ver.0: entry is "", ".", "FD0:",
        ; "FD0:/", "RD0:", "RD0:/" (after drive strip the
        ; rest is empty, "." or "/")
        ld      hl, pl_cand + 3
        ld      a, (hl)
        cp      ':'
        ld      hl, pl_cand
        jr      nz, pl_ent_rootchk
        ; drive named: skip "XX0:" prefix
        ld      de, 4
        add     hl, de
pl_ent_rootchk:
        xor     a
        ld      (pl_root_ok), a
        ld      a, (hl)
        or      a
        jr      z, pl_ent_root
        cp      '/'
        jr      z, pl_ent_slash
        cp      '.'
        jr      nz, pl_ent_append
        inc     hl
        ld      a, (hl)
        or      a
        jr      nz, pl_ent_append
pl_ent_root:
        ld      a, 1
        ld      (pl_root_ok), a
        jr      pl_ent_append
pl_ent_slash:
        inc     hl
        ld      a, (hl)
        or      a
        jr      z, pl_ent_root
pl_ent_append:
        ; de = end of cand; add '/' unless cand empty or
        ; ends with ':' or '/'
        ld      hl, pl_cand
        ld      de, pl_cand
pl_ent_end:
        ld      a, (hl)
        or      a
        jr      z, pl_ent_atend
        inc     hl
        jr      pl_ent_end
pl_ent_atend:
        ex      de, hl                  ; de = end
        ld      hl, pl_cand
        or      a
        sbc     hl, de
        jr      z, pl_ent_name          ; empty entry: cwd
        dec     de
        ld      a, (de)
        inc     de
        cp      ':'
        jr      z, pl_ent_name
        cp      '/'
        jr      z, pl_ent_name
        ld      a, '/'
        ld      (de), a
        inc     de
pl_ent_name:
        ld      hl, (pl_name_ptr)
        ld      b, 17
pl_ent_ncopy:
        ld      a, (hl)
        ld      (de), a
        or      a
        jr      z, pl_ent_try
        inc     hl
        inc     de
        djnz    pl_ent_ncopy
        xor     a
        ld      (de), a
pl_ent_try:
        ld      hl, pl_cand
        call    pl_resolve
        ret     nc
pl_ent_skip:
        ld      hl, (pl_ent_next)
        ld      a, (hl)
        or      a
        jr      z, pl_notfound
        inc     hl                      ; past ';'
        ld      (pl_ent_ptr), hl
        jp      pl_ent_loop
pl_notfound:
        scf
        ret

; pl_resolve: hl = candidate path, (pl_try_drv) drive,
; (pl_root_ok) ver.0 root permission.  Carry clear =
; found (pl_f_* filled).  The candidate may carry a
; drive prefix (FS2_PATH honours it; the ver.0 path
; uses pl_try_drv and the bare name).
pl_resolve:
        ld      (pl_cand_ptr), hl
        IF      DEFINED PL_HDIO
        ld      a, (pl_try_drv)
        cp      3
        jr      nz, pl_res_minfo
        ld      de, 0                   ; descriptor block 0
        ld      hl, DIRBUF
        ld      a, 1
        call    pl_hd_io
        ret     c                       ; no HDDRV / no device
        jr      pl_res_desc
pl_res_minfo:
        ENDIF
        ld      a, (pl_try_drv)
        ld      hl, DIRBUF
        call    C_MINFO                 ; a = drive
        ret     c                       ; blank/foreign/absent
pl_res_desc:
        ld      a, (DIRBUF + 4)
        cp      3
        jr      nz, pl_res_ver0
        ld      a, (DIRBUF + 14)
        and     2
        jr      z, pl_res_ver0
        ; ver.1: FS2_PATH with that drive's cwd
        ld      hl, PL_PB
        ld      b, 64
        xor     a
pl_res_clr:
        ld      (hl), a
        inc     hl
        djnz    pl_res_clr
        ld      a, (pl_try_drv)
        ld      (PL_PB), a
        ld      b, a
        call    pl_cwd                  ; hl = cwd cell
        ld      de, PL_PB + 18
        ld      bc, 4
        ldir
        ld      hl, (pl_cand_ptr)
        ld      (PL_PB + 36), hl
        rst     008h
        db      059h                    ; FS2_PATH
        ret     c
        ld      a, (PL_PB + 1)
        and     2
        jr      nz, pl_res_no           ; a directory
        ld      a, (PL_PB)
        ld      (pl_f_drv), a
        ld      a, 1
        ld      (pl_f_ver1), a
        ld      hl, PL_PB + 22
        ld      de, pl_f_start
        ld      bc, 4
        ldir
        ld      hl, PL_PB + 26
        ld      de, pl_f_size
        ld      bc, 4
        ldir
        ld      hl, (PL_PB + 30)
        ld      (pl_f_load), hl
        ld      hl, PL_PB + 2
        ld      de, pl_f_name
        ld      bc, 16
        ldir
        call    pl_copy_cand
        or      a
        ret
pl_res_no:
        scf
        ret
pl_res_ver0:
        IF      DEFINED PL_HDIO
        ld      a, (pl_try_drv)
        cp      3
        jr      z, pl_res_no             ; HD0: FS2 volumes only
        ENDIF
        ld      a, (pl_root_ok)
        or      a
        jr      z, pl_res_no
        ; component = after last ':' or '/'; a '/' is
        ; only allowed as the root slash (position 0 or
        ; right after a drive prefix at position 4)
        ld      hl, (pl_cand_ptr)
        ld      (pl_comp), hl
        ld      b, 0                    ; position
pl_res_scan:
        ld      a, (hl)
        or      a
        jr      z, pl_res_name
        cp      ':'
        jr      z, pl_res_sep
        cp      '/'
        jr      z, pl_res_slash
        cp      05ch                    ; backslash (D5)
        jr      z, pl_res_no
        inc     hl
        inc     b
        jr      pl_res_scan
pl_res_slash:
        ld      a, b
        or      a
        jr      z, pl_res_sep
        cp      4
        jr      nz, pl_res_no
pl_res_sep:
        inc     hl
        ld      (pl_comp), hl
        inc     b
        jr      pl_res_scan
pl_res_name:
        ld      hl, (pl_comp)
        ld      a, (hl)
        or      a
        jr      z, pl_res_no
        ; PL_NAMEBUF = component, 10 space-padded, case preserved
        ld      de, PL_NAMEBUF
        ld      b, 10
pl_res_npad:
        ld      a, ' '
        ld      (de), a
        inc     de
        djnz    pl_res_npad
        ld      hl, (pl_comp)
        ld      de, PL_NAMEBUF
        ld      b, 10
pl_res_ncopy:
        ld      a, (hl)
        or      a
        jr      z, pl_res_find
        ld      (de), a
        inc     hl
        inc     de
        djnz    pl_res_ncopy
        ld      a, (hl)                 ; name over 10 chars
        or      a
        jr      nz, pl_res_no
pl_res_find:
        ld      a, (CUR_DRV)
        ld      (pl_save_drv), a
        ld      a, (pl_try_drv)
        ld      (CUR_DRV), a
        rst     008h
        db      042h                    ; FS_BEGIN
        jr      c, pl_res_restore
        rst     008h
        db      047h                    ; FS_FIND
        jr      c, pl_res_restore
        ; hl = entry: name10 start+10 size+12 load+14
        push    hl
        ld      de, 10
        add     hl, de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      (pl_f_start), de
        xor     a
        ld      (pl_f_start + 2), a
        ld      (pl_f_start + 3), a
        inc     hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      (pl_f_size), de
        xor     a
        ld      (pl_f_size + 2), a
        ld      (pl_f_size + 3), a
        inc     hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      (pl_f_load), de
        pop     hl
        ld      de, pl_f_name
        ld      bc, 10
        ldir
        ld      b, 6
        ld      a, ' '
pl_res_fpad:
        ld      (de), a
        inc     de
        djnz    pl_res_fpad
        ld      a, (pl_try_drv)
        ld      (pl_f_drv), a
        xor     a
        ld      (pl_f_ver1), a
        call    pl_copy_cand
        call    pl_res_restore
        or      a
        ret
pl_res_restore:
        push    af
        ld      a, (pl_save_drv)
        ld      (CUR_DRV), a
        rst     008h
        db      042h                    ; FS_BEGIN re-establish
        pop     af
        ret

pl_copy_cand:
        ld      hl, (pl_cand_ptr)
        ld      de, pl_f_path
        ld      b, 63
pl_cc_lp:
        ld      a, (hl)
        ld      (de), a
        or      a
        ret     z
        inc     hl
        inc     de
        djnz    pl_cc_lp
        xor     a
        ld      (de), a
        ret

; pl_load: load the found file.  HL = destination
; (0 = recorded load address), BC = capacity bytes.
; Carry = too big / read error.  -> HL = size,
; DE = destination.  Block reads only; the caller
; validates the destination range for its context.
pl_load:
        ld      (pl_ld_dst), hl
        ld      (pl_ld_cap), bc
        ld      hl, (pl_f_size + 2)
        ld      a, h
        or      l
        jp      nz, pl_ld_no            ; over 64KB
        ld      hl, (pl_f_size)
        ld      a, h
        or      l
        jr      z, pl_ld_no             ; empty: not loadable
        ld      de, (pl_ld_cap)
        or      a
        sbc     hl, de
        jr      z, pl_ld_fits
        jr      nc, pl_ld_no
pl_ld_fits:
        ld      hl, (pl_ld_dst)
        ld      a, h
        or      l
        jr      nz, pl_ld_have
        ld      hl, (pl_f_load)
        ld      (pl_ld_dst), hl
pl_ld_have:
        ld      hl, (pl_ld_dst)
        ld      (pl_ld_home), hl
        ld      hl, (pl_f_size)
        ld      de, 255
        add     hl, de
        ld      a, h
        ld      (pl_ld_sec), a          ; sector count
        ld      hl, (pl_f_start)
        ld      (pl_ld_rec), hl
        ld      hl, (pl_f_start + 2)
        ld      a, h
        or      l
        jr      nz, pl_ld_no            ; start past 64K blocks
pl_ld_loop:
        ld      a, (pl_ld_sec)
        or      a
        jr      z, pl_ld_done
        dec     a
        ld      (pl_ld_sec), a
        ld      de, (pl_ld_rec)
        ld      hl, (pl_ld_dst)
        ld      a, (pl_f_drv)
        or      a
        jr      nz, pl_ld_rd
        call    C_DREAD
        jr      pl_ld_chk
pl_ld_rd:
        IF      DEFINED PL_HDIO
        cp      3
        jr      nz, pl_ld_ram
        ld      a, 1
        call    pl_hd_io                ; de/hl already set
        jr      pl_ld_chk
pl_ld_ram:
        ENDIF
        call    C_RREAD
pl_ld_chk:
        ret     c
        ld      hl, (pl_ld_dst)
        ld      de, 256
        add     hl, de
        ld      (pl_ld_dst), hl
        ld      hl, (pl_ld_rec)
        inc     hl
        ld      (pl_ld_rec), hl
        jr      pl_ld_loop
pl_ld_done:
        ld      hl, (pl_f_size)
        ld      de, (pl_ld_home)
        or      a
        ret
pl_ld_no:
        scf
        ret

; pl_upcase: a -> upper case (ASCII letters only).
pl_upcase:
        cp      'a'
        ret     c
        cp      'z' + 1
        ret     nc
        sub     32
        ret

        IF      DEFINED PL_HDIO
; pl_hd_io: PATHRUN seat (4096) cannot embed the
; 547-byte SASI body and the pool resident does
; not survive the PATHRUN seat load itself, so
; HD0: PATH search is a defined failure (empty
; cell, spec 2.17).  Copy to RAM/FD to execute.
pl_hd_io:
        ld      a, 1
        scf
        ret
        ENDIF

pl_name_ptr:    dw      0
pl_cand_ptr:    dw      0
pl_comp:        dw      0
pl_ent_ptr:     dw      0
pl_ent_next:    dw      0
pl_kind:        db      0
pl_cur:         db      0
pl_try_drv:     db      0
pl_root_ok:     db      0
pl_save_drv:    db      0
pl_ld_dst:      dw      0
pl_ld_home:     dw      0
pl_ld_cap:      dw      0
pl_ld_rec:      dw      0
pl_ld_sec:      db      0
pl_f_drv:       db      0
pl_f_ver1:      db      0
pl_f_start:     ds      4
pl_f_size:      ds      4
pl_f_load:      dw      0
pl_f_name:      ds      16
pl_cand:        ds      60      ; 40 entry + / + 17 name + NUL
pl_f_path:      ds      64
