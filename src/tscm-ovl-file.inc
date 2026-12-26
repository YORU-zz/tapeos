; tscm-ovl-file.inc - file primitives module.
; ===============================================================
; file primitives
; ===============================================================
; (load "NAME"): evaluate the file's forms in the global
; env, print nothing, return #t.  Missing file: E_TAPE.
; Nested load is supported (B38): the file text is copied
; into a rooted string (the module loader's shape), so an
; inner load reusing tscm_loadbuf cannot overwrite the
; outer text, and reader/root state rides the stack.
; Depth is bounded by stack and string arena only.
p_load:
        call    pa_arg1
        ld      (op_a), hl
        call    pa_end
        call    lb_read
        jp      c, throw_tape
        ld      hl, tscm_loadbuf
        ld      de, (tscm_filelen)
        call    make_string             ; rooted text copy
        ld      de, (mod_root)
        push    de                      ; outer root
        ld      (mod_root), hl
        ld      hl, (rd_ptr)
        push    hl
        ld      hl, (rd_end)
        push    hl
        ld      hl, (mod_root)
        push    hl
        call    str_obj_len
        ex      de, hl                  ; de = length
        pop     hl
        call    str_obj_addr            ; hl = text ptr
        call    run_source
        pop     hl
        ld      (rd_end), hl
        pop     hl
        ld      (rd_ptr), hl
        pop     hl
        ld      (mod_root), hl
        jp      ret_true

; (file-exists? "NAME") -> #t / #f
p_fileexists:
        call    pa_arg1
        push    hl
        call    pa_end
        pop     hl
        ld      (op_a), hl
        call    fp_resolve
        jp      nc, ret_true
        ld      hl, (op_a)
        call    name_to_cfio
        jp      c, ret_false
        call    foreign_exists
        jp      c, ret_false
        jp      ret_true

; (file-read "NAME") -> string of the file's bytes
; (at most 4096; larger files are E_TAPE).
p_fileread:
        call    pa_arg1
        ld      (op_a), hl
        call    pa_end
        call    lb_read
        jp      c, throw_tape
        ld      hl, tscm_loadbuf
        ld      de, (tscm_filelen)
        jp      make_string

; lb_read: (op_a) = name string -> file bytes (at most
; 512) in tscm_loadbuf, (tscm_filelen) set; carry set =
; missing/unreadable. Native media first, then the
; foreign-format layer (load/file-read shared shape).
lb_read:
        ld      hl, tscm_loadbuf
        ld      (tscm_fdest), hl
        ld      hl, 512
        ld      (tscm_fcap), hl
        call    fp_resolve
        jr      c, lb_foreign
        call    file_read_sectors
        ret     nc
lb_foreign:
        ld      hl, (op_a)
        ld      de, 512
        jp      foreign_loadbuf

; (file-write "NAME" "text") -> #t.  FS1 media natively;
; a foreign-format FD medium (CP/M / FAT / Hu-BASIC) goes
; through CFIO (116), decided by read-only detection
; before anything is written, so the legacy-TOSD refusal
; and the CP/M confirmation gate both keep their shape.
p_filewrite:
        call    st_nowriter             ; writer owns index
        call    pa_arg1
        ld      (op_a), hl
        ld      hl, (pa_rest)
        call    pa_arg1
        ld      (op_b), hl
        call    pa_end
        ld      hl, (op_b)
        call    need_str
        push    hl
        call    str_obj_addr
        ld      (tscm_wsrc2), hl
        pop     hl
        call    str_obj_len
        ld      (tscm_wlen), hl
        call    foreign_kind            ; a = kind or 0
        cp      3
        jr      z, pfw_foreign
        cp      5
        jr      z, pfw_foreign
        cp      6
        jr      z, pfw_foreign
        call    fp_write_all
        jp      nc, ret_true
        ld      a, (fp_flag)
        or      a
        jp      nz, throw_tape          ; FS2 form failed
        ld      hl, (op_a)
        call    name_from_string
        jp      c, throw_tape
        ld      hl, (tscm_wsrc2)
        ld      de, (tscm_wlen)
        call    file_write_data
        jp      c, throw_tape
        jp      ret_true
pfw_foreign:
        ld      hl, (op_a)
        call    name_to_cfio
        jp      c, throw_tape
        ld      hl, (tscm_wlen)
        ld      (cfio_len), hl
        ld      de, 513
        or      a
        sbc     hl, de
        jp      nc, throw_tape          ; over staging cap
        ld      hl, (tscm_wsrc2)
        ld      de, CFIO_STAGE
        ld      bc, (cfio_len)
        call    emm_write
        call    foreign_write
        jp      c, throw_tape
        jp      ret_true

; (delete-file "PATH") -> #t / #f (absent).  FS1 only for
; the space reclaim; the entry is cleared either way on
; writable media.  On an FS1 ver.1 volume (descriptor
; generation 3 + flag bit1, fs_is_ver1) the path is
; resolved with the FSMOD PATH service (RST 08H 59h,
; spec 3.7.2/3.7.4: absolute, or relative to the drive's
; cwd; a bare name is cwd-relative there) and the entry
; is deleted through DELETE (56h) in its parent
; directory, which also reclaims the extent; names up
; to 16 characters work there.  A directory path is #f
; (directories are not deleted here).  On ver.0 / legacy
; media only a bare root name (10 characters) is taken;
; a path with separators is #f.  A drive prefix naming
; the current drive (FD0:/RD0:) is accepted and stripped
; in both forms; another drive is #f (fp_stripdrv).
; Roadmap 777 (FILER side) widened the ver.1 form from
; the root to any directory.
p_deletefile:
        call    st_nowriter             ; writer owns index/PB
        call    pa_arg1
        ld      (op_a), hl
        call    pa_end
        ld      hl, (op_a)
        ld      de, linebuf
        call    fp_strcpy
        jp      c, ret_false
        call    file_begin
        jp      c, ret_false
        call    fs_is_ver1
        jr      c, pdf_v1
        ld      hl, linebuf
        call    fp_stripdrv
        jp      c, ret_false
        call    fp_bare                 ; NAMEBUF = bare name
        jp      c, ret_false
        call    find_entry
        jp      c, ret_false
        ld      (tscm_wentry), hl
        ld      a, (fs_mode)
        cp      2
        jp      z, throw_tape           ; read-only medium
        cp      1
        jr      nz, pdf_clr
        ld      hl, (tscm_wentry)
        ld      de, 10
        add     hl, de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      (tscm_wstart), de
        inc     hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      a, d
        or      e
        jr      z, pdf_clr
        dec     de
        ld      a, d
        inc     a
        ld      e, a
        ld      d, 0
        push    de                      ; sectors (dir_save_n
                                        ; destroys de)
        ; clear the entry first (DIRBUF/dirblk are valid
        ; from find_entry), then free the extent
        call    pdf_clrsave
        ld      hl, (tscm_wstart)
        pop     de
        call    fs_free_extent
        jp      ret_true
pdf_clr:
        call    pdf_clrsave
        jp      ret_true
pdf_clrsave:
        ld      hl, (tscm_wentry)
        ld      (hl), 0
        call    dir_save_n
        jp      c, throw_tape
        ret

; pdf_v1: path text in linebuf on a ver.1 volume ->
; #t / #f via PATH resolution + FSMOD DELETE in the
; parent directory (the PB name/directory fields PATH
; filled are exactly DELETE's input).
pdf_v1:
        ld      hl, linebuf
        call    fp_stripdrv
        jp      c, ret_false
        call    fp_path
        jp      c, ret_false            ; absent / error
        ld      a, (FSMPB + 1)
        and     6                       ; directory / trailing /
        jp      nz, ret_false
        call    svc_wrap
        db      056h                    ; FSMOD DELETE
        jp      c, ret_false
        jp      ret_true

; fsm_pb0: FSMPB zeroed (flags / directory 0 = root /
; reserved fields) with the current drive at +0.  The
; whole block is cleared, so callers must hold no
; ALLOC..COMMIT reservation in it (st_nowriter).
fsm_pb0:
        ld      hl, FSMPB
        ld      b, 64
        xor     a
fsm_z:
        ld      (hl), a
        inc     hl
        djnz    fsm_z
        ld      a, (CUR_DRV)
        ld      (FSMPB), a
        ret

; ---- path helpers (roadmap 777, FILER side) ----
; Path texts live in linebuf / linebuf+64 (128-byte core
; line buffer, dead while a primitive runs; each half
; holds at most 63 characters + NUL).  Cross-service
; state lives in the resident fp_* cells, because
; svc_wrap evicts and reloads this module around every
; kernel service call.

; fp_strcpy: hl = STR value, de = 64-byte destination.
; Copies the string NUL-terminated; carry = longer than
; 63 characters.  A non-string throws E_TYPE, as in
; name_from_string.
fp_strcpy:
        push    de
        call    need_str
        push    hl
        call    str_obj_len
        ld      a, h
        or      a
        jr      nz, fps_bad
        ld      a, l
        cp      64
        jr      nc, fps_bad             ; length over 63
        ld      b, a
        pop     hl
        call    str_obj_addr
        pop     de
        ld      a, b
        or      a
        jr      z, fps_nul
fps_cp:
        ld      a, (hl)
        ld      (de), a
        inc     hl
        inc     de
        djnz    fps_cp
fps_nul:
        xor     a
        ld      (de), a
        ret
fps_bad:
        pop     hl
        pop     de
        scf
        ret

; fp_stripdrv: hl = path text -> hl past an FD0:/RD0:
; prefix naming the current drive; carry = the prefix
; names the other drive (these primitives are
; current-drive only).  No prefix: hl unchanged.  The
; NUL terminator breaks the pattern test on short
; strings, so no length check is needed.
fp_stripdrv:
        ld      a, (hl)
        call    upcase
        cp      'F'
        jr      z, fsd_fd
        cp      'R'
        jr      nz, fsd_none
        ld      c, 1                    ; RD0: = drive 1
        jr      fsd_rest
fsd_fd:
        ld      c, 0                    ; FD0: = drive 0
fsd_rest:
        inc     hl
        ld      a, (hl)
        call    upcase
        cp      'D'
        jr      nz, fsd_back1
        inc     hl
        ld      a, (hl)
        cp      '0'
        jr      nz, fsd_back2
        inc     hl
        ld      a, (hl)
        cp      ':'
        jr      nz, fsd_back3
        inc     hl                      ; past the prefix
        ld      a, (CUR_DRV)
        cp      c
        ret     z                       ; current drive: ok
        scf                             ; other drive
        ret
fsd_back3:
        dec     hl
fsd_back2:
        dec     hl
fsd_back1:
        dec     hl
fsd_none:
        or      a
        ret

; fp_path: hl = path text -> FSMOD PATH service
; (RST 08H 59h, spec 3.7.2) with the current drive's
; cwd (ENV service 5Fh function 4, spec 3.7.4) as the
; relative-resolution base; no ENV (old kernel) leaves
; the base at the root.  Out: PB name/parent, flag
; bit0 exists / bit1 directory / bit2 trailing slash,
; start/size/load/attr when present.  Carry set =
; absent (A = 0, name/parent still valid) or error
; (A = 1), exactly the service contract.
fp_path:
        push    hl
        call    fsm_pb0
        ld      a, (CUR_DRV)
        ld      b, a
        ld      a, 4                    ; ENV get cwd
        call    svc_wrap
        db      05fh
        jr      c, fpp_go               ; no ENV: root base
        ld      de, FSMPB + 18
        ld      bc, 4
        ldir                            ; cwd LE32 -> PB dir
fpp_go:
        pop     hl
        ld      (FSMPB + 36), hl        ; path string pointer
        call    svc_wrap
        db      059h                    ; FSMOD PATH
        ret

; fp_bare: hl = path text -> NAMEBUF via parse_name,
; carry = not a bare ver.0 root name (empty, over 10
; characters, or containing a separator / drive colon /
; space, which parse_name alone would let through or
; silently truncate at).
fp_bare:
        push    hl
fpb_scan:
        ld      a, (hl)
        or      a
        jr      z, fpb_parse
        cp      '/'
        jr      z, fpb_bad
        cp      05ch                    ; backslash
        jr      z, fpb_bad
        cp      ':'
        jr      z, fpb_bad
        cp      ' '
        jr      z, fpb_bad
        cp      09h
        jr      z, fpb_bad
        inc     hl
        jr      fpb_scan
fpb_bad:
        pop     hl
        scf
        ret
fpb_parse:
        pop     hl
        jp      parse_name

; fp_save_name / fp_save_name2: PB name field (16 bytes)
; -> fp_name / fp_name2, before the next service call
; overwrites the PB.
fp_save_name:
        ld      de, fp_name
        jr      fp_svname
fp_save_name2:
        ld      de, fp_name2
fp_svname:
        ld      hl, FSMPB + 2
        ld      bc, 16
        ldir
        ret

; fp_save_dir / fp_save_dir2: PB parent field (LE32)
; -> fp_dir / fp_dir2.
fp_save_dir:
        ld      de, fp_dir
        jr      fp_svdir
fp_save_dir2:
        ld      de, fp_dir2
fp_svdir:
        ld      hl, FSMPB + 18
        ld      bc, 4
        ldir
        ret

; fp_args2: hl = two-argument list -> op_a/op_b and
; the path texts in linebuf / linebuf+64; carry = a
; path over 63 characters.
fp_args2:
        call    pa_arg1
        ld      (op_a), hl
        ld      hl, (pa_rest)
        call    pa_arg1
        ld      (op_b), hl
        call    pa_end
        ld      hl, (op_a)
        ld      de, linebuf
        call    fp_strcpy
        ret     c
        ld      hl, (op_b)
        ld      de, linebuf + 64
        jp      fp_strcpy

; fp_prep: rename/copy prologue -- writer check, two
; path arguments, layer established; failures return
; #f from the primitive directly.  Carry = ver.1.
fp_prep:
        call    st_nowriter
        call    fp_args2
        jp      c, ret_false
        call    file_begin
        jp      c, ret_false
        jp      fs_is_ver1

; fp_pb_namedir: zeroed PB with fp_name / fp_dir in
; the name and directory fields (RENAME / ALLOC).
fp_pb_namedir:
        call    fsm_pb0
        ld      hl, fp_name
        ld      de, FSMPB + 2
        ld      bc, 16
        ldir
        ld      hl, fp_dir
        ld      de, FSMPB + 18
        ld      bc, 4
        ldir
        ret

; fp_units_calc: fp_size (LE32) -> fp_units =
; ceil(size / 256); carry = size at or past 16MB, whose
; sector count the 16-bit IOCS record addressing cannot
; name (the medium-capacity limit of copy-file).
fp_units_calc:
        ld      a, (fp_size + 3)
        or      a
        jr      nz, fpu_bad
        ld      hl, (fp_size + 1)       ; size >> 8, low 16
        ld      a, (fp_size)
        or      a
        jr      z, fpu_store
        inc     hl
        ld      a, h
        or      l
        jr      z, fpu_bad              ; wrapped past 65535
fpu_store:
        ld      (fp_units), hl
        or      a
        ret
fpu_bad:
        scf
        ret

; fp_xfer: copy fp_units sectors from record fp_start
; to record fp_dst on the current drive, one sector at
; a time through tscm_loadbuf (DIRBUF's 256 bytes;
; IDXBUF at +256 is preserved for the ver.0 index).
; Carry = I/O error.  The FSMPB ALLOC reservation is
; untouched, as in COPY's streaming form.
fp_xfer:
        ld      hl, 0
        ld      (fp_done), hl
fpx_lp:
        ld      hl, (fp_units)
        ld      de, (fp_done)
        or      a
        sbc     hl, de
        ret     z                       ; all sectors moved
        ld      hl, (fp_start)
        add     hl, de
        ex      de, hl                  ; de = source record
        ld      hl, tscm_loadbuf
        ld      a, (fs_drv)
        or      a
        jr      nz, fpx_rd
        call    C_DREAD
        jr      fpx_rchk
fpx_rd:
        call    C_RREAD
fpx_rchk:
        ret     c
        ld      hl, (fp_dst)
        ld      de, (fp_done)
        add     hl, de
        ex      de, hl                  ; de = dest record
        ld      hl, tscm_loadbuf
        ld      a, (fs_drv)
        or      a
        jr      nz, fpx_wr
        call    C_DWRITE
        jr      fpx_wchk
fpx_wr:
        call    C_RWRITE
fpx_wchk:
        ret     c
        ld      hl, (fp_done)
        inc     hl
        ld      (fp_done), hl
        jr      fpx_lp


; (dir-list) -> list of (name sectors loadpage), one per
; directory entry on the current drive, in reverse
; directory order (consed while scanning); #f when the
; medium has no readable TOSD/FS1 directory.  sectors is
; the file length in 256-byte records (ceil), loadpage
; the load address high byte (0 = data file); both fit a
; fixnum where raw byte counts / addresses would not.
; Roadmap 69: the file manager's directory model; the
; native layer owns the entry format, Scheme owns the UI.
; GC is collected once up front and stays on while the
; list is built when the caller enabled it: the partial
; list in dl_list is a GC root, and the entry being
; consed is reachable from the stack / tmp cells, so a
; collection mid-scan (FILER entering a 30-entry BIN
; with the cons bump pointer at the arena end) frees
; the previous directory instead of throwing E_HEAP.
;
; (dir-list "PATH") (roadmap 777, FILER side) lists the
; named directory instead, directory entries included,
; each entry four elements (name sectors loadpage dir?)
; with dir? #t for a subdirectory.  The no-argument
; form is unchanged: root, files only, three elements.
; On FS1 ver.1 the path resolves through PATH (59h,
; absolute or cwd-relative) + FIND (53h) to the
; directory head block ENUM then walks; "." names the
; cwd itself.  On ver.0 / legacy media only "/" is a
; directory (the root, dir? always #f); any other path
; is #f -- there is no hierarchy to list.
;
; (dir-list "PATH" START COUNT) (B16) is the window
; form for large directories: only the COUNT entries
; from directory index START are consed (still in
; reverse directory order within the window), and the
; result is (TOTAL entry ...) with TOTAL the whole
; directory entry count, so a caller (FILER) can page
; through a directory whose full list would exhaust
; the string arena (16-character names past a hundred
; entries).  START/COUNT below 0 count as 0; a window
; past the end is (TOTAL) alone.  #f as above when
; the directory cannot be read at all.  An optional
; fourth argument NAMELEN caps each returned name at
; that many characters (0 or absent = full names);
; FILER pages with NAMELEN 10 (its display cell) and
; fetches the selected entry's full name with a
; one-entry window, because even one page of
; 16-character names (54 x 16 = 864 bytes) exceeds
; the 768-byte string arena, and the arena cannot
; grow: SHBODY already holds cons 3491/3644 and
; atom 565/576 at its prompt (measured 2026-12-26).
;
; FS1 ver.1: the directory is enumerated through the
; FSMOD ENUM service (RST 08H 5Ch) in batches of 4 raw
; 32-byte entries staged in linebuf (not tscm_loadbuf:
; that is IDXBUF, which ENUM's free-block sum rereads,
; overwriting the first entries; and not SCRBUF, which
; holds the script chunk being evaluated -- a dir-list
; call mid-script used to overwrite the forms after
; it.  The path text in linebuf is dead by then:
; PATH/FIND have consumed it), following the
; next-index output until it reads FFFFh; the PB
; directory field (+18, LE32, 0 = root) is the resolved
; head block.  Names are the 16-byte field with trailing
; spaces trimmed; sectors saturates at 16383 (the
; fixnum ceiling, a file past 4MB).  fs_mode is set to
; 3 (the resident layer's module-format mode) for the
; scan's own dispatch; every other primitive re-runs
; file_begin before reading fs_mode.  ENUM needs FSMPB,
; so an open stream writer (which owns the PB between
; ALLOC and COMMIT) makes the ver.1 form throw E_TAPE,
; like delete-file.  An ENUM failure before any entry
; returns #f; mid-scan it returns the entries gathered
; so far, mirroring a directory-block read failure.
p_dirlist:
        xor     a
        ld      (dl_slice), a
        ld      a, h
        or      l
        jr      z, pdl_noarg
        call    pa_arg1
        ld      (op_a), hl
        ld      hl, (pa_rest)
        ld      a, h
        or      l
        jr      z, pdl_patharg
        call    pa_arg1                 ; START
        call    need_fix
        call    pdl_clamp0
        ld      (dl_start), hl
        ld      hl, (pa_rest)
        call    pa_arg1                 ; COUNT
        call    need_fix
        call    pdl_clamp0
        ld      de, (dl_start)
        add     hl, de
        ld      (dl_end), hl
        ld      a, 1
        ld      (dl_slice), a
        xor     a
        ld      (dl_ncap), a
        ld      hl, (pa_rest)
        ld      a, h
        or      l
        jr      z, pdl_patharg
        call    pa_arg1                 ; NAMELEN
        call    need_fix
        call    pdl_clamp0
        ld      a, l
        ld      (dl_ncap), a
pdl_patharg:
        call    pa_end
        ld      hl, (op_a)
        ld      de, linebuf
        call    fp_strcpy
        jp      c, ret_false
        ld      a, 1
        ld      (dl_four), a
        jr      pdl_begin
pdl_noarg:
        xor     a
        ld      (dl_four), a
        jr      pdl_begin
; pdl_clamp0: hl = raw fixnum value -> hl, floored at 0.
pdl_clamp0:
        bit     7, h
        ret     z
        ld      hl, 0
        ret
pdl_begin:
        call    file_begin
        jp      c, ret_false
        call    fs_is_ver1              ; DIRBUF = descriptor
        jr      nc, pdl_v0chk
        call    st_nowriter             ; PB owns ALLOC state;
                                        ; throw before GC off
        ld      a, 3
        ld      (fs_mode), a
        ld      hl, 0
        ld      (fp_dir), hl            ; root until resolved
        ld      (fp_dir + 2), hl
        ld      a, (dl_four)
        or      a
        jr      z, pdl_gc               ; no-arg: root
        ld      hl, linebuf
        call    fp_stripdrv
        jp      c, ret_false
        call    fp_path
        jp      c, ret_false            ; absent / error
        ld      a, (FSMPB + 1)
        and     3                       ; exists + directory
        cp      3
        jp      nz, ret_false           ; not a directory
        ; "." names the directory itself: its head is
        ; the parent field; otherwise FIND the entry
        ; (the fs2cons f2_resolve_dir shape).
        ld      a, (FSMPB + 2)
        cp      '.'
        jr      nz, pdl_find
        ld      a, (FSMPB + 3)
        cp      ' '
        jr      nz, pdl_find
        ld      hl, FSMPB + 18
        ld      de, fp_dir
        ld      bc, 4
        ldir
        jr      pdl_gc
pdl_find:
        call    svc_wrap
        db      053h                    ; FSMOD FIND
        jp      c, ret_false
        ld      hl, FSMPB + 22          ; directory head
        ld      de, fp_dir
        ld      bc, 4
        ldir
        jr      pdl_gc
pdl_v0chk:
        ld      a, (dl_four)
        or      a
        jr      z, pdl_gc               ; no-arg: root
        ld      hl, linebuf
        call    fp_stripdrv
        jp      c, ret_false
        ld      a, (hl)
        cp      '/'
        jp      nz, ret_false           ; only "/" on ver.0
        inc     hl
        ld      a, (hl)
        or      a
        jp      nz, ret_false
pdl_gc:
        ld      a, (gc_on)
        ld      (dl_gcon), a
        or      a
        jr      z, pdl_go
        ld      a, (dl_slice)           ; window form: collect
        or      a                       ; up front only when an
        jr      z, pdl_collect          ; arena is nearly full
        ld      hl, (str_ptr)           ; (dead chunk names
        ld      de, STR_END - 192       ; otherwise pile up and
        or      a                       ; fragment the string
        sbc     hl, de                  ; arena until ERR 5);
        jr      nc, pdl_collect         ; FILER fetches chunks
        ld      hl, (atom_ptr)          ; often, so an every-
        ld      de, ATOM_END - 96       ; time collect is too
        or      a                       ; slow there
        sbc     hl, de
        jr      c, pdl_go
pdl_collect:
        call    gc_collect
pdl_go:                                 ; is a root (above)
        ld      hl, 0
        ld      (dl_list), hl
        ld      (dl_total), hl
        ld      a, (fs_mode)
        cp      3
        jp      nz, pdl_v0go
        ld      a, (dl_slice)           ; ver.1: ENUM starts
        or      a                       ; at the window, so
        jp      z, pdl_v1               ; counting starts
        ld      hl, (dl_start)          ; there too
        ld      (dl_total), hl
        jp      pdl_v1
pdl_v0go:
        xor     a
        ld      (dirblk), a
pdl_blk:
        call    dir_load_n
        jp      c, pdl_done
        call    fe_ptrs
        ld      (dl_ptr), hl
        ld      a, b
        ld      (dl_cnt), a
pdl_lp:
        ld      a, (dl_cnt)
        or      a
        jp      z, pdl_next
        dec     a
        ld      (dl_cnt), a
        ld      hl, (dl_ptr)
        ld      a, (hl)
        or      a
        jp      z, pdl_adv
        ld      a, 10
        ld      (dl_nlen), a
pdl_trim:
        ld      a, (dl_nlen)
        or      a
        jr      z, pdl_fields
        dec     a
        ld      e, a
        ld      d, 0
        ld      hl, (dl_ptr)
        add     hl, de
        ld      a, (hl)
        or      a
        jr      z, pdl_cut
        cp      32
        jr      nz, pdl_fields
pdl_cut:
        ld      hl, dl_nlen
        dec     (hl)
        jr      pdl_trim
pdl_fields:
        ld      a, (fs_mode)
        cp      3
        jr      z, pdl_cons             ; ver.1 fields are
                                        ; extracted in pdl_vlp
        xor     a
        ld      (dl_isdir), a           ; ver.0 has no dirs
        ld      hl, (dl_ptr)
        ld      de, 12
        add     hl, de
        ld      e, (hl)                 ; size low
        inc     hl
        ld      d, (hl)                 ; size high
        inc     hl
        inc     hl
        ld      a, (hl)                 ; load high byte
        ld      (dl_page), a
        ld      l, d
        ld      h, 0
        ld      a, e
        or      a
        jr      z, pdl_sec
        inc     hl                      ; ceil(size / 256)
pdl_sec:
        ld      (dl_sec), hl
pdl_cons:
        ; count every candidate entry; the window form
        ; conses only indices [dl_start, dl_end).
        ld      hl, (dl_total)
        inc     hl
        ld      (dl_total), hl
        ld      a, (dl_slice)
        or      a
        jr      z, pdl_cons_go
        dec     hl                      ; this entry's index
        ld      de, (dl_start)
        or      a
        sbc     hl, de
        jp      c, pdl_adv              ; before the window
        ld      hl, (dl_total)
        dec     hl
        ld      de, (dl_end)
        or      a
        sbc     hl, de
        jp      nc, pdl_adv             ; past the window
pdl_cons_go:
        ; page (0..255) and sectors (0..16383, clamped on
        ; ver.1) are in fixnum range: encode directly.
        ; The path form conses dir? (#t = 4, #f = 2) as
        ; the fourth element first.
        ld      de, 0
        ld      a, (dl_four)
        or      a
        jr      z, pdl_cpage
        ld      hl, 2                   ; #f
        ld      a, (dl_isdir)
        or      a
        jr      z, pdl_cdir
        ld      hl, 4                   ; #t
pdl_cdir:
        call    mk_cons
        ex      de, hl                  ; de = (dir?)
pdl_cpage:
        ld      a, (dl_page)
        ld      l, a
        ld      h, 0
        add     hl, hl
        inc     hl
        call    mk_cons
        push    hl
        ld      hl, (dl_sec)
        add     hl, hl
        inc     hl
        pop     de
        call    mk_cons
        push    hl
        ld      hl, (dl_ptr)
        ld      a, (dl_ncap)
        or      a
        jr      z, pdl_nfull
        ld      e, a
        ld      a, (dl_nlen)
        cp      e
        jr      c, pdl_nfull
        ld      a, e
        ld      (dl_nlen), a
pdl_nfull:
        ld      a, (dl_nlen)
        ld      e, a
        ld      d, 0
        call    make_string
        pop     de
        call    mk_cons
        ld      de, (dl_list)
        call    mk_cons
        ld      (dl_list), hl
pdl_adv:
        ld      a, (dl_slice)           ; filled window:
        or      a                       ; stop scanning
        jr      z, pdl_adv2
        ld      hl, (dl_end)
        ld      de, (dl_start)
        or      a
        sbc     hl, de
        jr      z, pdl_adv2             ; count probe: all
        ld      hl, (dl_total)
        ld      de, (dl_end)
        or      a
        sbc     hl, de
        jp      nc, pdl_done
pdl_adv2:
        ld      a, (fs_mode)
        cp      3
        jp      z, pdl_vadv
        ld      hl, (dl_ptr)
        ld      de, 16
        add     hl, de
        ld      (dl_ptr), hl
        jp      pdl_lp
pdl_next:
        ld      hl, dirblk
        inc     (hl)
        ld      a, (fs_nblk)
        cp      (hl)
        jr      c, pdl_done
        jr      z, pdl_done
        jp      pdl_blk
pdl_done:
        ld      a, (dl_gcon)
        ld      (gc_on), a
        ld      a, (dl_slice)
        or      a
        jr      z, pdl_retlist
        ld      hl, (dl_total)          ; (TOTAL entry ...)
        add     hl, hl
        inc     hl
        ld      de, (dl_list)
        jp      mk_cons
pdl_retlist:
        ld      hl, (dl_list)
        ret

; pdl_vfail: ENUM failed; #f when nothing was gathered
; yet, else the partial list (pdl_done).
pdl_vfail:
        ld      hl, (dl_list)
        ld      a, h
        or      l
        jr      nz, pdl_done
        ld      a, (dl_slice)           ; window past the end
        or      a                       ; still reports TOTAL
        jr      z, pdl_vfalse
        ld      hl, (dl_total)
        ld      a, h
        or      l
        jr      nz, pdl_done
pdl_vfalse:
        ld      hl, 2                   ; #f
        ld      (dl_list), hl
        jr      pdl_done

; pdl_v1: FS1 ver.1 enumeration via ENUM batches of the
; directory whose head block is in fp_dir (0 = root).
; dl_idx (the tscm_wentry cell, dead during dir-list)
; holds the next start index between batches.
pdl_v1:
        ld      hl, 0
        ld      a, (dl_slice)
        or      a
        jr      z, pdl_v1go
        ld      hl, (dl_start)
pdl_v1go:
        ld      (dl_idx), hl
pdl_vb:
        call    fsm_pb0                 ; drive, zeroed PB
        ld      hl, fp_dir
        ld      de, FSMPB + 18
        ld      bc, 4
        ldir                            ; directory LE32
        ld      hl, linebuf
        ld      (FSMPB + 36), hl        ; entry buffer
        ld      (dl_ptr), hl
        ld      a, 4                    ; linebuf / 32
        ld      (FSMPB + 26), a         ; capacity, entries
        ld      hl, (dl_idx)
        ld      (FSMPB + 22), hl        ; start index
        call    svc_wrap
        db      05ch                    ; FSMOD ENUM
        jr      c, pdl_vfail
        ld      hl, (FSMPB + 22)
        ld      (dl_idx), hl            ; next / FFFFh = end
        ld      a, (FSMPB + 26)
        ld      (dl_cnt), a             ; entries returned
        or      a
        jr      z, pdl_done             ; 0 = end of directory
pdl_vlp:
        ld      a, (dl_cnt)
        or      a
        jr      z, pdl_vnext
        dec     a
        ld      (dl_cnt), a
        ld      hl, (dl_ptr)
        ld      de, 16
        add     hl, de
        ld      a, (hl)                 ; attribute
        and     1                       ; directory bit
        ld      (dl_isdir), a
        jr      z, pdl_vfile
        ld      a, (dl_four)
        or      a
        jr      z, pdl_vadv             ; no-arg form excludes
pdl_vfile:
        inc     hl
        inc     hl
        inc     hl                      ; +19 load high byte
        ld      a, (hl)
        ld      (dl_page), a
        ld      de, 5
        add     hl, de                  ; +24 size LE32
        ld      a, (hl)                 ; size byte 0
        inc     hl
        ld      e, (hl)                 ; size byte 1
        inc     hl
        ld      d, (hl)                 ; size byte 2
        inc     hl
        ld      b, (hl)                 ; size byte 3
        ex      de, hl                  ; hl = size >> 8
        or      a
        jr      z, pdl_vclamp
        inc     hl                      ; ceil(size / 256)
pdl_vclamp:
        ld      a, h
        and     0c0h                    ; sectors >= 16384,
        or      b                       ; or size byte 3 set
        jr      z, pdl_vstore
        ld      hl, 03fffh              ; fixnum ceiling
pdl_vstore:
        ld      (dl_sec), hl
        ld      a, 16
        ld      (dl_nlen), a
        jp      pdl_trim
pdl_vnext:
        ld      hl, (dl_idx)
        inc     hl                      ; FFFFh wraps to 0
        ld      a, h
        or      l
        jp      nz, pdl_vb
        jp      pdl_done
pdl_vadv:
        ld      hl, (dl_ptr)
        ld      de, 32
        add     hl, de
        ld      (dl_ptr), hl
        jr      pdl_vlp



; (rename-file "OLD" "NEW") -> #t / #f (roadmap 777,
; FILER side).  FS1 ver.1: both paths resolve through
; PATH (absolute or cwd-relative); the RENAME service
; (RST 08H 5Dh) then renames within the parent or moves
; a file to another directory -- a directory may only
; be renamed inside its own parent (the service refuses
; a cross-parent directory move).  An existing NEW is
; #f, as are an absent OLD and a trailing slash.  On
; ver.0 / legacy media both names must be bare root
; names (10 characters); the entry name field is
; rewritten in place.  Read-only media is #f here
; (delete-file's E_TAPE throw is its own older shape).
p_renamefile:
        call    fp_prep
        jr      c, prn_v1
        ld      a, (fs_mode)
        cp      2
        jp      z, ret_false            ; read-only medium
        ; new name first: it must be absent (this also
        ; refuses OLD = NEW), and NAMEBUF is saved before
        ; the old lookup overwrites it.
        ld      hl, linebuf + 64
        call    fp_stripdrv
        jp      c, ret_false
        call    fp_bare
        jp      c, ret_false
        ld      hl, NAMEBUF
        ld      de, fp_name
        ld      bc, 10
        ldir
        call    find_entry
        jp      nc, ret_false           ; NEW exists
        ld      hl, linebuf
        call    fp_stripdrv
        jp      c, ret_false
        call    fp_bare
        jp      c, ret_false
        call    find_entry
        jp      c, ret_false            ; OLD absent
        ex      de, hl                  ; de = entry
        ld      hl, fp_name
        ld      bc, 10
        ldir                            ; entry name = NEW
        call    dir_save_n
        jp      c, ret_false
        jp      ret_true
prn_v1:
        ld      hl, linebuf
        call    fp_stripdrv
        jp      c, ret_false
        call    fp_path
        jp      c, ret_false            ; OLD absent / error
        ld      a, (FSMPB + 1)
        and     4                       ; trailing slash
        jp      nz, ret_false
        call    fp_save_name            ; old name
        call    fp_save_dir             ; old parent
        ld      hl, linebuf + 64
        call    fp_stripdrv
        jp      c, ret_false
        call    fp_path
        jp      nc, ret_false           ; NEW exists
        or      a
        jp      nz, ret_false           ; A = 1: error
        ld      a, (FSMPB + 1)
        and     4
        jp      nz, ret_false
        call    fp_save_name2           ; new name
        call    fp_save_dir2            ; new parent
        call    fp_pb_namedir
        ld      hl, fp_name2
        ld      (FSMPB + 36), hl        ; new name pointer
        ld      hl, fp_dir2
        ld      de, FSMPB + 38          ; new parent LE32
        ld      bc, 4
        ldir
        call    svc_wrap
        db      05dh                    ; FSMOD RENAME
        jp      c, ret_false
        jp      ret_true

; (copy-file "SRC" "DST") -> #t / #f (roadmap 777,
; FILER side).  Binary copy within the current drive;
; an existing DST file is replaced, the load address is
; preserved, the attribute byte is not (the new entry
; is plain).  A directory on either side is #f.
;
; FS1 ver.1: SRC/DST are paths (absolute or
; cwd-relative).  The destination extent is reserved
; with ALLOC no-reuse, the sectors stream across, and
; COMMIT publishes the entry -- a failure before COMMIT
; leaves the old destination file intact (COPY's
; shape).  On a mid-transfer I/O failure the reserved
; extent is reclaimed with the REBUILD service when a
; 1,024-byte work buffer fits in the cons-arena tail
; past cons_ptr; otherwise the reservation leaks until
; the next REBUILD (the destination is still intact).
; Sizes at or past 16MB are #f (16-bit record
; addressing; no current medium reaches it).
;
; Ver.0 / legacy: bare root names (10 characters).
; FS1 reserves a first-fit free extent, legacy appends
; at next-free; either way the directory entry is
; committed only after the data sectors are written,
; so a failure leaves the destination entry untouched
; and a reserved extent is handed back.  Read-only
; media is #f.
p_copyfile:
        call    fp_prep
        jp      c, pcp_v1
        ld      a, (fs_mode)
        cp      2
        jp      z, ret_false            ; read-only medium
        ; --- source entry ---
        ld      hl, linebuf
        call    fp_stripdrv
        jp      c, ret_false
        call    fp_bare
        jp      c, ret_false
        call    find_entry
        jp      c, ret_false            ; SRC absent
        ld      de, 10
        add     hl, de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      (fp_start), de
        inc     hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      (fp_size), de
        push    hl
        ld      hl, 0
        ld      (fp_size + 2), hl
        pop     hl
        inc     hl                      ; entry +14: load
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      (fp_load), de
        ; --- destination name / old entry ---
        ld      hl, linebuf + 64
        call    fp_stripdrv
        jp      c, ret_false
        call    fp_bare
        jp      c, ret_false
        ld      hl, NAMEBUF
        ld      de, fp_name
        ld      bc, 10
        ldir
        xor     a
        ld      (fp_flag), a            ; DST absent so far
        ld      hl, 0
        ld      (fp_oldunits), hl
        call    find_entry
        jr      c, pcp_slot
        ld      a, 1
        ld      (fp_flag), a            ; DST exists
        ld      de, 10
        add     hl, de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      (fp_oldstart), de
        inc     hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)                  ; de = old size
        ld      a, d
        or      e
        jr      z, pcp_load
        dec     de
        ld      a, d
        inc     a
        ld      e, a
        ld      d, 0
        ld      (fp_oldunits), de       ; ceil(old / 256)
        jr      pcp_load
pcp_slot:
        call    find_free               ; a new name needs
        jp      c, ret_false            ; a directory slot
pcp_load:
        call    fp_units_calc
        jp      c, ret_false
        ; --- reserve the destination extent ---
        ld      hl, (fp_units)
        ld      a, h
        or      l
        jr      z, pcp_zero
        ld      a, (fs_mode)
        cp      1
        jr      z, pcp_fs1
        ; legacy: append at next-free
        call    dir_load0
        jp      c, ret_false
        ld      hl, (DIRBUF + 6)
        ld      (fp_dst), hl
        ld      de, (fp_units)
        add     hl, de                  ; end record
        jp      c, ret_false
        ld      de, (fs_cap)
        or      a
        sbc     hl, de
        jp      z, pcp_xfer             ; exactly to the end
        jp      c, pcp_xfer
        jp      ret_false               ; disk full
pcp_zero:
        ld      hl, (fs_dstart)
        ld      (fp_dst), hl
        jp      pcp_xfer
pcp_fs1:
        ; first-fit free extent with length >= units
        ; (COPY's dst_prepare shape; IDXBUF is live from
        ; file_begin and the transfer preserves it)
        ld      a, (IDXBUF + 4)
        or      a
        jp      z, ret_false            ; disk full
        ld      b, a
        ld      hl, IDXBUF + 8
        ld      (tscm_wentry), hl       ; extent pointer
        ld      a, b
        ld      (tscm_wsec), a          ; extents remaining
pcp_scan:
        ld      hl, (tscm_wentry)
        inc     hl
        inc     hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)                  ; de = extent length
        ex      de, hl
        ld      de, (fp_units)
        or      a
        sbc     hl, de
        jr      nc, pcp_found           ; length >= units
        ld      hl, (tscm_wentry)
        ld      de, 4
        add     hl, de
        ld      (tscm_wentry), hl
        ld      a, (tscm_wsec)
        dec     a
        ld      (tscm_wsec), a
        jr      nz, pcp_scan
        jp      ret_false               ; disk full
pcp_found:
        ld      hl, (tscm_wentry)
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      (fp_dst), de            ; extent start
        inc     hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)                  ; de = extent length
        ld      hl, (fp_units)
        or      a
        sbc     hl, de                  ; units - length
        jr      z, pcp_remove           ; exact fit
        ; split: extent start += units, length -= units
        ld      hl, (tscm_wentry)
        ld      de, (fp_dst)
        push    hl
        ld      hl, (fp_units)
        add     hl, de
        ex      de, hl                  ; de = new start
        pop     hl
        ld      (hl), e
        inc     hl
        ld      (hl), d
        inc     hl                      ; hl = length field
        push    hl
        inc     hl
        ld      d, (hl)
        dec     hl
        ld      e, (hl)                  ; de = old length
        ex      de, hl
        ld      de, (fp_units)
        or      a
        sbc     hl, de                  ; hl = new length
        ex      de, hl
        pop     hl
        ld      (hl), e
        inc     hl
        ld      (hl), d
        jr      pcp_idxsave
