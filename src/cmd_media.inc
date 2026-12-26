; cmd_media.inc - F/W/R/U/I commands (shell front, roadmap 163)
; (common layer since M7 stage 4; the K command lives in
; cmd_kanji.inc, its pixel writer in kanji_<machine>.inc).
; Split in roadmap 163-S1: this file holds only the command
; UIs (parse arguments, call the file layer, report). The
; file layer itself (FS1/legacy directory, allocation,
; load/write services) lives in fs_core.inc (service
; nucleus) and is reached only through the service table
; (spec 11): SVC_FS_BEGIN / SVC_FS_DIR / SVC_FS_PTRS /
; SVC_FS_WRITE / SVC_FS_INIT / SVC_FS_LOAD. The front keeps
; no layer state of its own; the shared cells it touches
; (cur_drv, dirblk, fs_nblk, rd_blocks, fw_*, fr_*) are
; listed in spec 11.
; ---------------------------------------------------------------
; F - list disk files. TMSH TOS specification
; (2026-12-21): each line also shows the block count
; (ceil(size/256), hex) and whether the file is a TOSR
; image (trailer magic + version + body/bitmap size
; equation + no external references, read from the
; file's last records into IDXBUF - the FS1 index
; buffer, reloaded by the next FS_BEGIN). On FS2
; (module-format) volumes the trailer cannot be read
; without a chain-walk service, so files show ???? and
; directories ----: TOS treats FS2 as a foreign format
; (tos-exhibit-spec.md), the stated empty cell.
; Roadmap 247: this command is the
; first file-layer consumer migrated to the RST 08H
; system-call form (spec 12); the other commands still
; call through the service table (coexistence).
; Page display (user request 2026-12-14): after
; rows - 2 rows (DISP_INFO rows, spec 13.6; the drive
; tag line counts as one) the
; listing pauses with a MORE-style prompt before the
; next entry is printed, so a listing that ends exactly
; at a page boundary never prompts. SPACE = next page,
; ENTER = one more line, q / Q / ESC = stop listing
; (same keys as MORE, pager.inc). The prompt line stays
; on screen (the console has no erase-line) and counts
; as the first row of the next page. The minimal
; monitor's F (at most 15 entries)
; needs no paging and is unchanged.
cmd_fdlist:
        rst     008h
        db      SYS_FS_BEGIN
        jr      nc, fl_ok
        ld      hl, msg_nofile
        jp      prtmsg_loop
fl_ok:
        ; roadmap 251: name the current drive either
        ; way (FD: as well as RAMDISK:).
        ld      a, (cur_drv)
        or      a
        ld      hl, msg_fdtag
        jr      z, fl_tag
        ld      hl, msg_rdtag
fl_tag:
        call    C_PRTMSG
        ld      a, 1                    ; tag line = row 1
        ld      (fl_rows), a
        ld      a, (fs_mode)
        cp      3
        jp      nc, fl_ver1             ; module format:
                                        ; ENUM listing
fl_list:
        xor     a
        ld      (dirblk), a
fl_blk:
        rst     008h
        db      SYS_FS_DIR
        jp      c, err_exit
        rst     008h
        db      SYS_FS_PTRS
fl_lp:
        ld      a, (hl)
        or      a
        jr      z, fl_next
        call    fl_page                 ; pause if page full
        jp      c, shell_loop           ; q: stop listing
        push    hl
        push    bc
        ld      b, 10                   ; name (trim at space)
fl_nm:
        ld      a, (hl)
        cp      ' '
        jr      z, fl_nm_done
        inc     hl
        push    hl
        push    bc
        call    C_CONOUT
        pop     bc
        pop     hl
        djnz    fl_nm
fl_nm_done:
        ; roadmap 245: pad the name field to 12 columns so
        ; the size/address columns line up. b = 10 - printed
        ; (0 when the name filled all 10), so the spaces
        ; needed are b + 2.
        inc     b
        inc     b
fl_pad:
        ld      a, ' '
        push    bc
        call    C_CONOUT
        pop     bc
        djnz    fl_pad
        pop     bc
        pop     hl
        push    hl
        push    bc
        ld      de, 12                  ; size
        add     hl, de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ex      de, hl
        call    C_HEX16
        ld      a, ' '
        call    C_CONOUT
        pop     bc
        pop     hl
        push    hl
        push    bc
        ld      de, 14                  ; load address
        add     hl, de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ex      de, hl
        call    C_HEX16
        pop     bc
        pop     hl
        push    hl
        push    bc
        call    fl_blocks_tosr          ; blocks + TOSR mark
        call    C_CRLF
        pop     bc
        pop     hl
        push    hl
        ld      hl, fl_rows
        inc     (hl)
        pop     hl
fl_next:
        ld      de, 16
        add     hl, de
        djnz    fl_lp
        ld      a, (dirblk)
        inc     a
        ld      (dirblk), a
        ld      a, (fs_nblk)
        ld      b, a
        ld      a, (dirblk)
        cp      b
        jp      c, fl_blk
        jp      shell_loop


; fl_ver1: F listing on a module-format volume
; (FS2 today) over the FS2 ENUM service: root
; entries, name16 (directories with a trailing /),
; size hex32, load hex.  Paging as the FS0 list.
fl_ver1:
        ld      hl, 0
        ld      (fl_index), hl
fl_v_chunk:
        ld      hl, 0e9c0h              ; FSMPB
        ld      b, 64
        xor     a
fl_v_clr:
        ld      (hl), a
        inc     hl
        djnz    fl_v_clr
        ld      a, (cur_drv)
        ld      (0e9c0h), a
        ld      hl, fl_buf
        ld      (0e9c0h + 36), hl
        ld      hl, 2
        ld      (0e9c0h + 26), hl
        ld      hl, (fl_index)
        ld      (0e9c0h + 22), hl
        rst     008h
        db      05ch                    ; FS2_ENUM
        jp      c, err_exit
        ld      a, (0e9c0h + 26)
        or      a
        jp      z, shell_loop
        ld      b, a
        ld      hl, fl_buf
fl_v_lp:
        call    fl_page
        jp      c, shell_loop
        push    hl
        push    bc
        ld      b, 16
        ld      c, 0
fl_v_nm:
        ld      a, (hl)
        cp      ' '
        jr      z, fl_v_pad
        inc     hl
        push    hl
        push    bc
        call    C_CONOUT
        pop     bc
        pop     hl
        inc     c
        djnz    fl_v_nm