pcp_remove:
        ; remove the extent at (tscm_wentry) with the
        ; resident helper; (tscm_wsec) extents remain
        ; from there, which is ffe_remove's b contract
        ld      hl, (tscm_wentry)
        ld      a, (tscm_wsec)
        ld      b, a
        call    ffe_remove
pcp_idxsave:
        call    idx_save
        jp      c, ret_false
pcp_xfer:
        call    fp_xfer
        jr      nc, pcp_commit
        ; hand the reservation back (FS1); the
        ; destination entry was never touched
        ld      a, (fs_mode)
        cp      1
        jp      nz, ret_false
        ld      hl, (fp_units)
        ld      a, h
        or      l
        jp      z, ret_false
        ld      de, (fp_units)
        ld      hl, (fp_dst)
        call    fs_free_extent
        jp      ret_false
pcp_commit:
        ld      hl, fp_name
        ld      de, NAMEBUF
        ld      bc, 10
        ldir
        call    find_entry
        jr      nc, pcp_entry
        call    find_free
        jp      c, ret_false            ; pre-checked; leak
pcp_entry:
        ld      (tscm_wentry), hl
        ex      de, hl
        ld      hl, fp_name
        ld      bc, 10
        ldir
        ld      hl, (tscm_wentry)
        ld      de, 10
        add     hl, de
        ld      de, (fp_dst)
        ld      (hl), e
        inc     hl
        ld      (hl), d
        inc     hl
        ld      de, (fp_size)
        ld      (hl), e
        inc     hl
        ld      (hl), d
        inc     hl
        ld      de, (fp_load)
        ld      (hl), e
        inc     hl
        ld      (hl), d
        call    dir_save_n
        jp      c, ret_false
        ld      a, (fs_mode)
        cp      1
        jr      z, pcp_freeold
        ; legacy: advance next-free past the new data
        ld      hl, (fp_units)
        ld      a, h
        or      l
        jr      z, pcp_done
        call    dir_load0
        jp      c, ret_false
        ld      hl, (fp_dst)
        ld      de, (fp_units)
        add     hl, de
        ld      (DIRBUF + 6), hl
        xor     a
        ld      (dirblk), a
        call    dir_save_n
        jp      c, ret_false
        jr      pcp_done