fl_v_pad:
        pop     de                      ; outer count (keep
        pop     hl                      ; c = name length)
        push    hl
        push    de
        ld      de, 16
        add     hl, de
        ld      a, (hl)
        and     1
        jr      z, fl_v_nodir
        ld      a, '/'
        call    C_CONOUT
        inc     c
fl_v_nodir:
        ld      a, 16                   ; name field 16:
        sub     c                       ; 16+8+1+4+1+4+1+4
        jr      z, fl_v_padded          ; = 39 columns (40
        jr      c, fl_v_padded          ; wraps before CRLF)
        ld      b, a                    ; blocks + TOSR mark
fl_v_pl:
        ld      a, ' '
        push    bc
        call    C_CONOUT
        pop     bc
        djnz    fl_v_pl
fl_v_padded:
        pop     bc
        pop     hl
        push    hl
        push    bc
        ld      de, 26                  ; size high
        add     hl, de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ex      de, hl
        call    C_HEX16
        pop     bc
        pop     hl
        push    hl
        push    bc
        ld      de, 24                  ; size low
        add     hl, de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ex      de, hl
        call    C_HEX16
        ld      a, ' '
        call    C_CONOUT
        pop     bc
        pop     hl
        push    hl
        push    bc
        ld      de, 18                  ; load
        add     hl, de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ex      de, hl
        call    C_HEX16
        pop     bc
        pop     hl
        push    hl
        push    bc
        call    fl_blocks_fs2           ; blocks + ???? mark
        call    C_CRLF
        pop     bc
        pop     hl
        push    hl
        ld      hl, fl_rows
        inc     (hl)
        pop     hl
        ld      de, 32
        add     hl, de
        dec     b
        jp      nz, fl_v_lp
        ld      a, (0e9c0h + 1)
        and     1
        jp      z, shell_loop
        ld      hl, (0e9c0h + 22)
        ld      (fl_index), hl
        jp      fl_v_chunk
fl_index:
        dw      0
fl_buf:
        ds      64

; fl_blocks_tosr: hl = FS0/legacy entry. Print
; " <blocks> TOSR", " <blocks> ----", or ???? when
; the trailer record cannot be read (2026-12-21:
; read errors and sub-32-byte files used to print
; TOSR through the carry return; DIR's finer
; WRAP/RREL/FS1 judgement does not fit the front
; margin, so F stays the coarse form).
fl_blocks_tosr:
        push    hl
        ld      de, 10
        add     hl, de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      (fl_start), de          ; start record
        inc     hl                      ; +12 size
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      (fl_size), de
        ex      de, hl
        call    fl_prblocks             ; hl = size
        pop     hl
        xor     a
        ld      (fl_unk), a
        call    fl_tosrck               ; carry = TOSR
        jr      nc, fl_bt_no
        ld      a, (fl_unk)             ; read error?
        or      a
        ld      hl, msg_flunk
        jr      nz, fl_bt_pr
        ld      hl, msg_fltosr
        jr      fl_bt_pr
fl_bt_no:
        ld      hl, msg_flnotosr
fl_bt_pr:
        jp      C_PRTMSG
; fl_blocks_fs2: hl = FS2 ENUM entry (32B). Print
; " <blocks> ????" (file) or " <blocks> ----" (dir).
fl_blocks_fs2:
        push    hl
        ld      de, 24
        add     hl, de                  ; size low
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      (fl_size), de
        inc     hl                      ; size high
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      (fl_size + 2), de
        ; blocks = ceil(size32 / 256), low 16 bits
        ld      hl, (fl_size)
        ld      a, l
        or      a
        ld      l, h
        ld      h, 0
        jr      z, fl_bf_noround
        inc     hl
fl_bf_noround:
        ld      a, (fl_size + 2)        ; size >> 16: its low
        add     a, h                    ; byte is blocks high
        ld      h, a
        call    fl_prblkhl
        pop     hl
        ld      de, 16
        add     hl, de                  ; attr
        ld      a, (hl)
        and     1
        ld      hl, msg_flnotosr        ; directory
        jr      nz, fl_bt_pr
        ld      hl, msg_flunk           ; file: unknown
        jr      fl_bt_pr
; fl_prblocks: hl = size bytes -> print " " + blocks hex.
fl_prblocks:
        ld      a, l
        or      a
        ld      l, h
        ld      h, 0
        jr      z, fl_prblkhl
        inc     hl
fl_prblkhl:
        push    hl
        ld      a, ' '
        call    C_CONOUT
        pop     hl
        jp      C_HEX16
; fl_tosrck: (fl_start)/(fl_size) -> carry set iff TOSR.
; Reads the trailer records into IDXBUF (see header).
fl_tosrck:
        ld      hl, (fl_size)
        ld      de, 32
        or      a
        sbc     hl, de
        jr      nc, fl_t_go
        or      a                        ; too small: not TOSR
        ret
fl_t_go:
        ; trailer file offset = size - 16; record index
        ; = offset >> 8, byte offset = offset & 255
        ld      hl, (fl_size)
        ld      de, 0 - 16
        add     hl, de
        ld      a, l
        ld      (fl_toff), a
        ld      a, h
        ld      (fl_trec), a            ; records from start
        ld      a, (fl_toff)
        cp      241
        jr      c, fl_t_one             ; trailer in one record
        ; crossing: copy the tail part, then read next
        call    fl_t_read               ; IDXBUF = first rec
        jr      c, fl_t_err
        ld      a, (fl_toff)
        ld      e, a
        ld      d, 0
        ld      hl, IDXBUF
        add     hl, de
        ld      de, fl_trl
        ld      a, (fl_toff)
        ld      b, a
        ld      a, 0
        sub     b                       ; bytes in first rec
        ld      c, a
        ld      b, 0
        push    bc
        ldir
        pop     bc
        ld      a, 16
        sub     c
        ld      (fl_tleft), a
        ld      hl, fl_trec
        inc     (hl)
        call    fl_t_read               ; IDXBUF = next rec
        jr      c, fl_t_err
        ld      hl, IDXBUF
        ld      a, (fl_tleft)
        ld      c, a
        ld      b, 0
        ld      a, 16
        sub     c
        ld      e, a
        ld      d, 0
        ex      de, hl
        ld      hl, fl_trl
        add     hl, de
        ex      de, hl                   ; de = fl_trl + copied
        ldir
        jr      fl_t_check
fl_t_err:
        ld      a, 1
        ld      (fl_unk), a
        scf
        ret
fl_t_one:
        call    fl_t_read
        jr      c, fl_t_err
        ld      a, (fl_toff)
        ld      e, a
        ld      d, 0
        ld      hl, IDXBUF
        add     hl, de
        ld      de, fl_trl
        ld      bc, 16
        ldir