pcp_freeold:
        ld      a, (fp_flag)
        or      a
        jr      z, pcp_done
        ld      hl, (fp_oldunits)
        ld      a, h
        or      l
        jr      z, pcp_done
        ex      de, hl                  ; de = old sectors
        ld      hl, (fp_oldstart)
        call    fs_free_extent
pcp_done:
        call    flush_fd
        jp      ret_true

; pcp_v1: ver.1 copy through ALLOC (no-reuse) /
; streaming / COMMIT (see the head comment).
pcp_v1:
        ld      hl, linebuf
        call    fp_stripdrv
        jp      c, ret_false
        call    fp_path
        jp      c, ret_false            ; SRC absent / error
        ld      a, (FSMPB + 1)
        and     6                       ; directory / trailing
        jp      nz, ret_false
        ld      hl, (FSMPB + 24)        ; start high half
        ld      a, h
        or      l
        jp      nz, ret_false           ; past record space
        ld      hl, (FSMPB + 22)
        ld      (fp_start), hl
        ld      hl, FSMPB + 26
        ld      de, fp_size
        ld      bc, 4
        ldir
        ld      hl, (FSMPB + 30)
        ld      (fp_load), hl
        call    fp_units_calc
        jp      c, ret_false
        ld      hl, linebuf + 64
        call    fp_stripdrv
        jp      c, ret_false
        call    fp_path
        jr      c, pcp_v1_absent
        ld      a, (FSMPB + 1)
        and     6                       ; existing directory
        jp      nz, ret_false           ; or trailing slash
        jr      pcp_v1_dst
pcp_v1_absent:
        or      a
        jp      nz, ret_false           ; A = 1: error
        ld      a, (FSMPB + 1)
        and     4
        jp      nz, ret_false
pcp_v1_dst:
        call    fp_save_name            ; destination name
        call    fp_save_dir             ; destination parent
        call    fp_pb_namedir
        ld      a, 1
        ld      (FSMPB + 1), a           ; ALLOC no-reuse
        ld      hl, fp_size
        ld      de, FSMPB + 26
        ld      bc, 4
        ldir
        ld      hl, (fp_load)
        ld      (FSMPB + 30), hl
        call    svc_wrap
        db      054h                    ; FSMOD ALLOC
        jp      c, ret_false            ; disk full etc.
        ld      hl, (FSMPB + 24)
        ld      a, h
        or      l
        jr      nz, pcp_v1_abort        ; past record space
        ld      hl, (FSMPB + 22)
        ld      (fp_dst), hl
        call    fp_xfer
        jr      c, pcp_v1_abort
        ; PB still holds the ALLOC pending state; only
        ; size/load are read by COMMIT (COPY's shape)
        ld      hl, fp_size
        ld      de, FSMPB + 26
        ld      bc, 4
        ldir
        ld      hl, (fp_load)
        ld      (FSMPB + 30), hl
        call    svc_wrap
        db      055h                    ; FSMOD COMMIT
        jp      c, ret_false
        jp      ret_true
pcp_v1_abort:
        ; reclaim the no-reuse reservation by recomputing
        ; the free index (the old destination file was
        ; never touched) when a 1,024-byte REBUILD work
        ; buffer fits past cons_ptr; otherwise the
        ; reservation leaks until the next REBUILD.
        ld      hl, CONS_END
        ld      de, (cons_ptr)
        or      a
        sbc     hl, de                  ; arena tail bytes
        ld      de, 1024
        or      a
        sbc     hl, de
        jp      c, ret_false            ; no room: leak
        call    fsm_pb0
        ld      hl, (cons_ptr)
        ld      (FSMPB + 36), hl        ; work buffer
        call    svc_wrap
        db      05eh                    ; FSMOD REBUILD
        jp      ret_false
; file_write_data moved here from the resident image
; (roadmap 777): its only caller is p_filewrite above,
; and the resident headroom paid for the rename-file /
; copy-file primitive registrations.
; file_write_data: NAMEBUF set, hl = source, de = length.
; FS1 media only (fs_mode 1): first-fit allocation from
; the free index, existing entry reused when it fits,
; otherwise the old extent is freed and a new one taken.
; Legacy / read-only media fail honestly (carry set).
file_write_data:
        ld      (tscm_wsrc), hl
        ld      (tscm_wlen), de
        call    file_begin
        ret     c
        ld      a, (fs_mode)
        cp      1
        jp      nz, fwd_fail
        ; sectors needed
        ld      hl, (tscm_wlen)
        ld      de, 255
        add     hl, de
        ld      a, h
        or      a
        jr      nz, fwd_sec
        ld      a, 1
fwd_sec:
        ld      (tscm_wsec), a
        call    find_entry
        jr      c, fwd_alloc
        ld      (tscm_wentry), hl
        ; old sectors from old size at +12
        ld      de, 12
        add     hl, de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      a, d
        or      e
        jr      z, fwd_old0
        dec     de
        ld      a, d
        inc     a
        jr      fwd_oldsec
fwd_old0:
        xor     a
fwd_oldsec:
        ld      b, a
        ld      a, (tscm_wsec)
        cp      b
        jr      c, fwd_reuse
        jr      z, fwd_reuse
        ; free the old extent, clear the entry, allocate
        ld      hl, (tscm_wentry)
        ld      de, 10
        add     hl, de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)                  ; de = old start
        ld      a, b
        or      a
        jr      z, fwd_clr
        push    bc
        push    de
        ld      hl, (tscm_wentry)
        ld      de, 12
        add     hl, de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        dec     de
        ld      a, d
        inc     a
        ld      e, a
        ld      d, 0                     ; de = old sectors
        pop     hl                      ; hl = old start
        call    fs_free_extent
        pop     bc
        ; reload the directory block (index ops keep DIRBUF,
        ; but be safe) and find the entry again
        call    find_entry
        ret     c
        ld      (tscm_wentry), hl