fl_t_check:
        ld      hl, fl_trl
        ld      a, (hl)
        cp      'T'
        jr      nz, fl_t_no
        inc     hl
        ld      a, (hl)
        cp      'R'
        jr      nz, fl_t_no
        inc     hl
        ld      a, (hl)
        cp      1
        jr      nz, fl_t_no
        ld      hl, (fl_trl + 8)        ; body
        ld      de, (fl_trl + 10)       ; bitmap
        add     hl, de
        ld      de, 16
        add     hl, de
        ld      de, (fl_size)
        or      a
        sbc     hl, de
        jr      nz, fl_t_no             ; size equation
        ld      hl, (fl_trl + 12)       ; external refs
        ld      a, h
        or      l
        jr      nz, fl_t_no
        scf
        ret
fl_t_no:
        or      a
        ret
; fl_t_read: IDXBUF <- record (fl_start)+(fl_trec) on
; the current drive. Carry = read error.
fl_t_read:
        ld      hl, (fl_start)
        ld      a, (fl_trec)
        ld      e, a
        ld      d, 0
        add     hl, de
        ex      de, hl                  ; de = record/block
        ld      hl, IDXBUF
        ld      a, (cur_drv)
        or      a
        jp      z, C_DREAD
        jp      C_RREAD
msg_fltosr:
        db      " TOSR", 0
msg_flnotosr:
        db      " ----", 0
msg_flunk:
        db      " ????", 0
fl_start: dw    0
fl_size:  dw    0, 0
fl_toff:  db    0
fl_trec:  db    0
fl_tleft: db    0
fl_trl:   ds    16
fl_unk:   db    0

; fl_page: called before printing each entry, with
; hl = entry and b = entries left in the block (both
; preserved). Returns carry clear to print the entry;
; when the page is full it prompts first (SPACE page,
; ENTER one line) and returns carry set on q / Q / ESC
; to stop the listing.
fl_page:
        push    hl
        push    bc
        rst     008h
        db      061h                    ; DISP_INFO: C = rows
        ld      a, c
        sub     2
        ld      (fl_limit), a
        pop     bc
        pop     hl
        ld      a, (fl_rows)
        push    hl
        ld      hl, fl_limit
        cp      (hl)
        pop     hl
        jr      nc, fl_prompt           ; page full: prompt
        or      a                       ; carry clear: print
        ret
fl_prompt:
        push    hl
        push    bc
        ld      hl, msg_flmore
        call    C_PRTMSG
fl_key:
        call    C_KEYIN
        cp      ' '
        jr      z, fl_pg
        cp      00dh
        jr      z, fl_ln
        cp      'q'
        jr      z, fl_quit
        cp      'Q'
        jr      z, fl_quit
        cp      01bh
        jr      z, fl_quit
        jr      fl_key
fl_pg:
        ld      a, 1                    ; prompt line = row 1
        jr      fl_done
fl_ln:
        ld      a, (fl_limit)
        dec     a                       ; one entry, then prompt
fl_done:
        ld      (fl_rows), a
        call    C_CRLF
        pop     bc
        pop     hl
        or      a                       ; carry clear: print
        ret
fl_quit:
        call    C_CRLF
        pop     bc
        pop     hl
        scf                             ; carry set: stop
        ret
msg_flmore:
        db      "--MORE-- SPACE/ENTER/q ", 0
fl_rows:
        db      0
fl_limit:
        db      23

; W name addr len - save a memory block as a disk file.
; The block's start address is recorded as the load address.
cmd_fdwrite:
        call    skip_sp
        call    parse_name
        jp      c, err_exit
        call    skip_sp
        call    parse_hex               ; de = addr
        jp      c, err_exit
        ld      (fw_addr), de
        call    skip_sp
        call    parse_hex               ; de = len
        jp      c, err_exit
        ld      (fw_len), de
        ld      a, d
        or      e
        jp      z, err_exit             ; len 0 is meaningless
        ; sectors needed = ((len - 1) >> 8) + 1 (no overflow)
        ld      hl, (fw_len)
        dec     hl
        ld      l, h
        ld      h, 0
        inc     hl
        ld      (fw_sec), hl
        ld      hl, (fw_addr)
        ld      (fw_load), hl           ; recorded load = source (110)
        ; directory: establish the layer state, or format a
        ; fresh FS1 directory on a blank medium (the service
        ; does this; see fw_write_core in fs_core.inc).
        ; write it: allocation-inclusive write (service)
        call    SVC_FS_WRITE
        jp      c, err_exit
        call    prt_name
        ld      hl, msg_fdsave
        jp      prtmsg_loop

; R name [addr] - load a disk file to its recorded load
; address, or to addr when given (roadmap 83: load to an
; address other than the recorded one; then G addr runs it).
; The final partial sector goes through DIRBUF so exactly
; <size> bytes land in memory (same semantics as tape TDAT).
cmd_fdread:
        call    skip_sp
        ld      (frd_tok), hl           ; token start (PATH
                                        ; fallback, 3.7.4)
        call    parse_name
        jr      c, frd_path             ; path form / long
        call    skip_sp
        call    parse_hex               ; optional override
        jr      c, frd_load
        ld      (fr_ovr), de
frd_load:
        call    frd_guard               ; pool-seat guard
        jr      c, frd_refuse
        call    lp_record               ; frd_addr + G 4000
                                        ; reload record
                                        ; (cmd_core.inc)
        call    SVC_FS_LOAD
        jr      nc, frd_ok
        ld      hl, 0                   ; drop a stale override
        ld      (fr_ovr), hl
        jr      frd_path                ; PATH/LIBPATH search
frd_refuse:
        ld      hl, 0                   ; drop the override
        ld      (fr_ovr), hl
        ld      hl, msg_hooklive
        jp      prtmsg_loop
frd_ok:
        call    prt_name
        ld      hl, (frd_addr)          ; entry / destination
                                        ; (0 = unknown: omit)
        call    prt_loaded
        jp      shell_loop


; frd_path: PATH/LIBPATH fallback for `r` (spec
; 3.7.4).  The legacy root load missed (or the token
; is a path form); load PATHRUN from the current
; drive root and queue `g 4000 -v TOKEN [OVR]` in
; SEQBUF ahead of any pending segment.  Loading
; PATHRUN overwrites the front, so SVC_FS_LOAD exits
; through kern_return to the minimal monitor, whose
; seq_take runs the queued segment; PATHRUN then
; loads the found program and returns, restoring
; the front.  No PATHRUN on the disk = plain error.
frd_path:
        ; token must be non-empty
        ld      hl, (frd_tok)
        ld      a, (hl)
        or      a
        jp      z, err_exit
        cp      ' '
        jp      z, err_exit
        ; optional override after the token (path form
        ; reaches here without parse_name having run)
        ld      hl, (fr_ovr)
        ld      a, h
        or      l
        jr      nz, frd_have_ovr
        ld      hl, (frd_tok)
frd_skip_tok:
        ld      a, (hl)
        or      a
        jr      z, frd_have_ovr
        cp      ' '
        jr      z, frd_ovr_parse
        inc     hl
        jr      frd_skip_tok
frd_ovr_parse:
        call    skip_sp
        call    parse_hex
        jr      c, frd_have_ovr
        ld      (fr_ovr), de
frd_have_ovr:
        ; build SEQBUF = "g 4000 -v " token [" " ovrhex]
        ;                [";" old-SEQBUF]
        ; stage old SEQBUF in SUBBUF (B23: the old
        ; LINEBUF+48 tail is inside a 63-char line now;
        ; SUBBUF is the cg_reload staging precedent)
        ld      hl, SEQBUF
        ld      de, SUBBUF
        ld      b, 47
        call    seq_copy
        ld      hl, msg_frd_g
        ld      de, SEQBUF
        ld      b, 47
        call    seq_copy                ; de at the NUL
        ld      hl, (frd_tok)
frd_tok_cp:
        ld      a, (hl)
        or      a
        jr      z, frd_tok_done
        cp      ' '
        jr      z, frd_tok_done
        cp      09h
        jr      z, frd_tok_done
        ld      a, e                     ; SEQBUF bound (B23):
        cp      0afh                    ; SEQBUF+47 low byte
        jr      nc, frd_tok_done        ; truncate the token
        ld      a, (hl)
        ld      (de), a
        inc     hl
        inc     de
        jr      frd_tok_cp
frd_tok_done:
        ld      hl, (fr_ovr)
        ld      a, h
        or      l
        jr      z, frd_seq_old
        ld      a, e                     ; room for " XXXX"?
        cp      0aah                    ; (SEQBUF+47 - 5)
        jr      nc, frd_seq_old         ; no: drop override
        ld      a, ' '
        ld      (de), a
        inc     de
        call    frd_hex16               ; hl -> de text
frd_seq_old:
        ld      hl, SUBBUF
        ld      a, (hl)
        or      a
        jr      z, frd_seq_nul
        ld      a, e                     ; room for ';' + rest?
        cp      0afh
        jr      nc, frd_seq_nul          ; none: drop the rest
        ld      a, ';'
        ld      (de), a
        inc     de
frd_old_cp:                             ; bounded append
        ld      a, e
        cp      0afh
        jr      nc, frd_seq_nul
        ld      a, (hl)
        ld      (de), a
        or      a
        jr      z, frd_load_helper
        inc     hl
        inc     de
        jr      frd_old_cp
frd_seq_nul:
        xor     a
        ld      (de), a
frd_load_helper:
        IF      DEFINED FRONT_SEPARATE
        IF      DEFINED HAS_LASTPROG
        call    lp_clear                ; PATHRUN re-records
                                        ; on a 04000h success
        ENDIF
        ENDIF
        ld      hl, 0
        ld      (fr_ovr), hl
        ld      hl, name_pathrun
        ld      de, NAMEBUF
        ld      bc, 10
        ldir
        call    SVC_FS_LOAD             ; overwrites front:
        jp      c, err_exit             ; no PATHRUN here
        jp      shell_loop              ; not reached when the
                                        ; load overlapped (the
                                        ; veneer exits to the
                                        ; monitor); harmless
                                        ; otherwise
; frd_hex16: hl = value, de = dst -> 4 hex digits.
frd_hex16:
        ld      a, h
        call    frd_hex8
        ld      a, l
frd_hex8:
        push    af
        rrca
        rrca
        rrca
        rrca
        call    frd_hex1
        pop     af
frd_hex1:
        and     0fh
        cp      10
        jr      c, frd_hex_num
        add     a, 'A' - 10
        jr      frd_hex_put
frd_hex_num:
        add     a, '0'
frd_hex_put:
        ld      (de), a
        inc     de
        ret
msg_frd_g:      db      "g 4000 -v ", 0
name_pathrun:   db      "PATHRUN   "
frd_tok:        dw      0               ; token start (PATH
                                        ; fallback)
frd_addr:       dw      0               ; R effective load
                                        ; address (lp_record)

; ---------------------------------------------------------------
; Pool-seat load guard (JCON/HOOKSV vs CC seat conflict).
; The MM pool (09000h..0cfffh) holds the HOOKSV/JCON/IME/RMM
; resident bodies, and the IOCS KEYIN/CONOUT/GETLIN seats,
; the cursor_hook JP seat and POLLVEC point into it while
; those stages are live.  A load whose range overlaps the
; pool (CC's resident image 04000h..0bfd8h is the measured
; case) overwrites the bodies under the live seats, and the
; very next prompt print jumps into the loaded image: the
; shell never returns.  There is no free seat to move the
; bodies to (the address ledger is full outside the program
; area), so the load is refused explicitly instead: turn
; the stages off (JCON/IME OFF, or HOOKSV STOP) first, load
; and run, then re-initialise the pool and re-install.
; hook_pool_live: carry set iff a seat operand points into
; the pool.  Clobbers AF/HL.
; ---------------------------------------------------------------
hook_pool_live:
        ld      hl, C_KEYIN + 1
        call    hpl_word
        ret     c
        ld      hl, C_CONOUT + 1
        call    hpl_word
        ret     c
        ld      hl, C_GETLIN + 1
        call    hpl_word
        ret     c
        ld      hl, POLLVEC
        call    hpl_word
        ret     c
        ; cursor_hook ledger seat: probe the assembled
        ; address first, then the relocated one, exactly
        ; as the HOOKSV installer does (spec 2.15)
        ld      hl, 0370ah
        ld      a, (hl)
        cp      0c3h
        jr      z, hpl_cur
        ld      hl, 03395h
        ld      a, (hl)
        cp      0c3h
        jr      nz, hpl_none
hpl_cur:
        inc     hl                      ; operand address
        jp      hpl_word
hpl_none:
        or      a
        ret
; hpl_word: hl = address of a word; carry set iff the word
; lies in 09000h..0cfffh (only the high byte decides).
hpl_word:
        inc     hl
        ld      a, (hl)
        cp      090h
        jr      c, hpl_no
        cp      0d0h
        jr      nc, hpl_no
        scf
        ret