fwd_clr:
        ld      hl, (tscm_wentry)
        ld      (hl), 0                 ; free the slot
        call    dir_save_n
        ret     c
        jr      fwd_alloc
fwd_reuse:
        ld      hl, (tscm_wentry)
        ld      de, 10
        add     hl, de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      (tscm_wstart), de
        jp      fwd_write
fwd_alloc:
        ; first-fit in the free index (IDXBUF: count at +4,
        ; extents of 4 bytes from +8: start, length)
        ld      a, (IDXBUF + 4)
        or      a
        jp      z, fwd_fail
        ld      b, a
        ld      hl, IDXBUF + 8
fwd_scan:
        push    bc
        push    hl
        inc     hl
        inc     hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)                  ; de = extent length
        ld      a, (tscm_wsec)
        ld      l, a
        ld      h, 0
        or      a
        sbc     hl, de                  ; needed - length
        jr      c, fwd_fit
        jr      z, fwd_fit
        pop     hl
        ld      de, 4
        add     hl, de
        pop     bc
        djnz    fwd_scan
        jp      fwd_fail
fwd_fit:
        pop     hl                      ; extent pointer
        pop     bc
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      (tscm_wstart), de
        ; shrink the extent from the front
        push    hl
        ld      a, (tscm_wsec)
        ld      l, a
        ld      h, 0
        add     hl, de
        ex      de, hl                   ; de = new start
        pop     hl
        dec     hl
        ld      (hl), e
        inc     hl
        ld      (hl), d
        inc     hl                      ; hl = length field
        push    hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)                  ; de = extent length
        ld      a, (tscm_wsec)
        ld      l, a
        ld      h, 0
        ex      de, hl
        or      a
        sbc     hl, de                  ; length - needed
        ex      de, hl                  ; de = new length
        pop     hl                      ; hl = length field
        ld      (hl), e
        inc     hl
        ld      (hl), d
        ; an emptied extent stays as length 0; idx_check
        ; would reject it, so remove it if length hit 0
        ld      a, d
        or      e
        jp      nz, fwd_idxsave
        ; remove extent at hl-3: shift the tail down
        dec     hl
        dec     hl
        dec     hl                      ; hl = extent ptr
        ld      a, (IDXBUF + 4)
        dec     a
        ld      (IDXBUF + 4), a
        ; bytes to move: (count_after) * 4; compute from
        ; the position: tail = IDXBUF+8+count*4 - (hl+4)
        push    hl
        ld      a, (IDXBUF + 4)
        add     a, a
        add     a, a
        ld      e, a
        ld      d, 0
        ld      hl, IDXBUF + 8
        add     hl, de                  ; hl = new end
        pop     de                      ; de = extent ptr
        or      a
        sbc     hl, de                  ; hl = tail bytes
        ld      b, h
        ld      c, l
        ld      a, b
        or      c
        jp      z, fwd_idxsave
        ex      de, hl                  ; hl = extent ptr
        push    hl
        ld      de, 4
        add     hl, de                  ; hl = source
        pop     de                      ; de = dest
        ldir