hpl_no:
        or      a
        ret
msg_hooklive:
        db      "HOOK LIVE IN POOL: OFF/STOP FIRST", 13, 10, 0

; frd_guard: carry set = refuse this R load (live pool
; seats and the file's load range overlaps the pool).
; When the file cannot be inspected here (no such file,
; unreadable medium) the guard passes and the load/PATH
; fallback reports as before.  NAMEBUF is preserved by
; the begin/find services for the load that follows.
frd_guard:
        call    hook_pool_live
        ret     nc                      ; no live seats
        call    SVC_FS_BEGIN
        jr      c, frd_g_ok
        call    SVC_FS_FIND             ; hl = entry
        jr      c, frd_g_ok
        ld      de, 12
        add     hl, de                  ; entry + 12: size
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        inc     hl                      ; entry + 14: load
        ld      a, (hl)
        inc     hl
        ld      h, (hl)
        ld      l, a                    ; hl = load, de = size
        ld      a, d
        or      e
        jr      z, frd_g_ok             ; size 0: no overwrite
        push    de
        ld      de, (fr_ovr)            ; R name addr override
        ld      a, d
        or      e
        jr      z, frd_g_keep
        ex      de, hl                  ; hl = override load
frd_g_keep:
        pop     de
        ld      a, h
        cp      0d0h
        jr      nc, frd_g_ok            ; load at/past pool end
        add     hl, de                  ; hl = end (exclusive)
        jr      c, frd_g_refuse         ; wrapped: overlaps
        ld      a, h
        cp      091h
        jr      nc, frd_g_refuse        ; end past 090ffh
        cp      090h
        jr      c, frd_g_ok             ; end below the pool
        ld      a, l
        or      a
        jr      z, frd_g_ok             ; end exactly 09000h
frd_g_refuse:
        scf
        ret
frd_g_ok:
        or      a
        ret

; ---------------------------------------------------------------
; U [drv] - select the current drive for F / W / R (M5).
;   0 = FD (the default at boot), 1 = RD0, 2 = RD1 (X1
;   classic). Without an argument, prints the current
;   selection. Selecting a RAMDISK unit before it is
;   configured (I command) is an error.
; ---------------------------------------------------------------
cmd_usedrv:
        call    skip_sp
        ld      a, (hl)
        or      a
        jr      z, ud_show              ; no argument: report
        call    parse_hex               ; de = drive number
        jp      c, err_exit
        ld      a, d
        or      a
        jp      nz, err_exit
        ld      a, e
        or      a
        jr      z, ud_set               ; drive 0 (a = 0)
        cp      1
        jr      z, ud_rdchk
        IF      DEFINED EXTIOCS
        cp      2
        jr      nz, ud_bad
        ld      a, 2
        jr      ud_rdchk
ud_bad:
        ENDIF
        jp      err_exit
ud_rdchk:
        ; a = unit drive: query it (RINIT hl = 0 swaps the
        ; unit in on X1 classic) and keep the selection
        ; only when configured.
        ld      (ri_unit), a
        ld      a, (cur_drv)
        ld      (ri_savdrv), a
        ld      a, (ri_unit)
        ld      (cur_drv), a
        ld      hl, 0
        call    C_RINIT                 ; query
        ld      hl, (rd_blocks)
        ld      a, h
        or      l
        jr      nz, ud_show              ; keep cur_drv
        ld      a, (ri_savdrv)
        ld      (cur_drv), a
        jp      err_exit
ud_set:
        ld      (cur_drv), a
ud_show:
        ld      a, (cur_drv)
        or      a
        jr      nz, ud_rd
        ld      hl, msg_drv0
        jp      prtmsg_loop
ud_rd:
        IF      DEFINED EXTIOCS
        cp      2
        ld      hl, msg_drv2
        jr      z, ud_prt
        ENDIF
        ld      hl, msg_drv1
ud_prt:
        jp      prtmsg_loop

; ---------------------------------------------------------------
; I [blocks] - initialise / reconfigure the RAMDISK (M5).
;   The argument is a hex block count (1..100h; one block is
;   256 bytes, so 100h blocks = 64 KB - the in-fiction IOCS
;   spec maximum). Initialising (re)formats the RAMDISK: a
;   fresh FS1 TOSD directory is written and previous content
;   is lost (dynamic reconfiguration, ep.47, is a resize +
;   format here). Counts below 4 blocks are rejected (the
;   FS1 minimum: directory 2 + index 1 + data 1). Without an
;   argument, prints the current configuration. On success
;   "RD-OK" + the granted block count (LE16) is written to
;   RDSIG for the harness.
; ---------------------------------------------------------------
cmd_raminit:
        ld      a, 1
        ld      (ri_unit), a            ; target RD0
        xor     a
        ld      (ri_form), a            ; 0 = free RDBIG after
        call    skip_sp
        IF      DEFINED EXTIOCS
        ; "I 2 ..." targets RD1 (2026-12-17); a bare "I 2"
        ; reports RD1. The token must be exactly "2" (a
        ; longer hex token like 2F is a size for RD0).
        ld      a, (hl)
        cp      '2'
        jr      nz, ri_no2
        inc     hl
        ld      a, (hl)
        or      a
        jr      z, ri_u2
        cp      ' '
        jr      z, ri_u2sp
        dec     hl
        jr      ri_no2
ri_u2sp:
        call    skip_sp
ri_u2:
        ld      a, 2
        ld      (ri_unit), a
ri_no2:
        call    ri_swapin              ; active unit = target
        ENDIF
        ld      a, (hl)
        or      a
        IF      DEFINED EXTIOCS
        jp      z, ri_show              ; no argument: report
                                        ; (jp: the I M block
                                        ; below puts ri_show
                                        ; past jr range)
        ELSE
        jr      z, ri_show              ; no argument: report
        ENDIF
        IF      DEFINED EXTIOCS
        ; Roadmap 178: "M" as the first token selects the
        ; main-memory pool backing (X1 classic only). "M"
        ; is not a hex digit, so it cannot be a size; a pool
        ; extent named "M" is no longer addressable here
        ; (the same class of limitation as the hex-name rule
        ; of roadmap 121). Lowercase is accepted too.
        ld      a, (hl)
        cp      'G'
        jr      z, ri_g_tok             ; GRAM composite (194)
        cp      'g'
        jr      z, ri_g_tok
        cp      'M'
        jr      z, ri_mm
        cp      'm'
        jp      nz, ri_notmm
ri_mm:
        ; peek the next char without consuming: the token
        ; must be exactly "M" (NUL) or "M ..." (space).
        push    hl
        inc     hl
        ld      a, (hl)
        pop     hl
        or      a
        jr      z, ri_mmgo              ; "I M": keep size
        cp      ' '
        jp      nz, ri_notmm            ; "M..." is a name
ri_mmgo:
        inc     hl                      ; past 'M'
        call    skip_sp                 ; hl -> count or NUL
        ld      a, (hl)
        or      a
        jr      z, ri_mmkeep            ; no count: keep size
        call    parse_hex               ; de = blocks
        jp      c, err_exit
        ld      a, d
        or      e
        jp      z, err_exit             ; 0 is the RINIT query
        ld      h, d
        ld      l, e
        jr      ri_mmset
ri_mmkeep:
        ld      hl, (rd_blocks)         ; current size
        ld      a, h
        or      l
        jp      z, err_exit             ; not configured yet:
                                        ; no size to keep
ri_mmset:
        ld      a, 1
        ld      (rd_reqback), a         ; ask for MM backing
        ; TMSH TOS specification: I M is a pool demand,
        ; so the pool auto-grows to hold the chain
        ; (N I no longer exists to pre-size it).
        push    hl
        ld      a, h
        or      a
        ld      a, l
        jr      z, ri_mm_ens
        ld      a, 63                   ; > 62: cannot grow
ri_mm_ens:
        call    pg_ensure
        pop     hl
        jp      c, err_exit             ; pool cannot grow
        call    ri_rinit                 ; hl = granted blocks
        jp      c, err_exit             ; pool full / not init:
                                        ; RINIT leaves the live
                                        ; configuration untouched
        jp      ri_format               ; shared format + report
; ---------------------------------------------------------------
; Roadmap 194: "I G [n]" selects the GRAM composite
; backing (GRAM 48 KB + main-memory pool area 16 KB =
; 64 KB; spec 2.4). Setup goes through the resource layer
; and the window driver, in that order: load GRAMSV,
; acquire the plane (owner 'R'), initialise it hidden,
; then load GWDRV (evicting GRAMSV; ownership survives in
; the GRAMST cells), initialise it in display-bank-storage
; mode and read back the storage bank / page count. Only
; then does RINIT (rd_reqback = 2) make the composite
; live; the kernel segment transfer itself is direct at
; block granularity because the GWDRV image cannot stay
; resident (its 0x9000 seat is segment B). GRAMSV/GWDRV
; are loaded from drive 0 (the FD); a disk without them
; is a defined failure. Loading them evicts the 0x9000
; pool seat, so pool images are lost, and entering from
; the MM backing is refused (the module loads would
; destroy the live RAMDISK chain): go through EMM first.
; A pool extent named "G" is no longer addressable here
; (the same limitation as "M"). No count keeps the
; current size, or 128 blocks when unconfigured
; (the RD128 + store64 dd-mmap split default; an
; explicit count up to 256 keeps the composite).
; ---------------------------------------------------------------
ri_g_tok:
        push    hl
        inc     hl
        ld      a, (hl)
        pop     hl
        or      a
        jr      z, ri_g_go
        cp      ' '
        jp      nz, ri_notmm            ; "G..." is a name
ri_g_go:
        inc     hl                      ; past 'G'
        call    skip_sp
        ld      a, (hl)
        or      a
        jr      z, ri_g_keep
        call    parse_hex               ; de = blocks
        jp      c, err_exit
        ld      a, d
        or      e
        jp      z, err_exit
        ld      h, d
        ld      l, e
        jr      ri_g_have
ri_g_keep:
        ld      hl, (rd_blocks)
        ld      a, h
        or      l
        jr      nz, ri_g_have
        ld      hl, 128                 ; unconfigured: RD128 default (dd-mmap split)
ri_g_have:
        ld      (ri_gcnt), hl
        ld      a, (rd_back)
        cp      1
        jp      z, err_exit             ; MM live: via EMM first
        cp      2
        jr      z, ri_g_rinit           ; already composite
        ; pool-seat guard: GRAMSV/GWDRV load to 09000h, so
        ; live HOOKSV/JCON/IME/RMM seats refuse explicitly
        ; (the acquire check alone would come after the
        ; load that destroys their bodies)
        call    hook_pool_live
        jr      nc, ri_g_acquire
        ld      hl, msg_hooklive
        jp      prtmsg_loop
ri_g_acquire:
        ; acquire + initialise through GRAMSV (193)
        ld      hl, ri_g_gramsv
        call    ri_g_load
        jp      c, err_exit             ; no GRAMSV on drive 0
        ld      a, 2
        ld      (ri_gidx), a            ; acquire
        ld      a, 'R'
        call    ri_g_call
        jp      c, err_exit             ; plane held by another
        ld      a, 3
        ld      (ri_gidx), a            ; init
        ld      a, 'R'
        ld      e, 1                    ; hide, then clear
        call    ri_g_call
        jr      c, ri_g_relerr
        ; probe the storage form through GWDRV (192)
        ld      hl, ri_g_gwdrv
        call    ri_g_load
        jr      c, ri_g_relerr          ; no GWDRV on drive 0
        ld      a, 1
        ld      (ri_gidx), a            ; init
        ld      a, 1                    ; display-bank storage
        call    ri_g_call
        jr      c, ri_g_relerr
        ld      a, 2
        ld      (ri_gidx), a            ; info
        call    ri_g_call               ; b = bank, c = pages
        ld      a, c
        cp      12
        jr      nz, ri_g_relerr         ; no 48 KB storage
        ld      a, b
        or      a
        jr      z, ri_g_bank0
        ld      a, 010h                 ; access-bank bit
ri_g_bank0:
        ld      (rd_gbank), a
ri_g_rinit:
        ld      a, 2
        ld      (rd_reqback), a
        ld      hl, (ri_gcnt)
        call    ri_rinit
        jr      c, ri_g_relerr
        jp      ri_format
ri_g_relerr:
        ; setup failed after acquiring: release through
        ; GRAMSV (reloaded; segment B is not live yet).
        ld      hl, ri_g_gramsv
        call    ri_g_load
        jp      c, err_exit
        ld      a, 4
        ld      (ri_gidx), a            ; release
        ld      a, 'R'
        call    ri_g_call
        jp      err_exit
; ri_g_load: hl = 10-byte name -> load the module from
; drive 0 to its recorded address (0x9000), verify the
; pool-module magic/ID the name record carries at +10
; (2 magic bytes + 4 ID bytes), and register its service
; table (gate at 0x9004) in ri_gtab. Carry = failure.
ri_g_load:
        ld      (ri_gname), hl
        ld      de, NAMEBUF
        ld      bc, 10
        ldir
        ld      hl, 0
        ld      (fr_ovr), hl
        ld      a, (cur_drv)
        ld      (ri_gsavdrv), a
        xor     a
        ld      (cur_drv), a            ; drive 0: the FD
        call    SVC_FS_LOAD
        ld      a, (ri_gsavdrv)
        ld      (cur_drv), a
        ret     c
        ld      hl, (ri_gname)
        ld      de, 10
        add     hl, de                  ; magic + ID record
        ld      de, 09000h
        ld      b, 2
        call    ri_g_cmp
        ret     c
        ld      hl, (ri_gname)
        ld      de, 12
        add     hl, de
        ld      de, 09000h + 24         ; pool ID
        ld      b, 4
        call    ri_g_cmp
        ret     c
        call    09004h                  ; gate: hl = table
        ld      (ri_gtab), hl
        or      a
        ret
ri_g_cmp:
        ld      a, (de)
        cp      (hl)
        jr      nz, ri_g_bad
        inc     hl
        inc     de
        djnz    ri_g_cmp
        or      a
        ret
ri_g_bad:
        scf
        ret
; ri_g_call: call service-table entry (ri_gidx) of the
; module last loaded by ri_g_load. A/E inputs and A/B/C
; outputs pass through; the gate call itself is made by
; ri_g_load's caller sequence below (table in ri_gtab).
; The entry word goes through BC, never DE: E carries the
; GRAMSV init mode, and loading the entry into DE made
; every I G fail at that init (mode = entry low byte,
; rejected as a bad mode) -- found by the TOS scaled-down
; verification, 2026-12-22. RESCTL's copy always used BC.
ri_g_call:
        push    af
        ld      hl, (ri_gtab)
        ld      a, (ri_gidx)
        add     a, a
        ld      c, a
        ld      b, 0
        add     hl, bc
        inc     hl
        inc     hl                      ; entry word
        ld      c, (hl)
        inc     hl
        ld      b, (hl)
        ld      h, b
        ld      l, c
        pop     af
        jp      (hl)
ri_g_gramsv:
        db      "GRAMSV    ", "GR", "GRSV"
ri_g_gwdrv:
        db      "GWDRV     ", "GW", "GWDR"
ri_gtab:        dw      0
ri_gidx:        db      0
ri_gcnt:        dw      0
ri_gname:       dw      0
ri_gsavdrv:     db      0
ri_notmm:
        ENDIF
        IF      DEFINED EMMPOOL
        ; Roadmap 121: a token of hex digits only is the
        ; classic size form; anything else is a pool name
        ; (a name made only of hex digits, e.g. FACE, is
        ; therefore read as a size - see spec 2.4).
        push    hl
ri_scan:
        ld      a, (hl)
        or      a
        jr      z, ri_scnum
        cp      ' '
        jr      z, ri_scnum
        call    hexval
        jp      c, ri_scname            ; (jp: the I M block
                                        ; puts ri_scname past
                                        ; jr range)
        inc     hl
        jr      ri_scan
ri_scnum:
        pop     hl
        ENDIF
        call    parse_hex               ; de = blocks
        jp      c, err_exit
        ld      a, d
        or      e
        jp      z, err_exit             ; 0 is the RINIT query
        IF      DEFINED EMMPOOL
        ; RD1 has no classic area of its own (the classic
        ; pages are RD0's), so a numeric RD1 always routes
        ; onto a pool extent. Above 256 blocks RD0 does
        ; too (pages 16+ are other reservations). An
        ; exhibit-A build keeps the novel cap: RD0 clamps
        ; in RINIT, RD1 clamps in ri_big.
        ld      a, (ri_unit)
        cp      2
        jp      z, ri_big
        IF      NOT KCFG_RAMDISK_NOVEL64
        ld      a, d
        cp      2
        jp      nc, ri_big              ; >= 512
        dec     a
        jr      nz, ri_classic          ; d = 0: <= 255
        ld      a, e
        or      a
        jp      nz, ri_big              ; 257..511
        ENDIF
        ENDIF
ri_classic:
        IF      DEFINED EMMPOOL
        ld      hl, 0                   ; classic form: the
        ld      (rd_base), hl           ; base returns to 0
        ENDIF
        IF      DEFINED EXTIOCS
        xor     a
        ld      (rd_reqback), a         ; EMM backing (178)
        ENDIF
        ld      h, d
        ld      l, e
        call    ri_rinit                ; hl = granted blocks
        jp      c, err_exit             ; no EMM / bad size
ri_format:
        ; format: dir_init follows (cur_drv), so select the
        ; target unit temporarily, then restore.
        ld      a, (cur_drv)
        ld      (ri_savdrv), a
        ld      a, (ri_unit)
        ld      (cur_drv), a
        call    SVC_FS_INIT                ; FS1: writes all blocks
        jr      c, ri_initfail
        ld      a, (ri_savdrv)
        ld      (cur_drv), a
        IF      DEFINED EMMPOOL
        ld      a, (ri_form)
        or      a
        call    z, ri_freebig           ; unit left the big
                                        ; extent: release it
        ENDIF
        ; harness signature: "RD-OK" + granted blocks (LE16)
        ld      hl, rd_sigtext
        ld      de, RDSIG
        ld      bc, 5
        ldir
        ld      hl, (rd_blocks)
        ld      (RDSIG + 5), hl
        ; fall into the report
ri_show:
        ld      hl, (rd_blocks)
        ld      a, h
        or      l
        jr      nz, ri_have
        ; roadmap 251: unconfigured - also report the
        ; maximum block count obtainable on this
        ; machine (RDCAP where the backing store is
        ; plain RAM, RDMAX on the X1/EMM form).
        IF      DEFINED EXTIOCS
        ld      a, (ri_unit)
        cp      2
        ld      hl, msg_rdnone2
        jr      z, ri_none_pre
        ENDIF
        ld      hl, msg_rdnone
ri_none_pre:
        call    C_PRTMSG
        ld      hl, msg_rdmax
        call    C_PRTMSG
        IF      DEFINED RDCAP
        ld      hl, RDCAP
        ELSE
        ld      hl, RDMAX
        ENDIF
        call    C_HEX16
        ld      hl, msg_rdsuf
        jp      prtmsg_loop
ri_have:
        IF      DEFINED EXTIOCS
        ld      a, (ri_unit)
        cp      2
        ld      hl, msg_rdpre2
        jr      z, ri_pre
        ENDIF
        ld      hl, msg_rdpre
ri_pre:
        call    C_PRTMSG
        ld      hl, (rd_blocks)
        call    C_HEX16
        ld      hl, msg_rdsuf
        call    C_PRTMSG
        IF      DEFINED EXTIOCS
        ld      a, (rd_back)
        or      a
        ld      hl, msg_rdbem
        jr      z, ri_backing
        cp      2
        ld      hl, msg_rdbgr
        jr      z, ri_backing
        ld      hl, msg_rdbmm
ri_backing:
        call    C_PRTMSG
        ENDIF
        jp      shell_loop
ri_initfail:
        ld      a, (ri_savdrv)
        ld      (cur_drv), a
        jp      err_exit

        IF      DEFINED EMMPOOL
; I name form (roadmap 121): resolve the name in the EMM
; pool ledger, move the RAMDISK base onto the extent, and
; configure exactly the extent's size. Any failure leaves
; rd_base as it was.
ri_scname:
        ld      a, 1
        ld      (ri_form), a            ; extent-backed: keep
                                        ; RDBIG (may be itself)
        pop     hl                      ; token start
        ld      de, (rd_base)
        ld      (zp_oldbase), de
        call    parse_name              ; -> NAMEBUF
        jp      c, err_exit
        call    ep_lfindf               ; name layer (front):
        jr      c, ri_nfail             ; HL = ledger entry
        ld      de, 14
        add     hl, de                  ; +14 head page
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        inc     hl                      ; +16 size (blocks)
        ld      a, (hl)
        ld      (zp_tmp), a
        inc     hl
        ld      a, (hl)
        ld      (zp_tmp + 1), a
        ex      de, hl                  ; hl = head page
        add     hl, hl
        add     hl, hl
        add     hl, hl
        add     hl, hl                  ; page * 16 = base block
        ld      (rd_base), hl
        IF      DEFINED EXTIOCS
        xor     a
        ld      (rd_reqback), a         ; EMM backing (178)
        ENDIF
        ld      hl, (zp_tmp)
        call    ri_rinit                ; hl = granted blocks
        jr      c, ri_nfail
        jp      ri_format               ; shared format + report
ri_nfail:
        ld      hl, (zp_oldbase)
        ld      (rd_base), hl
        jp      err_exit
        ENDIF

; ---------------------------------------------------------------
; RAMDISK unit helpers (2026-12-17). ri_unit is the
; target drive (1 = RD0, 2 = RD1). The kernel swaps the
; active unit in at RINIT/RREAD/RWRITE entry keyed on
; cur_drv, so the front selects the unit through
; cur_drv around each RINIT and restores the user's
; selection. ri_swapin makes the rd_* cells describe
; the target unit for the direct cell writes below.
; ---------------------------------------------------------------
        IF      DEFINED EXTIOCS
ri_swapin:
        push    hl
        call    ri_selunit
        ld      hl, 0
        call    C_RINIT                 ; query: swap in
        ld      a, (ri_savdrv2)
        ld      (cur_drv), a
        pop     hl
        ret
ri_rinit:
        push    hl
        call    ri_selunit
        pop     hl
        call    C_RINIT
        push    af
        ld      a, (ri_savdrv2)
        ld      (cur_drv), a
        pop     af
        ret
ri_selunit:
        ld      a, (cur_drv)
        ld      (ri_savdrv2), a
        ld      a, (ri_unit)
        ld      (cur_drv), a
        ret
        ELSE
ri_rinit:
        jp      C_RINIT
        ENDIF

        IF      DEFINED EMMPOOL
; ri_big: numeric I above 256 blocks (de = blocks).
; The RAMDISK moves onto a pool extent named RDBIG0
; (RD0) / RDBIG1 (RD1) of exactly the requested size;
; the extent is visible in Z and freed when the unit
; switches back to the classic/MM/GRAM form. A resize
; frees the old extent first; if the new allocation
; then fails the unit is left unconfigured (defined
; failure, never pointing at freed pages).
ri_big:
        IF      KCFG_RAMDISK_NOVEL64
        ld      a, d                    ; novel64: clamp
        or      a                       ; the extent to
        jr      z, ri_big_ok            ; 256 blocks
        dec     a
        jr      nz, ri_big_clamp
        ld      a, e
        or      a
        jr      z, ri_big_ok
ri_big_clamp:
        ld      de, 256
ri_big_ok:
        ENDIF
        ld      (ri_bigsz), de
        ld      a, 1
        ld      (ri_form), a
        xor     a
        ld      (ri_bigfreed), a
        call    ri_bigname
        call    ep_lfindf
        jr      c, ri_big_alloc         ; not there yet
        ld      de, 16
        add     hl, de                  ; +16 size (blocks)
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      hl, (ri_bigsz)
        or      a
        sbc     hl, de
        jr      nz, ri_big_resize
        dec     hl                      ; +17 -> +14 head
        dec     hl
        dec     hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      (zp_head), de
        jr      ri_big_set
ri_big_resize:
        call    ri_bigname
        call    zp_name_free
        jp      c, err_exit
        ld      a, 1
        ld      (ri_bigfreed), a
ri_big_alloc:
        ld      hl, (ri_bigsz)
        ld      (zp_size), hl
        call    ri_bigname
        call    zp_name_alloc
        jr      nc, ri_big_set
        ld      a, (ri_bigfreed)
        or      a
        jp      z, err_exit             ; config untouched
        ld      hl, 0
        ld      (rd_blocks), hl         ; unconfigured
        jp      err_exit
ri_big_set:
        ld      hl, (zp_head)
        add     hl, hl
        add     hl, hl
        add     hl, hl
        add     hl, hl                  ; page * 16 = base
        ld      (rd_base), hl
        xor     a
        ld      (rd_reqback), a         ; EMM backing
        ld      hl, (ri_bigsz)
        call    ri_rinit
        jp      c, err_exit
        jp      ri_format
; ri_bigname: NAMEBUF <- RDBIG0 / RDBIG1 by ri_unit.
ri_bigname:
        ld      hl, ri_bignm
        ld      de, NAMEBUF
        ld      bc, 10
        ldir
        ld      a, (ri_unit)
        add     a, '0' - 1
        ld      (NAMEBUF + 5), a
        ret
ri_bignm:
        db      "RDBIG0    "
; ri_freebig: release the unit's RDBIG extent if any
; (errors ignored: absent is the common case).
ri_freebig:
        call    ri_bigname
        jp      zp_name_free
        ENDIF