fwd_idxsave:
        call    idx_save
        ret     c
        call    find_free
        ret     c
        ld      (tscm_wentry), hl
        ; fill the entry: name, start, size, load 0
        ex      de, hl
        ld      hl, NAMEBUF
        ld      bc, 10
        ldir
        ex      de, hl
        ld      de, (tscm_wstart)
        ld      (hl), e
        inc     hl
        ld      (hl), d
        inc     hl
        ld      de, (tscm_wlen)
        ld      (hl), e
        inc     hl
        ld      (hl), d
        inc     hl
        xor     a
        ld      (hl), a
        inc     hl
        ld      (hl), a
fwd_write:
        ld      hl, (tscm_wsrc)
        ld      (tscm_fptr), hl
        ld      hl, (tscm_wstart)
        ld      (tscm_frec), hl
        ld      a, (tscm_wsec)
        ld      (tscm_fsec), a
fwd_wl:
        ld      a, (tscm_fsec)
        or      a
        jp      z, fwd_upd
        dec     a
        ld      (tscm_fsec), a
        ld      de, (tscm_frec)
        ld      hl, (tscm_fptr)
        ld      a, (fs_drv)
        or      a
        jp      nz, fwd_wrd
        call    C_DWRITE
        jp      fwd_wchk
fwd_wrd:
        call    C_RWRITE
fwd_wchk:
        ret     c
        ld      hl, (tscm_fptr)
        ld      de, 256
        add     hl, de
        ld      (tscm_fptr), hl
        ld      hl, (tscm_frec)
        inc     hl
        ld      (tscm_frec), hl
        jp      fwd_wl
fwd_upd:
        ; update size in the entry (reuse path) and flush
        ld      hl, (tscm_wentry)
        ld      de, 12
        add     hl, de
        ld      de, (tscm_wlen)
        ld      (hl), e
        inc     hl
        ld      (hl), d
        jp      dir_save_n
fwd_fail:
        scf
        ret

; ---- B14: hierarchical file-specification forms ----
; load / file-read / file-exists / file-write and
; stream-open (via the exported fp_resolve /
; fp_alloc stubs) accept the common file
; specification on the current drive: on an FS2
; volume a hierarchical path with components of
; up to 16 chars (at most 63 chars of path text,
; the linebuf half), resolved through FS2_PATH
; in the drive's cwd; a current-drive FD0:/RD0:
; prefix is accepted and stripped, another
; drive is refused (fp_stripdrv, as delete-file
; already did).  On ver.0 / legacy media only a
; bare root name works, exactly as before.
; OBASE / SCALC / TSCMSH inherit this through
; stream-open / file-write / load.

; fp_resolve: (op_a) = name STR -> carry clear
; with (tscm_fstart)/(tscm_filelen) set and the
; layer established on the current drive;
; carry set = absent / directory / bad spec /
; unreadable medium (the caller then tries the
; foreign-format layer, as before).
fp_resolve:
        ld      hl, (op_a)
        ld      de, linebuf
        call    fp_strcpy
        ret     c
        call    file_begin
        ret     c
        call    fs_is_ver1
        jr      c, fpr_v1
        ld      hl, linebuf
        call    fp_stripdrv
        ret     c
        call    fp_bare
        ret     c
        call    find_entry
        ret     c
        ld      de, 10
        add     hl, de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      (tscm_fstart), de
        inc     hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      (tscm_filelen), de
        or      a
        ret
fpr_v1:
        ld      hl, linebuf
        call    fp_stripdrv
        ret     c
        call    fp_path
        ret     c                       ; absent / error
        ld      a, (FSMPB + 1)
        and     6                       ; directory / trailing /
        jp      nz, fpr_bad
        ld      hl, (FSMPB + 28)
        ld      a, h
        or      l
        jp      nz, fpr_bad              ; size past 64K
        ld      hl, (FSMPB + 22)
        ld      (tscm_fstart), hl
        ld      hl, (FSMPB + 26)
        ld      (tscm_filelen), hl
        or      a
        ret
fpr_bad:
        scf
        ret

; fp_alloc: (op_a) = name STR -> FS2 ALLOC
; (no-reuse, reserve-max) on the current drive.
; Carry clear: (fp_start) = start record,
; (fp_units) = reserved sectors, and the name /
; parent fields are saved in st_wname / st_wdir
; for the COMMIT (the PB itself may be reused
; by readers while a stream writer is open).
; Carry set with (fp_flag) = 0: not an FS2
; volume (the caller takes its legacy path);
; (fp_flag) = 1: FS2 form refused / failed.
fp_alloc:
        xor     a
        ld      (fp_flag), a
        ld      hl, (op_a)
        ld      de, linebuf
        call    fp_strcpy
        jp      c, fpa_bad
        call    file_begin
        jp      c, fpa_bad
        call    fs_is_ver1
        jr      nc, fpa_legacy          ; not FS2
        ld      a, 1
        ld      (fp_flag), a
        ld      hl, linebuf
        call    fp_stripdrv
        jp      c, fpa_bad
        call    fp_path
        jr      nc, fpa_exists
        or      a
        jp      nz, fpa_bad             ; A=1: error
        jr      fpa_go                  ; absent: create
fpa_exists:
        ld      a, (FSMPB + 1)
        and     6
        jp      nz, fpa_bad             ; directory
fpa_go:
        call    fp_save_name
        call    fp_save_dir
        ld      hl, fp_name
        ld      de, st_wname
        ld      bc, 16
        ldir
        ld      hl, fp_dir
        ld      de, st_wdir
        ld      bc, 4
        ldir
        call    fp_pb_namedir
        ld      a, 3                    ; no-reuse + reserve-max
        ld      (FSMPB + 1), a
        call    svc_wrap
        db      054h                    ; FS2_ALLOC
        jp      c, fpa_bad
        ld      hl, (FSMPB + 22)
        ld      (fp_start), hl
        ld      hl, (FSMPB + 27)
        ld      (fp_units), hl
        or      a
        ret
fpa_legacy:
        scf
        ret
fpa_bad:
        ld      a, 1
        ld      (fp_flag), a
        scf
        ret

; fp_write_all: file-write body.  Carry clear =
; written through the FS2 form; carry set with
; (fp_flag) = 0 = not FS2 (legacy path next),
; (fp_flag) = 1 = FS2 failure.  The text is
; (tscm_wsrc2)/(tscm_wlen); sectors go through
; tscm_loadbuf on the current drive.
fp_write_all:
        call    fp_alloc
        ret     c
        ld      hl, (tscm_wlen)
        ld      de, (fp_units)
        ld      a, d
        or      a
        jr      nz, fpw_capok           ; >= 256 sectors
        ld      d, e
        ld      e, 0                    ; de = reserved*256
        or      a
        sbc     hl, de
        jr      c, fpw_capok
        jp      nz, fpw_bad             ; over reservation
fpw_capok:
        ld      hl, (fp_start)
        ld      (fp_dst), hl
        ld      hl, 0
        ld      (fp_done), hl
fpw_lp:
        ld      hl, (fp_done)
        ld      de, (tscm_wlen)
        or      a
        sbc     hl, de
        jr      nc, fpw_commit          ; all written
        ; one sector: copy min(256, left) + zero pad
        ld      hl, tscm_loadbuf
        ld      b, 0
        xor     a
fpw_z:
        ld      (hl), a
        inc     hl
        djnz    fpw_z
        ld      hl, (tscm_wlen)
        ld      de, (fp_done)
        or      a
        sbc     hl, de                  ; hl = left
        ld      a, h
        or      a
        jr      nz, fpw_full
        ld      a, l
        jr      fpw_n
fpw_full:
        xor     a                       ; 256 -> b = 0
fpw_n:
        ld      b, a
        ld      hl, (tscm_wsrc2)
        ld      de, (fp_done)
        add     hl, de
        ld      de, tscm_loadbuf
        ld      a, b
        or      a
        jr      z, fpw_256
        ld      c, b
        ld      b, 0
        ldir
        jr      fpw_wr
fpw_256:
        ld      bc, 256
        ldir
fpw_wr:
        ld      de, (fp_dst)
        ld      hl, tscm_loadbuf
        ld      a, (fs_drv)
        or      a
        jr      nz, fpw_rd
        call    C_DWRITE
        jr      fpw_chk
fpw_rd:
        call    C_RWRITE
fpw_chk:
        jp      c, fpw_bad
        ld      hl, (fp_dst)
        inc     hl
        ld      (fp_dst), hl
        ld      hl, (fp_done)
        ld      de, 256
        add     hl, de
        ld      (fp_done), hl
        jr      fpw_lp
fpw_commit:
        call    fsm_pb0
        ld      hl, st_wname
        ld      de, FSMPB + 2
        ld      bc, 16
        ldir
        ld      hl, st_wdir
        ld      de, FSMPB + 18
        ld      bc, 4
        ldir
        ld      hl, (tscm_wlen)
        ld      (FSMPB + 26), hl
        call    svc_wrap
        db      055h                    ; FS2_COMMIT
        ret     nc
fpw_bad:
        ld      a, 1
        ld      (fp_flag), a
        scf
        ret
