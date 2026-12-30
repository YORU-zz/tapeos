; diffpatch.inc - DIFF / PATCH commands (user request
; 2026-12-14: with TAR, a modify-and-return loop -
; unpack, edit, diff, tar the patch back, apply it).
; TOSD programs, load 0x4000, X1 only (the native
; FS1 layer below; same constraint as DIR's native
; side). The two programs share this body the way
; DATE/TIME/CAL share datetime.inc:
;   DP_MODE 0  DIFF   unified diff of OLD and NEW
;   DP_MODE 1  PATCH  apply a unified diff to FILE
;
; The format is the unified diff subset GNU diff -u
; emits and GNU patch reads, so a patch made here
; applies on the host and a host-made patch applies
; here: --- / +++ headers, @@ hunks with 3 context
; lines, ' ' / '-' / '+' body lines and the
; "\ No newline at end of file" marker. DIFF trims
; the common prefix/suffix, then runs an LCS dynamic
; program on the middle (up to 60 lines a side); a
; larger middle is emitted as one delete-all /
; insert-all block, which is coarser but still a
; valid patch. PATCH applies hunks at their stated
; positions and verifies every context and deleted
; line; there is no fuzz or offset search, and a
; mismatch writes nothing. One file per patch.
;
; Argument form (roadmap 82), completes with no
; keystrokes:
;   DIFF:  G 4000 [-v] [-u] [0|1] OLD NEW [-o OUT]
;   PATCH: G 4000 [-v] [0|1] FILE PATCHFILE [-o OUT]
; The optional 0/1 is the default drive (0 = FD,
; 1 = RAMDISK).  Every file operand is a path:
; FD0:/BIN/FOO, RD0:FOO, a hierarchical or
; cwd-relative path on an FS2 volume
; (16-char names, FS2 services via fs2cons.inc),
; or a plain 10-char root name on a FS0 /
; legacy volume; a drive prefix selects the
; drive per operand, a bare name uses the
; default drive and its cwd.  DIFF
; prints the patch on the screen, or writes it to
; OUT with -o. PATCH rewrites FILE in place, or
; writes the result to OUT with -o. Argument form
; prints no banner (user rule, 2026-12-14): -v /
; --verbose adds the banner (and a one-line result
; for the file-writing forms), -V / --version as
; the first argument prints the banner only
; (veropt.inc). Errors are always reported. With
; no arguments the run is interactive (banner +
; DRIVE? / name / OUTPUT? prompts; an empty
; OUTPUT? is the screen for DIFF, in-place for
; PATCH).
;
; Exit codes (ARGBUF+63, spec 1.6): DIFF 0 = same,
; 1 = different, 2 = error. PATCH 0 = applied,
; 1 = patch did not apply, 2 = error.
;
; Limits: each input file at most 10240 bytes and
; 512 lines (B43: raised from 8192). The output
; (patch text / patched result) streams to a
; reserved extent sector by sector, so it is
; bounded by the reservation (24576 bytes worst
; case, less on a nearly full volume), not by a
; RAM buffer; a failed patch aborts the
; reservation and the old file stays intact.
; Lines end at LF; a CR before the LF is
; not part of the line (CRLF input reads clean,
; output is LF). A final line without LF is kept
; as such. Native formats only (TOSD legacy / FS1
; / RAMDISK, via fs1prog.inc); a legacy disk stays
; legacy and FS1 read-only mode 2 is refused for
; writing. Writing follows the COPY reserve /
; commit shape: the new data is written to a
; reserved extent first and the directory entry
; committed last, so a failed write leaves the
; old file intact.
;
; Memory: program below 0x6200; DP table 0x6200
; (37 x 37, DPMAX 36 - the LCS middle cap fell
; from 60 to pay for the larger file buffers;
; a larger middle is the coarser delete-all /
; insert-all block, still a valid patch), DIRBUF
; 0x6800, OPSBUF 0x6B00 (edit script, 1024 ops),
; output staging sector 0x6F00, line tables
; 0x7000 / 0x7800 (512 x 4 bytes), file buffers
; 0x8000 / 0xA800 (10240 each, ending at the
; EPOOL seat 0xD000 - the old OUTBUF at 0xC000
; overwrote it). Assemble from the tapeos/
; directory.

IOCS_BASE       equ     0e400h
DIRBUF          equ     06800h
IDXBUF          equ     06900h
SECBUF          equ     06a00h
OPSBUF          equ     06b00h
ATAB            equ     07000h
BTAB            equ     07800h
ABUF            equ     08000h
BBUF            equ     0a800h
OUTSTG          equ     06f00h
DPBUF           equ     06200h
MAXSIZE         equ     10240
OUTMAX          equ     24576
MAXLINES        equ     512
DPMAX           equ     36

        org     04000h
        jp      dp_main

FS1_HDIO        equ     1       ; HD0: record route
        include "src/fs1prog.inc"
F2_HDIO         equ     1       ; HD0: path route
        include "src/fs2cons.inc"
        include "src/arglib.inc"
        include "src/veropt.inc"

dp_main:
        call    ver_check               ; -V/--version?
        ret     c                       ; banner only
        xor     a
        ld      (dp_verb), a
        ld      (dp_on), a
        ld      (dp_drv), a
        ld      (dp_outgiven), a
        ld      (dp_poscnt), a
        call    get_argc
        or      a
        jp      z, dp_inter
        ld      (dp_argc), a
        ld      a, 1
        ld      (dp_on), a
        call    dp_parse_args
        jr      c, dp_usage
        ld      hl, msg_banner
        call    prt_verb
        jp      dp_run
dp_usage:
        ld      hl, msg_usage
        call    C_PRTMSG
        ld      a, 2
        jr      dp_exit

; dp_exit: A = exit code -> ARGBUF+63 (spec 1.6)
dp_exit:
        push    af
        call    out_abort               ; no-op if none held
        call    C_ARGADR
        ld      de, 63
        add     hl, de
        pop     af
        ld      (hl), a
        ret

; prt_verb: print HL only when it may be shown
; (interactive always, argument form only -v).
prt_verb:
        ld      a, (dp_on)
        or      a
        jr      z, pv_go
        ld      a, (dp_verb)
        or      a
        ret     z
pv_go:
        jp      C_PRTMSG

; ---------------------------------------------------------------
; argument parsing
; ---------------------------------------------------------------
dp_parse_args:
        xor     a
        ld      (dp_idx), a
dpa_lp:
        ld      a, (dp_idx)
        ld      hl, dp_argc
        cp      (hl)
        jp      nc, dpa_done
        call    arg_nth                 ; hl = token
        ret     c
        ld      a, (hl)
        cp      '-'
        jp      nz, dpa_pos
        inc     hl
        ld      a, (hl)
        or      a
        jp      z, dpa_pos              ; "-" alone: a name
        cp      'v'
        jr      z, dpa_verb
        cp      'u'
        jr      z, dpa_u
        cp      'o'
        jr      z, dpa_out
        cp      '-'
        jp      nz, dpa_bad
        inc     hl
        ld      a, (hl)
        or      a
        jp      z, dpa_next              ; "--": names follow
        ; only --verbose is a long option here; the
        ; token start was consumed, so re-fetch it
        ld      a, (dp_idx)
        call    arg_nth
        ld      de, msg_verb_long
        call    vc_eq
        jp      nz, dpa_bad
dpa_verb:
        ; "-v" must be the whole token
        ld      a, (dp_idx)
        call    arg_nth
        ld      de, msg_verb_short
        call    vc_eq
        jr      z, dpa_verbset
        ld      a, (dp_idx)
        call    arg_nth
        ld      de, msg_verb_long
        call    vc_eq
        jp      nz, dpa_bad
dpa_verbset:
        ld      a, 1
        ld      (dp_verb), a
        jp      dpa_next
dpa_u:
        IF      DP_MODE = 1
        jp      dpa_bad                  ; PATCH has no -u
        ENDIF
        inc     hl
        ld      a, (hl)
        or      a
        jp      nz, dpa_bad
        jp      dpa_next
dpa_out:
        inc     hl
        ld      a, (hl)
        or      a
        jp      nz, dpa_bad
        ld      a, (dp_idx)
        inc     a
        ld      (dp_idx), a
        ld      a, (dp_idx)
        ld      hl, dp_argc
        cp      (hl)
        jr      nc, dpa_bad
        call    arg_nth
        ret     c
        ld      de, name_out
        call    opp_copy_text
        jr      c, dpa_bad
        ld      a, 1
        ld      (dp_outgiven), a
        jr      dpa_next
dpa_pos:
        ; drive token? "0"/"1" before any positional
        ld      a, (dp_poscnt)
        or      a
        jr      nz, dpa_name
        ld      a, (dp_idx)
        call    arg_nth
        ld      a, (hl)
        cp      '0'
        jr      z, dpa_maybedrv
        cp      '1'
        jr      z, dpa_maybedrv
        cp      '2'
        jr      z, dpa_maybedrv
        cp      '3'
        jr      z, dpa_maybedrv
        cp      '4'
        jr      nz, dpa_name
dpa_maybedrv:
        push    af
        inc     hl
        ld      a, (hl)
        or      a
        jr      nz, dpa_notdrv
        pop     af
        sub     '0'
        ld      (dp_drv), a
        jr      dpa_next
dpa_notdrv:
        pop     af
dpa_name:
        ld      a, (dp_poscnt)
        cp      2
        jr      nc, dpa_bad
        ld      a, (dp_poscnt)
        or      a
        ld      de, name_a
        jr      z, dpa_cpname
        ld      de, name_b
dpa_cpname:
        push    de
        ld      a, (dp_idx)
        call    arg_nth
        pop     de
        call    opp_copy_text
        jr      c, dpa_bad
        ld      hl, dp_poscnt
        inc     (hl)
dpa_next:
        ld      a, (dp_idx)
        inc     a
        ld      (dp_idx), a
        jp      dpa_lp
dpa_done:
        ld      a, (dp_poscnt)
        cp      2
        jr      nz, dpa_bad
        or      a
        ret
dpa_bad:
        scf
        ret

; ---------------------------------------------------------------
; interactive form
; ---------------------------------------------------------------
dp_inter:
        ld      hl, msg_banner
        call    C_PRTMSG
        ld      hl, msg_driveq
        call    C_PRTMSG
        ld      hl, linebuf
        ld      b, 4
        call    C_GETLIN
        ld      a, (linebuf)
        or      a
        jr      z, dpi_names
        cp      '0'
        jr      z, dpi_names
        cp      '1'
        jr      z, dpi_drv1
        cp      '2'
        jr      z, dpi_drv24
        cp      '3'
        jr      z, dpi_drv24
        cp      '4'
        jp      nz, dp_usage
dpi_drv24:
        sub     '0'
        ld      (dp_drv), a
        jr      dpi_names
dpi_drv1:
        ld      a, 1
        ld      (dp_drv), a
dpi_names:
        IF      DP_MODE = 0
        ld      hl, msg_oldq
        ELSE
        ld      hl, msg_fileq
        ENDIF
        ld      de, name_a
        call    dpi_ask
        jp      c, dp_usage
        IF      DP_MODE = 0
        ld      hl, msg_newq
        ELSE
        ld      hl, msg_patchq
        ENDIF
        ld      de, name_b
        call    dpi_ask
        jp      c, dp_usage
        ld      hl, msg_outq
        call    C_PRTMSG
        ld      hl, linebuf
        ld      b, 63
        call    C_GETLIN
        ld      a, (linebuf)
        or      a
        jr      z, dp_run
        ld      hl, linebuf
        ld      de, name_out
        call    opp_copy_text
        jp      c, dp_usage
        ld      a, 1
        ld      (dp_outgiven), a
        jr      dp_run
; dpi_ask: HL = prompt, DE = path buffer;
; carry = bad path text
dpi_ask:
        push    de
        call    C_PRTMSG
        ld      hl, linebuf
        ld      b, 63
        call    C_GETLIN
        ld      hl, linebuf
        pop     de
        jp      opp_copy_text

dp_run:
        IF      DP_MODE = 0
        jp      diff_run
        ELSE
        jp      patch_run
        ENDIF

; ---------------------------------------------------------------
; file loading
; ---------------------------------------------------------------
; load_file: (ld_path) -> path text, (ld_desc) ->
; descriptor, (ld_buf) -> buffer.  -> (ld_size),
; (ld_load); carry = error with A = 1 no TOSD,
; 2 not found, 3 too big, 4 I/O, 6 bad name,
; 7 directory, 8 path on a FS0 volume.
load_file:
        ld      hl, (ld_path)
        ld      a, (dp_drv)
        ld      de, (ld_desc)
        call    opp_resolve
        jr      c, lf_reserr
        ld      hl, (ld_desc)
        inc     hl
        inc     hl
        ld      a, (hl)                 ; exists?
        or      a
        jr      z, lf_notfound
        ld      hl, (ld_desc)
        ld      de, 30
        add     hl, de
        ld      a, (hl)                 ; big flag
        or      a
        jr      nz, lf_toobig
        ld      hl, (ld_desc)
        ld      a, (hl)
        ld      (t_drv), a
        ld      de, 4
        add     hl, de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      (ld_start), de
        inc     hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      (ld_size), de
        inc     hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      (ld_load), de
        ld      hl, (ld_size)
        ld      de, MAXSIZE + 1
        or      a
        sbc     hl, de
        jr      nc, lf_toobig
        ld      hl, (ld_size)
        call    units_of
        ld      (ld_units), hl
        or      a
        ret
; ld_read: direct record read of the resolved file
; (no FS service: safe between ALLOC and COMMIT).
ld_read:
        ld      hl, (ld_start)
        ld      (t_rec), hl
        ld      hl, (ld_buf)
        ld      (t_buf), hl
        ld      a, (ld_units)
        ld      (t_chunk), a            ; units <= 40
        call    move_chunk_read
        jr      c, lf_ioerr
        or      a
        ret
lf_reserr:                              ; a = opp error
        cp      1
        jr      z, lf_notosd
        cp      3
        ld      a, 7
        jr      z, lf_err
        cp      6
        ld      a, 8
        jr      z, lf_err
        cp      7
        jr      z, lf_ioerr
        ld      a, 6
        jr      lf_err
lf_notosd:
        ld      a, 1
        jr      lf_err
lf_notfound:
        ld      a, 2
        jr      lf_err
lf_toobig:
        ld      a, 3
        jr      lf_err
lf_ioerr:
        ld      a, 4
lf_err:
        scf
        ret

; load_or_die: (ld_path)/(ld_buf) as load_file; on
; error print "PATH: reason" and jump to exit 2.
load_or_die:
        call    load_file
        jr      c, lod_err
        call    ld_read
        ret     nc
        jr      lod_err
resolve_or_die:
        call    load_file
        ret     nc
        jr      lod_err
read_or_die:
        call    ld_read
        ret     nc
lod_err:
        push    af
        ld      hl, (ld_path)
        call    print_str
        ld      hl, msg_colon
        call    C_PRTMSG
        pop     af
        cp      1
        ld      hl, msg_notosd
        jr      z, lod_prt
        cp      2
        ld      hl, msg_notfound
        jr      z, lod_prt
        cp      3
        ld      hl, msg_toobig
        jr      z, lod_prt
        cp      6
        ld      hl, msg_badname
        jr      z, lod_prt
        cp      7
        ld      hl, msg_isdir
        jr      z, lod_prt
        cp      8
        ld      hl, msg_notver1
        jr      z, lod_prt
        ld      hl, msg_ioerr
lod_prt:
        call    C_PRTMSG
        ld      a, 2
        jp      dp_exit

; print_str: HL = NUL-terminated path text
print_str:
        ld      a, (hl)
        or      a
        ret     z
        inc     hl
        push    hl
        call    C_CONOUT
        pop     hl
        jr      print_str

; move_chunk_read / move_chunk_write: (t_chunk)
; records between (t_drv, t_rec) and (t_buf).
move_chunk_read:
        ld      a, (t_chunk)
        or      a
        ret     z
        ld      b, a
mcr_lp:
        push    bc
        ld      de, (t_rec)
        ld      hl, (t_buf)
        ld      a, (t_drv)
        call    sec_read
        jr      c, mcr_err
        call    t_advance
        pop     bc
        djnz    mcr_lp
        or      a
        ret
mcr_err:
        pop     bc
        scf
        ret
move_chunk_write:
        ld      a, (t_chunk)
        or      a
        ret     z
        ld      b, a
mcw_lp:
        push    bc
        ld      de, (t_rec)
        ld      hl, (t_buf)
        ld      a, (t_drv)
        call    sec_write
        jr      c, mcw_err
        call    t_advance
        pop     bc
        djnz    mcw_lp
        or      a
        ret
mcw_err:
        pop     bc
        scf
        ret
t_advance:
        ld      hl, (t_rec)
        inc     hl
        ld      (t_rec), hl
        ld      hl, (t_buf)
        ld      de, 256
        add     hl, de
        ld      (t_buf), hl
        ret
sec_read:
        cp      3
        jr      nz, sec_read_lo
        ld      a, 1
        jp      hd_rec_io
sec_read_lo:
        cp      4
        jr      nz, sec_read_fd
        ld      a, 1
        jp      lo_rec_io
sec_read_fd:
        or      a
        jp      nz, C_RREAD
        jp      C_DREAD
sec_write:
        cp      3
        jr      nz, sec_write_lo
        ld      a, 2
        jp      hd_rec_io
sec_write_lo:
        cp      4
        jr      nz, sec_write_fd
        ld      a, 2
        jp      lo_rec_io
sec_write_fd:
        or      a
        jp      nz, C_RWRITE
        jp      C_DWRITE

; units_of: HL = byte size -> HL = ceil(size / 256)
units_of:
        ld      a, l
        or      a
        ld      a, h
        jr      z, uo_exact
        inc     a
uo_exact:
        ld      l, a
        ld      h, 0
        ret

; ---------------------------------------------------------------
; file writing (COPY reserve / commit shape)
; ---------------------------------------------------------------
; write_file: (wr_path) -> output path text (0 =
; (wr_desc) already resolved, the in-place form),
; (wr_size), (wr_load); data at OUTSTG (only the
; empty-patch form still uses this; real output
; streams, see out_open). carry =
; error, A = 1 no TOSD, 2 damaged, 3 directory
; full, 4 disk full, 5 I/O, 6 bad name,
; 7 directory, 8 path on a FS0 volume.  The old
; file stays intact until the commit.
write_file:
        ld      hl, (wr_path)
        ld      a, h
        or      l
        jr      z, wf_prep
        ld      a, (dp_drv)
        ld      de, desc_out
        call    opp_resolve
        jr      c, wf_reserr
        ld      hl, desc_out
        ld      (wr_desc), hl
wf_prep:
        call    dst_prepare
        ret     c
        ld      hl, (wr_size)
        call    units_of
        ld      (wr_units), hl
        ld      hl, (wr_start)
        ld      (t_rec), hl
        ld      hl, OUTSTG
        ld      (t_buf), hl
        ld      a, (wr_units)
        ld      (t_chunk), a
        call    move_chunk_write
        jr      c, wf_abort
        jp      dst_commit
wf_abort:
        call    dst_abort
        ld      a, 5
        scf
        ret
wf_reserr:                              ; a = opp error
        cp      1
        jr      z, wf_err               ; a = 1 already
        cp      3
        ld      a, 7
        jr      z, wf_err
        cp      6
        ld      a, 8
        jr      z, wf_err
        cp      7
        ld      a, 5
        jr      z, wf_err
        ld      a, 6
wf_err:
        scf
        ret

; write_or_die: write_file with the error printed
; as "NAME: reason", exit 2 on failure.
write_or_die:
        call    write_file
        ret     nc
wod_report:
        push    af
        ld      hl, (wr_path)
        ld      a, h
        or      l
        jr      nz, wod_path
        ld      hl, (wr_desc)
        ld      de, 14
        add     hl, de
        call    f2_print_name16
        jr      wod_colon
wod_path:
        call    print_str
wod_colon:
        ld      hl, msg_colon
        call    C_PRTMSG
        pop     af
        cp      1
        ld      hl, msg_notosd
        jr      z, wod_prt
        cp      2
        ld      hl, msg_damaged
        jr      z, wod_prt
        cp      3
        ld      hl, msg_dirfull
        jr      z, wod_prt
        cp      4
        ld      hl, msg_diskfull
        jr      z, wod_prt
        cp      6
        ld      hl, msg_badname
        jr      z, wod_prt
        cp      7
        ld      hl, msg_isdir
        jr      z, wod_prt
        cp      8
        ld      hl, msg_notver1
        jr      z, wod_prt
        ld      hl, msg_ioerr
wod_prt:
        call    C_PRTMSG
        ld      a, 2
        jp      dp_exit

dst_prepare:
        xor     a
        ld      (wr_active), a
        ld      (wr_old_exists), a
        ld      hl, (wr_desc)
        inc     hl
        ld      a, (hl)                 ; FS2?
        or      a
        jp      nz, dp_prepare_v1
        ld      hl, (wr_desc)
        ld      a, (hl)
        ld      (fs_drv), a
        ld      (t_drv), a
        call    fs_begin
        jp      c, dp_notosd
        ld      a, (fs_mode)
        ld      (dst_mode), a
        cp      2
        jp      z, dp_damaged
        ld      hl, (wr_desc)
        ld      de, 14
        add     hl, de
        ld      de, NAMEBUF
        ld      bc, 10
        ldir
        call    find_entry
        jr      c, dp_slot
        ld      a, 1
        ld      (wr_old_exists), a
        ld      de, 10
        add     hl, de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      (wr_old_start), de
        inc     hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      (wr_old_size), de
        jr      dp_reserve
dp_slot:
        call    find_free
        jp      c, dp_dirfull
dp_reserve:
        ld      hl, (wr_size)
        call    units_of
        ld      (wr_units), hl
        ld      (wr_resv), hl
        ld      a, h
        or      l
        jr      z, dp_zero
        ld      a, (dst_mode)
        cp      1
        jr      z, dp_fs1
        call    dir_load0
        jp      c, dp_ioerr
        ld      hl, (DIRBUF + 6)
        ld      (wr_start), hl
        ex      de, hl
        ld      hl, (fs_cap)
        or      a
        sbc     hl, de                  ; append space
        jp      c, dp_diskfull
        jp      z, dp_diskfull
        ld      de, (wr_units)
        or      a
        sbc     hl, de
        jp      nc, dp_ok               ; whole request fits
        add     hl, de                  ; avail < request:
        ld      (wr_units), hl          ; reserve what is
        ld      (wr_resv), hl           ; there (streaming)
        jp      dp_ok
dp_zero:
        ld      hl, (fs_dstart)
        ld      (wr_start), hl
        jp      dp_ok
dp_fs1:
        ld      a, (IDXBUF + 4)
        or      a
        jp      z, dp_diskfull
        ld      b, a
        ld      hl, IDXBUF + 8
        ld      (dp_ptr), hl
        ld      a, b
        ld      (dp_left), a
        ld      hl, 0
        ld      (dp_bestsz), hl
dp_scan:
        ld      hl, (dp_ptr)
        inc     hl
        inc     hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)                 ; de = extent size
        ld      hl, (dp_bestsz)
        or      a
        sbc     hl, de
        jr      nc, dp_scan_next        ; not larger
        ld      (dp_bestsz), de
        ld      hl, (dp_ptr)
        ld      (dp_best), hl
dp_scan_next:
        ld      hl, (dp_ptr)
        ld      de, 4
        add     hl, de
        ld      (dp_ptr), hl
        ld      a, (dp_left)
        dec     a
        ld      (dp_left), a
        jr      nz, dp_scan
        ld      hl, (dp_bestsz)
        ld      a, h
        or      l
        jp      z, dp_diskfull
        ld      de, (wr_units)
        or      a
        sbc     hl, de
        jr      nc, dp_carve             ; whole request fits
        add     hl, de                  ; reserve the largest
        ld      (wr_units), hl
        ld      (wr_resv), hl
dp_carve:
        ld      hl, (dp_best)
        ld      (dp_ptr), hl
        ld      de, IDXBUF + 8
        or      a
        sbc     hl, de
        srl     h
        rr      l
        srl     h
        rr      l                       ; best index
        ld      a, (IDXBUF + 4)
        sub     l                       ; extents from best on
        ld      (dp_left), a
dp_found:
        ld      hl, (dp_ptr)
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      (wr_start), de
        inc     hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      hl, (wr_units)
        or      a
        sbc     hl, de
        jr      z, dp_remove
        ld      hl, (dp_ptr)
        ld      de, (wr_start)
        push    hl
        ld      hl, (wr_units)
        add     hl, de
        ex      de, hl
        pop     hl
        ld      (hl), e
        inc     hl
        ld      (hl), d
        inc     hl
        push    hl
        inc     hl
        ld      d, (hl)
        dec     hl
        ld      e, (hl)
        ex      de, hl
        ld      de, (wr_units)
        or      a
        sbc     hl, de
        ex      de, hl
        pop     hl
        ld      (hl), e
        inc     hl
        ld      (hl), d
        jr      dp_idxsave
dp_remove:
        ld      hl, (dp_ptr)
        ld      a, (dp_left)
        ld      b, a
        call    ffe_remove
dp_idxsave:
        call    idx_save
        jr      c, dp_ioerr
dp_ok:
        ld      a, 1
        ld      (wr_active), a
        or      a
        ret
dp_notosd:
        ld      a, 1
        scf
        ret
dp_damaged:
        ld      a, 2
        scf
        ret
dp_dirfull:
        ld      a, 3
        scf
        ret
dp_diskfull:
        ld      a, 4
        scf
        ret
dp_ioerr:
        ld      a, 5
        scf
        ret

dst_abort:
        ld      a, (wr_active)
        or      a
        ret     z
        xor     a
        ld      (wr_active), a
        ld      hl, (wr_desc)
        inc     hl
        ld      a, (hl)                 ; FS2?
        or      a
        jp      nz, dp_abort_v1
        ld      a, (dst_mode)
        cp      1
        ret     nz
        ld      hl, (wr_resv)
        ld      a, h
        or      l
        ret     z
        ld      hl, (wr_desc)
        ld      a, (hl)
        ld      (fs_drv), a
        call    fs_begin
        ret     c
        ld      de, (wr_resv)
        ld      hl, (wr_start)
        call    fs_free_extent
        jp      flush_fd

dst_commit:
        ld      hl, (wr_desc)
        inc     hl
        ld      a, (hl)                 ; FS2?
        or      a
        jp      nz, dp_commit_v1
        ld      hl, (wr_desc)
        ld      a, (hl)
        ld      (fs_drv), a
        call    fs_begin
        jp      c, dc_err
        ld      hl, (wr_desc)
        ld      de, 14
        add     hl, de
        ld      de, NAMEBUF
        ld      bc, 10
        ldir
        call    find_entry
        jp      nc, dc_slot
        call    find_free
        jp      c, dc_err
dc_slot:
        ld      (dp_ptr), hl
        ex      de, hl
        ld      hl, (wr_desc)
        push    de
        ld      de, 14
        add     hl, de
        pop     de
        ld      bc, 10
        ldir
        ld      hl, (dp_ptr)
        ld      de, 10
        add     hl, de
        ld      de, (wr_start)
        ld      (hl), e
        inc     hl
        ld      (hl), d
        inc     hl
        ld      de, (wr_size)
        ld      (hl), e
        inc     hl
        ld      (hl), d
        inc     hl
        ld      de, (wr_load)
        ld      (hl), e
        inc     hl
        ld      (hl), d
        call    dir_save_n
        jp      c, dc_err
        xor     a
        ld      (wr_active), a
        ld      a, (dst_mode)
        cp      1
        jp      z, dc_fs1
        ld      hl, (wr_units)
        ld      a, h
        or      l
        jp      z, dc_done
        call    dir_load0
        jp      c, dc_err
        ld      hl, (wr_start)
        ld      de, (wr_units)
        add     hl, de
        ld      (DIRBUF + 6), hl
        xor     a
        ld      (dirblk), a
        call    dir_save_n
        jp      c, dc_err
        jr      dc_done
dc_fs1:
        ld      hl, (wr_resv)           ; return unused tail
        ld      de, (wr_units)
        or      a
        sbc     hl, de
        jp      z, dc_old
        jp      c, dc_old
        ex      de, hl                  ; de = tail units
        ld      hl, (wr_start)
        push    de
        ld      de, (wr_units)
        add     hl, de
        pop     de
        call    fs_free_extent
dc_old:
        ld      a, (wr_old_exists)
        or      a
        jp      z, dc_done
        ld      hl, (wr_old_size)
        ld      a, h
        or      l
        jp      z, dc_done
        call    units_of
        ex      de, hl
        ld      hl, (wr_old_start)
        call    fs_free_extent
dc_done:
        call    flush_fd
        or      a
        ret
dc_err:
        ld      a, 5
        scf
        ret

; --- FS2 destination (FS2 ALLOC/COMMIT) ---
; Exact-size ALLOC with no-reuse: the old entry
; and data stay readable until COMMIT.  Between
; ALLOC and COMMIT no other FS2 service runs and
; the PB is untouched (only size/load are set at
; COMMIT, the COPY pattern).
dp_prepare_v1:
        ld      a, 3
        ld      (dst_mode), a
        call    f2_pb_clear
        ld      hl, (wr_desc)
        ld      a, (hl)
        ld      (F2PB + F2_DRV), a
        ld      (t_drv), a
        ld      de, 14
        add     hl, de
        ld      de, F2PB + F2_NAME
        ld      bc, 16
        ldir
        ld      hl, (wr_desc)
        ld      de, 10
        add     hl, de
        ld      de, F2PB + F2_DIR
        ld      bc, 4
        ldir
        ld      hl, (wr_size)
        ld      (F2PB + F2_SIZE), hl
        ld      hl, 0
        ld      (F2PB + F2_SIZE + 2), hl
        ld      hl, (wr_load)
        ld      (F2PB + F2_LOAD), hl
        ld      a, 3                    ; no-reuse + reserve-max
        ld      hl, (wr_size)
        ld      a, h
        or      l
        ld      a, 3
        jr      nz, dp_alloc
        ld      a, 1                    ; empty: exact only
dp_alloc:
        ld      (F2PB + F2_FLAG), a
        rst     008h
        db      054h                    ; FS2_ALLOC
        jp      c, dp_diskfull
        ld      hl, (F2PB + F2_START)
        ld      (wr_start), hl
        ld      hl, (F2PB + F2_SIZE + 1) ; reserved sectors
        ld      (wr_resv), hl
        ld      (wr_units), hl
        ld      hl, F2PB                ; save PB: input
        ld      de, pb_save             ; resolves/reads run
        ld      bc, 44                  ; between ALLOC and
        ldir                            ; COMMIT (B43)
        ld      a, 1
        ld      (wr_active), a
        or      a
        ret
dp_commit_v1:
        ld      hl, pb_save
        ld      de, F2PB
        ld      bc, 44
        ldir
        ld      hl, (wr_size)
        ld      (F2PB + F2_SIZE), hl
        ld      hl, 0
        ld      (F2PB + F2_SIZE + 2), hl
        ld      hl, (wr_load)
        ld      (F2PB + F2_LOAD), hl
        rst     008h
        db      055h                    ; FS2_COMMIT
        jp      c, dc_err
        xor     a
        ld      (wr_active), a
        or      a
        ret
dp_abort_v1:
        ; reclaim the reservation by recomputing
        ; the free index (ABUF is the 1KB+ work
        ; buffer; the inputs are spent by now)
        call    f2_pb_clear
        ld      hl, (wr_desc)
        ld      a, (hl)
        ld      (F2PB + F2_DRV), a
        ld      hl, ABUF
        ld      (F2PB + F2_PTR), hl
        rst     008h
        db      05eh                    ; FS2_REBUILD
        ret

; ---------------------------------------------------------------
; operand paths (FS2 hierarchy + drive prefix)
; ---------------------------------------------------------------
; opp_resolve: HL = path text, A = default drive,
; DE = descriptor (32 bytes):
;   +0 drive, +1 FS2 flag, +2 exists, +3 fs_mode
;   (0/1/2 FS0, 3 FS2), +4 start, +6 size,
;   +8 load, +10 parent directory LE32 (FS2),
;   +14 name16 (space padded; the first 10 bytes
;   are the FS0 name10), +30 big flag (start or
;   size past 16 bits), +31 attr (FS2).
; A FD0:/RD0: prefix selects the drive; a bare or
; relative path resolves in that drive's cwd on a
; FS2 volume (f2_path) and as a root name on a
; FS0 / legacy volume.  Carry set on error with
; A = 1 no TOSD, 2 bad name/path, 3 directory,
; 6 path on a FS0 volume, 7 disk/corrupt.
; An absent file is NOT an error: exists = 0 and
; the parent/name fields name the would-be entry,
; so the same descriptor serves readers and the
; writer.  On FS0 the fs1prog state for the
; operand drive is left established.
opp_resolve:
        ld      (opp_text), hl
        ld      (opp_desc), de
        ld      (opp_def), a
        ; zero the descriptor, space-pad the name
        ex      de, hl
        ld      b, 32
        xor     a
opp_z:
        ld      (hl), a
        inc     hl
        djnz    opp_z
        ld      hl, (opp_desc)
        ld      de, 14
        add     hl, de
        ld      b, 16
        ld      a, ' '
opp_sp:
        ld      (hl), a
        inc     hl
        djnz    opp_sp
        ld      hl, (opp_text)
        ld      a, (hl)
        or      a
        jp      z, opp_bad
        call    opp_prefix              ; a = drive / carry
        jp      c, opp_bad              ; unsupported device
        ld      hl, (opp_desc)
        ld      (hl), a                 ; +0 drive
        call    f2_is_ver1              ; a = drive
        jp      nc, opp_v1
        ; --- FS0 / legacy: root name only ---
        ld      hl, (opp_text)
        ld      a, (opp_pfx)
        or      a
        jr      z, opp_v0_root
        ld      de, 4                   ; skip "FD0:"/"RD0:"
        add     hl, de
opp_v0_root:
        ld      a, (hl)                 ; one leading slash
        cp      '/'                     ; is the FS0 root
        jr      nz, opp_v0_scan
opp_v0_skip:
        inc     hl
opp_v0_scan:
        ld      (opp_name), hl
opp_v0_lp:
        ld      a, (hl)
        or      a
        jr      z, opp_v0_go
        cp      ' '
        jr      z, opp_v0_go
        cp      09h
        jr      z, opp_v0_go
        cp      '/'
        jp      z, opp_notv1
        cp      05ch
        jp      z, opp_notv1
        inc     hl
        jr      opp_v0_lp
opp_v0_go:
        ld      hl, (opp_desc)
        ld      a, (hl)
        ld      (fs_drv), a
        call    fs_begin
        jp      c, opp_notosd
        ld      hl, (opp_desc)
        ld      de, 3
        add     hl, de
        ld      a, (fs_mode)
        ld      (hl), a                 ; +3 mode
        ld      hl, (opp_name)
        call    parse_name              ; -> NAMEBUF
        jp      c, opp_bad
        ld      hl, NAMEBUF
        ld      de, (opp_desc)
        ld      bc, 14
        ex      de, hl
        add     hl, bc
        ex      de, hl                  ; de = desc + 14
        ld      bc, 10
        ldir
        call    find_entry
        jr      c, opp_v0_absent
        ; exists: entry at HL (in DIRBUF)
        push    hl
        ld      hl, (opp_desc)
        inc     hl
        inc     hl
        ld      a, 1
        ld      (hl), a                 ; +2 exists
        pop     hl
        ld      de, 10
        add     hl, de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        push    hl
        ld      hl, (opp_desc)
        ld      bc, 4
        add     hl, bc
        ld      (hl), e
        inc     hl
        ld      (hl), d                 ; +4 start
        pop     hl
        inc     hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        push    hl
        ld      hl, (opp_desc)
        ld      bc, 6
        add     hl, bc
        ld      (hl), e
        inc     hl
        ld      (hl), d                 ; +6 size
        pop     hl
        inc     hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      hl, (opp_desc)
        ld      bc, 8
        add     hl, bc
        ld      (hl), e
        inc     hl
        ld      (hl), d                 ; +8 load
opp_v0_absent:
        or      a                       ; absent is not an
        ret                             ; error (exists = 0)
opp_v1:
        ld      hl, (opp_desc)
        inc     hl
        ld      a, 1
        ld      (hl), a                 ; +1 FS2
        inc     hl
        inc     hl
        ld      a, 3
        ld      (hl), a                 ; +3 mode = FS2
        ; pre-validate components: FS2_PATH reports
        ; a malformed component with the same A = 0
        ; as an absent file, so length/character
        ; errors must be caught here, not read as
        ; "absent, ready to create"
        ld      hl, (opp_text)
        ld      a, (opp_pfx)
        or      a
        jr      z, opp_v1_val
        ld      de, 4
        add     hl, de
opp_v1_val:
        ld      c, 0                    ; component length
opp_v1_vlp:
        ld      a, (hl)
        or      a
        jr      z, opp_v1_go
        cp      '/'
        jr      z, opp_v1_sep
        cp      05ch                    ; backslash (D5)
        jp      z, opp_bad
        cp      ':'
        jp      z, opp_bad
        cp      021h
        jp      c, opp_bad
        cp      07fh
        jp      z, opp_bad
        inc     c
        ld      a, c
        cp      17
        jp      nc, opp_bad             ; component > 16
        inc     hl
        jr      opp_v1_vlp
opp_v1_sep:
        ld      c, 0
        inc     hl
        jr      opp_v1_vlp
opp_v1_go:
        ld      hl, (opp_desc)
        ld      a, (hl)                 ; drive
        ld      hl, (opp_text)
        call    f2_path
        jr      nc, opp_v1_have
        or      a
        jr      z, opp_v1_absent
        cp      5                       ; exists + slash
        jp      z, opp_isdir
        jp      opp_ioerr               ; corrupt / no dir
opp_v1_absent:
        ld      a, (F2PB + F2_FLAG)
        and     4                       ; trailing slash
        jp      nz, opp_isdir
        ; absent: parent/name still valid
        call    opp_v1_fill
        or      a
        ret
opp_v1_have:
        ld      a, (F2PB + F2_FLAG)
        and     6                       ; directory / slash
        jp      nz, opp_isdir
        call    opp_v1_fill
        ld      hl, (opp_desc)
        inc     hl
        inc     hl
        ld      a, 1
        ld      (hl), a                 ; +2 exists
        ld      hl, (F2PB + F2_START)
        ex      de, hl
        ld      hl, (opp_desc)
        ld      bc, 4
        add     hl, bc
        ld      (hl), e
        inc     hl
        ld      (hl), d                 ; +4 start
        ld      hl, (F2PB + F2_SIZE)
        ex      de, hl
        ld      hl, (opp_desc)
        ld      bc, 6
        add     hl, bc
        ld      (hl), e
        inc     hl
        ld      (hl), d                 ; +6 size
        ld      hl, (F2PB + F2_LOAD)
        ex      de, hl
        ld      hl, (opp_desc)
        ld      bc, 8
        add     hl, bc
        ld      (hl), e
        inc     hl
        ld      (hl), d                 ; +8 load
        ; big flag: start/size high halves
        ld      a, (F2PB + F2_START + 2)
        ld      hl, F2PB + F2_START + 3
        or      (hl)
        ld      hl, F2PB + F2_SIZE + 2
        or      (hl)
        inc     hl
        or      (hl)
        jr      z, opp_v1_attr
        ld      hl, (opp_desc)
        ld      de, 30
        add     hl, de
        ld      a, 1
        ld      (hl), a                 ; +30 big
opp_v1_attr:
        ld      a, (F2PB + F2_ATTR)
        ld      hl, (opp_desc)
        ld      de, 31
        add     hl, de
        ld      (hl), a                 ; +31 attr
        or      a
        ret
; opp_v1_fill: PB drive/parent/name -> descriptor
opp_v1_fill:
        ld      a, (F2PB + F2_DRV)
        ld      hl, (opp_desc)
        ld      (hl), a
        ld      hl, F2PB + F2_NAME
        ld      de, (opp_desc)
        ld      bc, 14
        ex      de, hl
        add     hl, bc
        ex      de, hl
        ld      bc, 16
        ldir
        ld      hl, F2PB + F2_DIR
        ld      de, (opp_desc)
        ld      bc, 10
        ex      de, hl
        add     hl, bc
        ex      de, hl
        ld      bc, 4
        ldir
        ret
opp_bad:
        ld      a, 2
        scf
        ret
opp_notosd:
        ld      a, 1
        scf
        ret
opp_isdir:
        ld      a, 3
        scf
        ret
opp_notv1:
        ld      a, 6
        scf
        ret
opp_ioerr:
        ld      a, 7
        scf
        ret
; opp_prefix: (opp_text) -> A = drive, (opp_pfx) =
; 1 when a FD0:/RD0:/HD0: prefix is present.  Carry =
; an unsupported XXn: device prefix (FD1:/HD1:
; and friends are grammar-reserved, spec 3.7.2).
opp_prefix:
        xor     a
        ld      (opp_pfx), a
        ld      hl, (opp_text)
        ld      a, (hl)
        call    upcase
        cp      'F'
        jr      z, opp_p_fd
        cp      'H'
        jr      z, opp_p_hd
        cp      'L'
        jr      z, opp_p_lo
        cp      'R'
        jr      z, opp_p_rd
        jr      opp_p_chk
opp_p_fd:
        inc     hl
        ld      a, (hl)
        call    upcase
        cp      'D'
        jr      nz, opp_p_chk
        inc     hl
        ld      a, (hl)
        cp      '0'
        jr      nz, opp_p_chk
        inc     hl
        ld      a, (hl)
        cp      ':'
        jr      nz, opp_p_chk
        ld      a, 1
        ld      (opp_pfx), a
        xor     a                       ; FD = drive 0
        ret
opp_p_lo:
        ld      c, 'O'
        ld      b, 4
        jr      opp_p_hl
opp_p_hd:
        ld      c, 'D'
        ld      b, 3
opp_p_hl:
        inc     hl
        ld      a, (hl)
        call    upcase
        cp      c
        jr      nz, opp_p_chk
        inc     hl
        ld      a, (hl)
        cp      '0'
        jr      nz, opp_p_chk
        inc     hl
        ld      a, (hl)
        cp      ':'
        jr      nz, opp_p_chk
        ld      a, 1
        ld      (opp_pfx), a
        ld      a, b                    ; HD0: 3 / LO0: 4
        ret
opp_p_rd:
        inc     hl
        ld      a, (hl)
        call    upcase
        cp      'D'
        jr      nz, opp_p_chk
        inc     hl
        ld      a, (hl)
        cp      '0'
        jr      z, opp_p_r0
        cp      '1'
        jr      nz, opp_p_chk
        ld      c, 2                     ; RD1: = drive 2
        jr      opp_p_rset
opp_p_r0:
        ld      c, 1                     ; RD0: = drive 1
opp_p_rset:
        inc     hl
        ld      a, (hl)
        cp      ':'
        jr      nz, opp_p_chk
        ld      a, 1
        ld      (opp_pfx), a
        ld      a, c
        ret
opp_p_chk:
        ; XXn: shape = unsupported device
        ld      hl, (opp_text)
        ld      a, (hl)
        call    opp_isalpha
        jr      c, opp_p_def
        inc     hl
        ld      a, (hl)
        call    opp_isalpha
        jr      c, opp_p_def
        inc     hl
        ld      a, (hl)
        cp      '0'
        jr      c, opp_p_def
        cp      '9' + 1
        jr      nc, opp_p_def
        inc     hl
        ld      a, (hl)
        cp      ':'
        jr      nz, opp_p_def
        scf
        ret
opp_p_def:
        ld      a, (opp_def)
        or      a
        ret
opp_isalpha:                            ; carry = not A-Z/a-z
        call    upcase
        cp      'A'
        ret     c
        cp      'Z' + 1
        ccf
        ret
; opp_copy_text: HL = text, DE = 64-byte buffer.
; Copies one token (space/tab/NUL ends it, the
; parse_name token rule).  Carry = empty / over
; 63 characters.
opp_copy_text:
        ld      b, 63
        ld      c, 0
opp_ct_lp:
        ld      a, (hl)
        or      a
        jr      z, opp_ct_end
        cp      ' '
        jr      z, opp_ct_end
        cp      09h
        jr      z, opp_ct_end
        ld      (de), a
        inc     hl
        inc     de
        inc     c
        djnz    opp_ct_lp
        ld      a, (hl)                 ; 64th char?
        or      a
        jr      z, opp_ct_end
        cp      ' '
        jr      z, opp_ct_end
        cp      09h
        jr      nz, opp_ct_bad
opp_ct_end:
        xor     a
        ld      (de), a
        ld      a, c
        or      a
        jr      z, opp_ct_bad
        or      a
        ret
opp_ct_bad:
        scf
        ret
; opp_name10_ok: HL = descriptor -> carry when the
; basename does not fit the 10-char internal name
; (archive member names and the like).
opp_name10_ok:
        ld      de, 14 + 10
        add     hl, de
        ld      b, 6
opp_n10_lp:
        ld      a, (hl)
        cp      ' '
        jr      nz, opp_n10_bad
        inc     hl
        djnz    opp_n10_lp
        or      a
        ret
opp_n10_bad:
        scf
        ret
opp_text:       dw      0
opp_desc:       dw      0
opp_name:       dw      0
opp_def:        db      0
opp_pfx:        db      0

; ---------------------------------------------------------------
; line indexing
; ---------------------------------------------------------------
; index_lines: (ix_buf), (ix_size), (ix_tab) ->
; (ix_n) lines, (ix_noeol). Table entry = offset,
; length (LF and a preceding CR excluded). carry
; = more than MAXLINES lines.
index_lines:
        ld      hl, 0
        ld      (ix_pos), hl
        ld      (ix_n), hl
        xor     a
        ld      (ix_noeol), a
ix_lp:
        ld      hl, (ix_pos)
        ld      de, (ix_size)
        or      a
        sbc     hl, de
        jr      nc, ix_done             ; pos >= size
        ld      hl, (ix_n)
        ld      de, MAXLINES
        or      a
        sbc     hl, de
        jr      nc, ix_toomany
        ld      hl, (ix_pos)
        ld      (ix_start), hl
ix_scan:
        ld      hl, (ix_pos)
        ld      de, (ix_size)
        or      a
        sbc     hl, de
        jr      nc, ix_eol_eof
        ld      hl, (ix_buf)
        ld      de, (ix_pos)
        add     hl, de
        ld      a, (hl)
        ld      hl, (ix_pos)
        inc     hl
        ld      (ix_pos), hl
        cp      0ah
        jr      nz, ix_scan
        ; LF found: length excludes LF and CR before it
        ld      hl, (ix_pos)
        dec     hl
        ld      de, (ix_start)
        or      a
        sbc     hl, de                  ; hl = raw length
        ld      (ix_len), hl
        call    ix_strip_cr
        jr      ix_store
ix_eol_eof:
        ld      a, 1
        ld      (ix_noeol), a
        ld      hl, (ix_pos)
        ld      de, (ix_start)
        or      a
        sbc     hl, de
        ld      (ix_len), hl
ix_store:
        ; tab[n] = start, len
        ld      hl, (ix_n)
        add     hl, hl
        add     hl, hl
        ld      de, (ix_tab)
        add     hl, de                  ; hl -> entry
        ld      de, (ix_start)
        ld      (hl), e
        inc     hl
        ld      (hl), d
        inc     hl
        ld      de, (ix_len)
        ld      (hl), e
        inc     hl
        ld      (hl), d
        ld      hl, (ix_n)
        inc     hl
        ld      (ix_n), hl
        jp      ix_lp
ix_done:
        or      a
        ret
ix_toomany:
        scf
        ret
; ix_strip_cr: if the line at (ix_start) with raw
; length (ix_len) ends in CR, shorten by one.
ix_strip_cr:
        ld      hl, (ix_len)
        ld      a, h
        or      l
        ret     z
        ld      hl, (ix_buf)
        ld      de, (ix_start)
        add     hl, de
        ld      de, (ix_len)
        add     hl, de
        dec     hl
        ld      a, (hl)
        cp      0dh
        ret     nz
        ld      hl, (ix_len)
        dec     hl
        ld      (ix_len), hl
        ret

; get_line: (gl_tab), (gl_buf), (gl_idx) ->
; (gl_ptr), (gl_len)
get_line:
        ld      hl, (gl_idx)
        add     hl, hl
        add     hl, hl
        ld      de, (gl_tab)
        add     hl, de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        inc     hl
        push    de                      ; offset
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      (gl_len), de
        pop     de
        ld      hl, (gl_buf)
        add     hl, de
        ld      (gl_ptr), hl
        ret

; line_eq: A line (le_ai) vs B line (le_bj).
; Z set = equal content.
line_eq:
        ld      hl, ATAB
        ld      (gl_tab), hl
        ld      hl, ABUF
        ld      (gl_buf), hl
        ld      hl, (le_ai)
        ld      (gl_idx), hl
        call    get_line
        ld      hl, (gl_ptr)
        ld      (le_aptr), hl
        ld      hl, (gl_len)
        ld      (le_alen), hl
        ld      hl, BTAB
        ld      (gl_tab), hl
        ld      hl, BBUF
        ld      (gl_buf), hl
        ld      hl, (le_bj)
        ld      (gl_idx), hl
        call    get_line
        ld      hl, (le_alen)
        ld      de, (gl_len)
        or      a
        sbc     hl, de
        ret     nz
        ld      hl, (le_alen)
        ld      a, h
        or      l
        ret     z                       ; both empty
        ld      bc, (le_alen)
        ld      hl, (le_aptr)
        ld      de, (gl_ptr)
le_cmp:
        ld      a, (de)
        cp      (hl)
        ret     nz
        inc     hl
        inc     de
        dec     bc
        ld      a, b
        or      c
        jr      nz, le_cmp
        xor     a                       ; Z: equal
        ret

; ---------------------------------------------------------------
; output sink: screen, or a reserved extent written
; sector by sector through the OUTSTG staging sector
; (B43 streaming output; the old OUTBUF accumulation
; capped the result at the input cap and overwrote
; the EPOOL seat). out_open reserves OUTMAX bytes
; (FS2 reserve-max, FS0 append space, FS1 largest
; free extent, each capped by what is there) before
; anything is emitted; out_close commits the actual
; size and returns the unused tail; out_abort frees
; the reservation, so a failed patch writes nothing
; visible and the old file stays intact.
; ---------------------------------------------------------------
out_init_screen:
        xor     a
        ld      (out_mode), a
        ld      (out_err), a
        ret
; out_open: (wr_path) / (wr_desc) / (wr_load) preset
; by the caller, as write_file. carry + A = write
; error code on failure.
out_resolve:
        ld      hl, (wr_path)
        ld      a, h
        or      l
        ret     z
        ld      a, (dp_drv)
        ld      de, desc_out
        call    opp_resolve
        jp      c, wf_reserr            ; shared mapping
        ld      hl, desc_out
        ld      (wr_desc), hl
        or      a
        ret
out_prepare:
        ld      hl, OUTMAX
        ld      (wr_size), hl
        call    dst_prepare
        ret     c
        ld      a, 1
        ld      (out_mode), a
        xor     a
        ld      (out_err), a
        ld      (out_pos), a
        ld      hl, 0
        ld      (out_total), hl
        ld      (out_unit), hl
        ret
out_resolve_or_die:
        call    out_resolve
        ret     nc
        jp      wod_report
out_prepare_or_die:
        call    out_prepare
        ret     nc
        jp      wod_report
; out_close: flush the partial sector, commit the
; actual size. carry + A = 5 on I/O / commit error.
out_close:
        ld      a, (out_pos)
        or      a
        jr      z, oc_commit
        call    out_flush
        ret     c
oc_commit:
        ld      hl, (out_total)
        ld      (wr_size), hl
        call    units_of
        ld      (wr_units), hl          ; actual units
        jp      dst_commit
; out_close_or_die / out_abort
out_close_or_die:
        call    out_close
        ret     nc
        jp      wod_report
out_abort:
        xor     a
        ld      (out_mode), a
        jp      dst_abort
; out_flush: write the staging sector (zero-padded
; past out_pos) to wr_start + out_unit.
out_flush:
        ld      hl, OUTSTG
        ld      a, (out_pos)
        ld      e, a
        ld      d, 0
        add     hl, de
        ld      a, 0
        ld      b, a
        ld      a, (out_pos)
        ld      c, a
        xor     a
        sub     c                       ; 256 - pos (0 if full)
        jr      z, of_write
        ld      b, a
of_pad:
        ld      (hl), 0
        inc     hl
        djnz    of_pad
of_write:
        ld      hl, (out_unit)
        ld      de, (wr_resv)
        or      a
        sbc     hl, de
        jr      nc, of_full             ; past reservation
        ld      hl, (wr_start)
        ld      de, (out_unit)
        add     hl, de
        ex      de, hl                  ; de = record
        ld      hl, OUTSTG
        ld      a, (t_drv)
        call    sec_write
        jr      c, of_io
        ld      hl, (out_unit)
        inc     hl
        ld      (out_unit), hl
        xor     a
        ld      (out_pos), a
        ret
of_full:
        ld      a, 1
        ld      (out_err), a
        ld      a, 5
        scf
        ret
of_io:
        ld      a, 1
        ld      (out_err), a
        ld      a, 5
        scf
        ret
; out_unemit_lf: the "\ No newline" marker: drop a
; trailing LF from the output if one is there.
out_unemit_lf:
        ld      hl, (out_total)
        ld      a, h
        or      l
        ret     z
        ld      a, (out_pos)
        or      a
        jr      nz, ou_stg
        ; staging just flushed: read the sector back
        ld      hl, (out_unit)
        dec     hl
        ld      (out_unit), hl
        ld      de, (wr_start)
        add     hl, de
        ex      de, hl
        ld      hl, OUTSTG
        ld      a, (t_drv)
        call    sec_read
        ret     c
        ld      a, (OUTSTG + 255)
        cp      0ah
        jr      nz, ou_keep256
        ld      a, 255
        ld      (out_pos), a
        jr      ou_dec
ou_keep256:
        xor     a
        ld      (out_pos), a             ; still full: the
        ld      hl, (out_unit)          ; next flush rewrites
        inc     hl                      ; this same sector
        ld      (out_unit), hl
        ret
ou_stg:
        ld      hl, OUTSTG - 1
        ld      a, (out_pos)
        ld      e, a
        ld      d, 0
        add     hl, de                  ; last byte
        ld      a, (hl)
        cp      0ah
        ret     nz
        ld      hl, out_pos
        dec     (hl)
ou_dec:
        ld      hl, (out_total)
        dec     hl
        ld      (out_total), hl
        ret
; emit_byte: A
emit_byte:
        push    bc
        push    de
        push    hl
        ld      b, a
        ld      a, (out_mode)
        or      a
        jr      z, eb_screen
        ld      a, (out_err)
        or      a
        jr      nz, eb_done
        ld      hl, OUTSTG
        ld      a, (out_pos)
        ld      e, a
        ld      d, 0
        add     hl, de
        ld      (hl), b
        ld      hl, out_pos
        inc     (hl)
        ld      hl, (out_total)
        inc     hl
        ld      (out_total), hl
        ld      a, (out_pos)
        or      a
        jr      nz, eb_done             ; not full yet
        call    out_flush               ; pos wrapped: full
        jr      eb_done
eb_screen:
        ld      a, b
        cp      0ah
        jr      z, eb_lf
        call    C_CONOUT
        jr      eb_done
eb_lf:
        call    C_CRLF
eb_done:
        pop     hl
        pop     de
        pop     bc
        ret
; emit_str: HL = NUL-terminated
emit_str:
        ld      a, (hl)
        or      a
        ret     z
        push    hl
        call    emit_byte
        pop     hl
        inc     hl
        jr      emit_str
; emit_mem: HL = bytes, BC = length
emit_mem:
        ld      a, b
        or      c
        ret     z
        ld      a, (hl)
        push    hl
        push    bc
        call    emit_byte
        pop     bc
        pop     hl
        inc     hl
        dec     bc
        jr      emit_mem
; emit_dec: HL = value, decimal, no leading zeros
emit_dec:
        xor     a
        ld      (pd_started), a
        ld      de, 10000
        call    ed_digit
        ld      de, 1000
        call    ed_digit
        ld      de, 100
        call    ed_digit
        ld      de, 10
        call    ed_digit
        ld      a, l
        add     a, '0'
        jr      emit_byte
ed_digit:
        ld      a, '0' - 1
ed_lp:
        inc     a
        or      a
        sbc     hl, de
        jr      nc, ed_lp
        add     hl, de
        cp      '0'
        jr      nz, ed_go
        push    af
        ld      a, (pd_started)
        or      a
        jr      nz, ed_go0
        pop     af
        ret
ed_go0:
        pop     af
        ld      a, '0'
ed_go:
        push    hl
        ld      b, a
        ld      a, 1
        ld      (pd_started), a
        ld      a, b
        call    emit_byte
        pop     hl
        ret
; emit_name10: HL = 16-byte padded name, trimmed
emit_name10:
        ld      b, 16
en_lp:
        ld      a, (hl)
        cp      ' '
        ret     z
        push    hl
        push    bc
        call    emit_byte
        pop     bc
        pop     hl
        inc     hl
        djnz    en_lp
        ret

; resolve_inputs / open_output / read_inputs:
; resolve both inputs first, then ALLOC the output
; reservation, then read directly: FS services
; between ALLOC and COMMIT would clobber the PB /
; pool-overlapping buffers (B43).
resolve_inputs:
        ld      hl, name_a
        ld      (ld_path), hl
        ld      hl, desc_a
        ld      (ld_desc), hl
        call    resolve_or_die
        ld      hl, (ld_size)
        ld      (size_a), hl
        ld      hl, (ld_load)
        ld      (load_a), hl
        ld      hl, (ld_start)
        ld      (start_a), hl
        ld      hl, (ld_units)
        ld      (units_a), hl
        ld      hl, name_b
        ld      (ld_path), hl
        ld      hl, desc_b
        ld      (ld_desc), hl
        call    resolve_or_die
        ld      hl, (ld_size)
        ld      (size_b), hl
        ld      hl, (ld_start)
        ld      (start_b), hl
        ld      hl, (ld_units)
        ld      (units_b), hl
        ret
open_output:
        ld      a, (dp_outgiven)
        or      a
        jr      z, oo_maybe_inplace
        ld      hl, name_out
        ld      (wr_path), hl
        ld      hl, 0
        ld      (wr_load), hl
        jp      out_resolve_or_die
oo_maybe_inplace:
        IF      DP_MODE = 1
        ld      hl, 0
        ld      (wr_path), hl            ; in place
        ld      hl, desc_a
        ld      (wr_desc), hl
        ld      hl, (load_a)
        ld      (wr_load), hl
        jp      out_resolve_or_die
        ELSE
        ret                             ; screen
        ENDIF
read_inputs:
        ld      hl, name_a
        ld      (ld_path), hl
        ld      a, (desc_a)
        ld      (t_drv), a
        ld      hl, (start_a)
        ld      (ld_start), hl
        ld      hl, (units_a)
        ld      (ld_units), hl
        ld      hl, ABUF
        ld      (ld_buf), hl
        call    read_or_die
        ld      hl, name_b
        ld      (ld_path), hl
        ld      a, (desc_b)
        ld      (t_drv), a
        ld      hl, (start_b)
        ld      (ld_start), hl
        ld      hl, (units_b)
        ld      (ld_units), hl
        ld      hl, BBUF
        ld      (ld_buf), hl
        jp      read_or_die

        IF      DP_MODE = 0
; ---------------------------------------------------------------
; DIFF
; ---------------------------------------------------------------
diff_run:
        call    resolve_inputs
        call    open_output
        call    read_inputs
        ; index A
        ld      hl, ABUF
        ld      (ix_buf), hl
        ld      hl, (size_a)
        ld      (ix_size), hl
        ld      hl, ATAB
        ld      (ix_tab), hl
        call    index_lines
        jp      c, dp_toomany
        ld      hl, (ix_n)
        ld      (na), hl
        ld      a, (ix_noeol)
        ld      (noeol_a), a
        ; index B
        ld      hl, BBUF
        ld      (ix_buf), hl
        ld      hl, (size_b)
        ld      (ix_size), hl
        ld      hl, BTAB
        ld      (ix_tab), hl
        call    index_lines
        jr      c, dp_toomany
        ld      hl, (ix_n)
        ld      (nb), hl
        ld      a, (ix_noeol)
        ld      (noeol_b), a
        call    diff_ops
        ; any change?
        call    ops_has_change
        jr      nz, df_differ
        ; identical
        ld      a, (dp_outgiven)
        or      a
        jr      z, df_same_msg
        call    out_prepare_or_die
        call    out_close_or_die        ; empty patch file
df_same_msg:
        ld      hl, msg_same
        call    prt_verb
        xor     a
        jp      dp_exit
df_differ:
        ld      a, (dp_outgiven)
        or      a
        jr      z, df_screen
        call    out_prepare_or_die
        jr      df_emit
df_screen:
        call    out_init_screen
df_emit:
        call    diff_emit
        ld      a, (out_err)
        or      a
        jr      nz, dp_outfull
        ld      a, (dp_outgiven)
        or      a
        jr      z, df_exit1
        call    out_close_or_die
        ld      hl, msg_differ
        call    prt_verb
df_exit1:
        ld      a, 1
        jp      dp_exit
dp_toomany:
        ld      hl, msg_toomany
        call    C_PRTMSG
        ld      a, 2
        jp      dp_exit
dp_outfull:
        call    out_abort
        ld      hl, msg_outfull
        call    C_PRTMSG
        ld      a, 2
        jp      dp_exit

; diff_ops: build the edit script in OPSBUF,
; (ops_n) bytes of ' ' / '-' / '+'.
diff_ops:
        xor     a
        ld      (ops_n), a
        ld      (ops_n + 1), a
        ; common prefix (df_p)
        ld      hl, 0
        ld      (df_p), hl
df_pre:
        ld      hl, (df_p)
        ld      de, (na)
        or      a
        sbc     hl, de
        jr      nc, df_pre_done
        ld      hl, (df_p)
        ld      de, (nb)
        or      a
        sbc     hl, de
        jr      nc, df_pre_done
        ld      hl, (df_p)
        ld      (le_ai), hl
        ld      (le_bj), hl
        call    line_eq
        jr      nz, df_pre_done
        ld      hl, (df_p)
        inc     hl
        ld      (df_p), hl
        jr      df_pre
df_pre_done:
        ; common suffix (df_s), not overlapping prefix
        ld      hl, 0
        ld      (df_s), hl
df_suf:
        ld      hl, (na)
        ld      de, (df_p)
        or      a
        sbc     hl, de
        ld      de, (df_s)
        or      a
        sbc     hl, de
        jr      z, df_suf_done
        jr      c, df_suf_done
        ld      hl, (nb)
        ld      de, (df_p)
        or      a
        sbc     hl, de
        ld      de, (df_s)
        or      a
        sbc     hl, de
        jr      z, df_suf_done
        jr      c, df_suf_done
        ld      hl, (na)
        dec     hl
        ld      de, (df_s)
        or      a
        sbc     hl, de
        ld      (le_ai), hl
        ld      hl, (nb)
        dec     hl
        ld      de, (df_s)
        or      a
        sbc     hl, de
        ld      (le_bj), hl
        call    line_eq
        jr      nz, df_suf_done
        ld      hl, (df_s)
        inc     hl
        ld      (df_s), hl
        jr      df_suf
df_suf_done:
        ; ma = na - p - s, mb = nb - p - s
        ld      hl, (na)
        ld      de, (df_p)
        or      a
        sbc     hl, de
        ld      de, (df_s)
        or      a
        sbc     hl, de
        ld      (df_ma), hl
        ld      hl, (nb)
        ld      de, (df_p)
        or      a
        sbc     hl, de
        ld      de, (df_s)
        or      a
        sbc     hl, de
        ld      (df_mb), hl
        ; prefix context ops
        ld      hl, (df_p)
        ld      a, ' '
        call    ops_fill
        ; middle
        ld      hl, (df_ma)
        ld      a, h
        or      l
        jr      z, df_mid_add
        ld      hl, (df_mb)
        ld      a, h
        or      l
        jr      z, df_mid_del
        ld      hl, (df_ma)
        ld      de, DPMAX + 1
        or      a
        sbc     hl, de
        jr      nc, df_mid_coarse
        ld      hl, (df_mb)
        ld      de, DPMAX + 1
        or      a
        sbc     hl, de
        jr      nc, df_mid_coarse
        call    diff_dp
        jr      df_suf_ops
df_mid_add:
        ld      hl, (df_mb)
        ld      a, '+'
        call    ops_fill
        jr      df_suf_ops
df_mid_del:
        ld      hl, (df_ma)
        ld      a, '-'
        call    ops_fill
        jr      df_suf_ops
df_mid_coarse:
        ld      hl, (df_ma)
        ld      a, '-'
        call    ops_fill
        ld      hl, (df_mb)
        ld      a, '+'
        call    ops_fill
df_suf_ops:
        ld      hl, (df_s)
        ld      a, ' '
        jr      ops_fill

; ops_fill: append A, HL times
ops_fill:
        ld      (of_cnt), hl
        ld      (of_ch), a
of_lp:
        ld      hl, (of_cnt)
        ld      a, h
        or      l
        ret     z
        dec     hl
        ld      (of_cnt), hl
        ld      a, (of_ch)
        call    ops_put
        jr      of_lp
; ops_put: append A
ops_put:
        ld      hl, OPSBUF
        ld      de, (ops_n)
        add     hl, de
        ld      (hl), a
        ld      hl, (ops_n)
        inc     hl
        ld      (ops_n), hl
        ret
; ops_has_change: Z set = no '-' / '+' in script
ops_has_change:
        ld      hl, (ops_n)
        ld      a, h
        or      l
        ret     z
        ld      bc, (ops_n)
        ld      hl, OPSBUF
ohc_lp:
        ld      a, (hl)
        cp      ' '
        ret     nz
        inc     hl
        dec     bc
        ld      a, b
        or      c
        jr      nz, ohc_lp
        xor     a
        ret

; diff_dp: LCS dynamic program over the middle,
; append its ops. DP table bytes at DPBUF,
; stride = mb + 1.
diff_dp:
        ld      a, (df_mb)
        inc     a
        ld      (dp_stride), a
        ; zero row 0 and column 0
        ld      hl, DPBUF
        ld      a, (dp_stride)
        ld      b, a
        xor     a
dd_zrow:
        ld      (hl), a
        inc     hl
        djnz    dd_zrow
        ld      a, (df_ma)
        ld      b, a
        ld      hl, DPBUF
        ld      de, 0
        ld      a, (dp_stride)
        ld      e, a
dd_zcol:
        add     hl, de
        ld      (hl), 0
        djnz    dd_zcol
        ; i = 1..ma
        ld      a, 1
        ld      (dd_i), a
dd_iloop:
        ld      a, (dd_i)
        ld      hl, df_ma
        cp      (hl)
        jp      z, dd_idone
        jp      nc, dd_idone
dd_idone_chk:
        ld      a, 1
        ld      (dd_j), a
dd_jloop:
        ld      a, (dd_j)
        ld      hl, df_mb
        cp      (hl)
        jr      z, dd_jdone
        jr      nc, dd_jdone
dd_jdone_chk:
        ; A line p+i-1 vs B line p+j-1
        ld      hl, (df_p)
        ld      a, (dd_i)
        dec     a
        ld      e, a
        ld      d, 0
        add     hl, de
        ld      (le_ai), hl
        ld      hl, (df_p)
        ld      a, (dd_j)
        dec     a
        ld      e, a
        ld      d, 0
        add     hl, de
        ld      (le_bj), hl
        call    line_eq
        jr      nz, dd_neq
        ; dp[i][j] = dp[i-1][j-1] + 1
        ld      a, (dd_i)
        dec     a
        ld      b, a
        ld      a, (dd_j)
        dec     a
        ld      c, a
        call    dp_get
        inc     a
        jr      dd_store
dd_neq:
        ; max(dp[i-1][j], dp[i][j-1])
        ld      a, (dd_i)
        dec     a
        ld      b, a
        ld      a, (dd_j)
        ld      c, a
        call    dp_get
        ld      (dd_tmp), a
        ld      a, (dd_i)
        ld      b, a
        ld      a, (dd_j)
        dec     a
        ld      c, a
        call    dp_get
        ld      hl, dd_tmp
        cp      (hl)
        jr      nc, dd_store            ; a >= tmp: keep a
        ld      a, (hl)
dd_store:
        ld      (dd_tmp), a
        ld      a, (dd_i)
        ld      b, a
        ld      a, (dd_j)
        ld      c, a
        call    dp_addr
        ld      a, (dd_tmp)
        ld      (hl), a
        ld      hl, dd_j
        inc     (hl)
        jr      dd_jloop
dd_jdone:
        ld      a, (dd_j)
        ld      hl, df_mb
        cp      (hl)
        jr      z, dd_jdone_chk          ; j == mb: do it
        ld      hl, dd_i
        inc     (hl)
        jp      dd_iloop
dd_idone:
        ld      a, (dd_i)
        ld      hl, df_ma
        cp      (hl)
        jp      z, dd_idone_chk          ; i == ma: do it
        ; backtrack from (ma, mb) into SECBUF reversed
        ld      a, (df_ma)
        ld      (dd_i), a
        ld      a, (df_mb)
        ld      (dd_j), a
        ld      hl, SECBUF
        ld      (dd_rev), hl
dd_bt:
        ld      a, (dd_i)
        or      a
        jr      z, dd_bt_adds
        ld      a, (dd_j)
        or      a
        jr      z, dd_bt_dels
        ld      hl, (df_p)
        ld      a, (dd_i)
        dec     a
        ld      e, a
        ld      d, 0
        add     hl, de
        ld      (le_ai), hl
        ld      hl, (df_p)
        ld      a, (dd_j)
        dec     a
        ld      e, a
        ld      d, 0
        add     hl, de
        ld      (le_bj), hl
        call    line_eq
        jr      nz, dd_bt_neq
        ld      a, ' '
        call    dd_rev_put
        ld      hl, dd_i
        dec     (hl)
        ld      hl, dd_j
        dec     (hl)
        jr      dd_bt
dd_bt_neq:
        ; if dp[i-1][j] >= dp[i][j-1]: delete else add
        ld      a, (dd_i)
        dec     a
        ld      b, a
        ld      a, (dd_j)
        ld      c, a
        call    dp_get
        ld      (dd_tmp), a
        ld      a, (dd_i)
        ld      b, a
        ld      a, (dd_j)
        dec     a
        ld      c, a
        call    dp_get
        ld      hl, dd_tmp
        cp      (hl)
        jr      c, dd_bt_del            ; dp[i][j-1] < dp[i-1][j]
        ; tie: add first in backtrack, so the script
        ; reads delete-then-add like GNU diff
        ld      a, '+'
        call    dd_rev_put
        ld      hl, dd_j
        dec     (hl)
        jr      dd_bt
dd_bt_del:
        ld      a, '-'
        call    dd_rev_put
        ld      hl, dd_i
        dec     (hl)
        jr      dd_bt
dd_bt_adds:
        ld      a, (dd_j)
        or      a
        jr      z, dd_bt_done
        ld      a, '+'
        call    dd_rev_put
        ld      hl, dd_j
        dec     (hl)
        jr      dd_bt_adds
dd_bt_dels:
        ld      a, (dd_i)
        or      a
        jr      z, dd_bt_done
        ld      a, '-'
        call    dd_rev_put
        ld      hl, dd_i
        dec     (hl)
        jr      dd_bt_dels
dd_bt_done:
        ; append SECBUF reversed into the script
dd_app:
        ld      hl, (dd_rev)
        ld      de, SECBUF
        or      a
        sbc     hl, de
        ret     z
        ld      hl, (dd_rev)
        dec     hl
        ld      (dd_rev), hl
        ld      a, (hl)
        call    ops_put
        jr      dd_app
dd_rev_put:
        ld      hl, (dd_rev)
        ld      (hl), a
        inc     hl
        ld      (dd_rev), hl
        ret
; dp_addr: B = i, C = j -> HL = &dp[i][j]
dp_addr:
        ld      hl, DPBUF
        ld      a, b
        or      a
        jr      z, da_col
        ld      de, 0
        ld      a, (dp_stride)
        ld      e, a
da_row:
        add     hl, de
        djnz    da_row
da_col:
        ld      e, c
        ld      d, 0
        add     hl, de
        ret
; dp_get: B = i, C = j -> A = dp[i][j]
dp_get:
        call    dp_addr
        ld      a, (hl)
        ret

; diff_emit: headers + hunks to the sink
diff_emit:
        ld      hl, msg_hdr_old
        call    emit_str
        ld      hl, desc_a + 14
        call    emit_name10
        ld      a, 0ah
        call    emit_byte
        ld      hl, msg_hdr_new
        call    emit_str
        ld      hl, desc_b + 14
        call    emit_name10
        ld      a, 0ah
        call    emit_byte
        ld      hl, 0
        ld      (de_i), hl              ; scan index
de_hunk:
        ; find next change at or after de_i
        ld      hl, (de_i)
        ld      (de_c), hl
de_find:
        ld      hl, (de_c)
        ld      de, (ops_n)
        or      a
        sbc     hl, de
        ret     nc                      ; no more changes
        ld      hl, OPSBUF
        ld      de, (de_c)
        add     hl, de
        ld      a, (hl)
        cp      ' '
        jr      nz, de_found
        ld      hl, (de_c)
        inc     hl
        ld      (de_c), hl
        jr      de_find
de_found:
        ; hstart = max(c - 3, de_i)
        ld      hl, (de_c)
        ld      de, 3
        or      a
        sbc     hl, de
        jr      nc, de_hs1
        ld      hl, 0
de_hs1:
        ld      de, (de_i)
        push    hl
        or      a
        sbc     hl, de
        pop     hl
        jr      nc, de_hs2
        ld      hl, (de_i)
de_hs2:
        ld      (de_hstart), hl
        ; last change reachable: extend while the
        ; next change is within 7 ops
        ld      hl, (de_c)
        ld      (de_last), hl
        ld      (de_j), hl
de_ext:
        ld      hl, (de_j)
        inc     hl
        ld      (de_j), hl
        ld      de, (ops_n)
        or      a
        sbc     hl, de
        jr      nc, de_ext_done
        ld      hl, OPSBUF
        ld      de, (de_j)
        add     hl, de
        ld      a, (hl)
        cp      ' '
        jr      z, de_ext_ctx
        ld      hl, (de_j)
        ld      (de_last), hl
        jr      de_ext
de_ext_ctx:
        ld      hl, (de_j)
        ld      de, (de_last)
        or      a
        sbc     hl, de
        ld      de, 7
        or      a
        sbc     hl, de
        jr      c, de_ext                ; gap < 7: keep going
de_ext_done:
        ; hend = min(last + 4, ops_n)
        ld      hl, (de_last)
        ld      de, 4
        add     hl, de
        ld      de, (ops_n)
        push    hl
        or      a
        sbc     hl, de
        pop     hl
        jr      c, de_he
        ld      hl, (ops_n)
de_he:
        ld      (de_hend), hl
        call    de_emit_hunk
        ld      hl, (de_hend)
        ld      (de_i), hl
        jp      de_hunk

; de_emit_hunk: ops [de_hstart, de_hend)
de_emit_hunk:
        ; a/b line counters before hstart, and counts
        ld      hl, 0
        ld      (de_ai), hl
        ld      (de_bi), hl
        ld      (de_acnt), hl
        ld      (de_bcnt), hl
        ld      (de_k), hl
de_cnt_pre:
        ld      hl, (de_k)
        ld      de, (de_hstart)
        or      a
        sbc     hl, de
        jr      nc, de_cnt_hunk
        call    de_op_at_k
        cp      '+'
        jr      z, de_pre_b
        ld      hl, (de_ai)
        inc     hl
        ld      (de_ai), hl
        ld      a, (de_op)
        cp      '-'
        jr      z, de_pre_next
de_pre_b:
        ld      hl, (de_bi)
        inc     hl
        ld      (de_bi), hl
de_pre_next:
        ld      hl, (de_k)
        inc     hl
        ld      (de_k), hl
        jr      de_cnt_pre
de_cnt_hunk:
        ld      hl, (de_k)
        ld      de, (de_hend)
        or      a
        sbc     hl, de
        jr      nc, de_hdr
        call    de_op_at_k
        cp      '+'
        jr      z, de_h_b
        ld      hl, (de_acnt)
        inc     hl
        ld      (de_acnt), hl
        ld      a, (de_op)
        cp      '-'
        jr      z, de_h_next
de_h_b:
        ld      hl, (de_bcnt)
        inc     hl
        ld      (de_bcnt), hl
de_h_next:
        ld      hl, (de_k)
        inc     hl
        ld      (de_k), hl
        jr      de_cnt_hunk
de_hdr:
        ld      hl, msg_hunk1           ; "@@ -"
        call    emit_str
        ld      hl, (de_ai)
        ld      de, (de_acnt)
        call    de_emit_range
        ld      hl, msg_hunk2           ; " +"
        call    emit_str
        ld      hl, (de_bi)
        ld      de, (de_bcnt)
        call    de_emit_range
        ld      hl, msg_hunk3           ; " @@"
        call    emit_str
        ld      a, 0ah
        call    emit_byte
        ; body
        ld      hl, (de_hstart)
        ld      (de_k), hl
de_body:
        ld      hl, (de_k)
        ld      de, (de_hend)
        or      a
        sbc     hl, de
        ret     nc
        call    de_op_at_k
        ld      a, (de_op)
        call    emit_byte
        ld      a, (de_op)
        cp      '+'
        jr      z, de_body_b
        ; A line de_ai
        ld      hl, ATAB
        ld      (gl_tab), hl
        ld      hl, ABUF
        ld      (gl_buf), hl
        ld      hl, (de_ai)
        ld      (gl_idx), hl
        call    get_line
        ld      hl, (gl_ptr)
        ld      bc, (gl_len)
        call    emit_mem
        ld      a, 0ah
        call    emit_byte
        ; no-newline marker?
        ld      hl, (de_ai)
        inc     hl
        ld      de, (na)
        or      a
        sbc     hl, de
        jr      nz, de_body_adv_a
        ld      a, (noeol_a)
        or      a
        jr      z, de_body_adv_a
        ld      hl, msg_noeol
        call    emit_str
de_body_adv_a:
        ld      hl, (de_ai)
        inc     hl
        ld      (de_ai), hl
        ld      a, (de_op)
        cp      '-'
        jr      z, de_body_next
        ld      hl, (de_bi)
        inc     hl
        ld      (de_bi), hl
        jr      de_body_next
de_body_b:
        ld      hl, BTAB
        ld      (gl_tab), hl
        ld      hl, BBUF
        ld      (gl_buf), hl
        ld      hl, (de_bi)
        ld      (gl_idx), hl
        call    get_line
        ld      hl, (gl_ptr)
        ld      bc, (gl_len)
        call    emit_mem
        ld      a, 0ah
        call    emit_byte
        ld      hl, (de_bi)
        inc     hl
        ld      de, (nb)
        or      a
        sbc     hl, de
        jr      nz, de_body_adv_b
        ld      a, (noeol_b)
        or      a
        jr      z, de_body_adv_b
        ld      hl, msg_noeol
        call    emit_str
de_body_adv_b:
        ld      hl, (de_bi)
        inc     hl
        ld      (de_bi), hl
de_body_next:
        ld      hl, (de_k)
        inc     hl
        ld      (de_k), hl
        jp      de_body
; de_op_at_k: (de_op) = OPSBUF[de_k], A = same
de_op_at_k:
        ld      hl, OPSBUF
        ld      de, (de_k)
        add     hl, de
        ld      a, (hl)
        ld      (de_op), a
        ret
; de_emit_range: HL = lines before, DE = count.
; Prints start[,count] in unified form.
de_emit_range:
        ld      (de_rb), hl
        ld      (de_rc), de
        ld      a, d
        or      e
        jr      z, de_r_zero
        inc     hl
        call    emit_dec
        ld      hl, (de_rc)
        ld      de, 1
        or      a
        sbc     hl, de
        ret     z                       ; count 1: no ,1
        ld      a, ','
        call    emit_byte
        ld      hl, (de_rc)
        jp      emit_dec
de_r_zero:
        ld      hl, (de_rb)
        call    emit_dec
        ld      a, ','
        call    emit_byte
        ld      a, '0'
        jp      emit_byte
        ENDIF

        IF      DP_MODE = 1
; ---------------------------------------------------------------
; PATCH
; ---------------------------------------------------------------
patch_run:
        call    resolve_inputs
        call    open_output
        call    read_inputs
        ld      hl, ABUF
        ld      (ix_buf), hl
        ld      hl, (size_a)
        ld      (ix_size), hl
        ld      hl, ATAB
        ld      (ix_tab), hl
        call    index_lines
        jp      c, dp_toomany
        ld      hl, (ix_n)
        ld      (na), hl
        ld      a, (ix_noeol)
        ld      (noeol_a), a
        call    out_prepare_or_die
        ld      hl, 0
        ld      (pa_cur), hl
        ld      (pa_hunks), hl
        ld      hl, BBUF
        ld      (pp), hl
        ld      hl, BBUF
        ld      de, (size_b)
        add     hl, de
        ld      (pp_end), hl
pa_loop:
        call    pa_getline
        jr      c, pa_eof
        ; "\ No newline" marker: strip the LF just
        ; emitted for the previous line
        ld      hl, (pl_ptr)
        ld      a, (pl_len)
        or      a
        jr      z, pa_loop              ; blank: skip
        ld      a, (hl)
        cp      5ch                     ; backslash
        jr      z, pa_marker
        cp      '@'
        jr      z, pa_maybe_hunk
        ; --- after hunks = a second file: refuse
        ld      a, (pa_hunks)
        or      a
        jr      z, pa_loop              ; leading garbage
        ld      hl, (pl_ptr)
        ld      a, (hl)
        cp      '-'
        jr      nz, pa_loop
        inc     hl
        ld      a, (hl)
        cp      '-'
        jr      nz, pa_loop
        inc     hl
        ld      a, (hl)
        cp      '-'
        jp      z, pa_multifile
        jr      pa_loop
pa_marker:
        call    out_unemit_lf
        jr      pa_loop
pa_maybe_hunk:
        ld      hl, (pl_ptr)
        inc     hl
        ld      a, (hl)
        cp      '@'
        jr      nz, pa_loop
        call    pa_hunk
        jr      c, pa_failed
        ld      hl, (pa_hunks)
        inc     hl
        ld      (pa_hunks), hl
        jr      pa_loop
pa_eof:
        ld      a, (pa_hunks)
        or      a
        jr      z, pa_failed            ; no hunks at all
        ; append the rest of A
pa_rest:
        ld      hl, (pa_cur)
        ld      de, (na)
        or      a
        sbc     hl, de
        jr      nc, pa_write
        ld      hl, (pa_cur)
        call    pa_emit_aline_rest
        ld      hl, (pa_cur)
        inc     hl
        ld      (pa_cur), hl
        jr      pa_rest
pa_write:
        ld      a, (out_err)
        or      a
        jr      nz, dp_outfull
        call    out_close_or_die
        ld      hl, msg_patched
        call    prt_verb
        xor     a
        jp      dp_exit
pa_failed:
        call    out_abort
        ld      hl, msg_patchfail
        call    C_PRTMSG
        ld      a, 1
        jp      dp_exit
pa_multifile:
        call    out_abort
        ld      hl, msg_multifile
        call    C_PRTMSG
        ld      a, 1
        jp      dp_exit
dp_toomany:
        ld      hl, msg_toomany
        call    C_PRTMSG
        ld      a, 2
        jp      dp_exit
dp_outfull:
        call    out_abort
        ld      hl, msg_outfull
        call    C_PRTMSG
        ld      a, 2
        jp      dp_exit

; pa_getline: next patch line -> (pl_ptr),
; (pl_len) without LF/CR; carry = EOF.
pa_getline:
        ld      hl, (pp)
        ld      de, (pp_end)
        or      a
        sbc     hl, de
        jr      nc, pg_eof
        ld      hl, (pp)
        ld      (pl_ptr), hl
pg_scan:
        ld      hl, (pp)
        ld      de, (pp_end)
        or      a
        sbc     hl, de
        jr      nc, pg_eol
        ld      hl, (pp)
        ld      a, (hl)
        inc     hl
        ld      (pp), hl
        cp      0ah
        jr      nz, pg_scan
        ld      hl, (pp)
        dec     hl
        ld      de, (pl_ptr)
        or      a
        sbc     hl, de
        ld      (pl_len), hl
        jr      pg_cr
pg_eol:
        ld      hl, (pp)
        ld      de, (pl_ptr)
        or      a
        sbc     hl, de
        ld      (pl_len), hl
pg_cr:
        ld      hl, (pl_len)
        ld      a, h
        or      l
        jr      z, pg_ok
        ld      hl, (pl_ptr)
        ld      de, (pl_len)
        add     hl, de
        dec     hl
        ld      a, (hl)
        cp      0dh
        jr      nz, pg_ok
        ld      hl, (pl_len)
        dec     hl
        ld      (pl_len), hl
pg_ok:
        or      a
        ret
pg_eof:
        scf
        ret

; pa_hunk: the @@ line is in (pl_ptr)/(pl_len).
; Parse and apply it; carry = does not apply.
pa_hunk:
        ld      hl, (pl_ptr)
        ld      (pa_p), hl
        ld      hl, (pl_ptr)
        ld      de, (pl_len)
        add     hl, de
        ld      (pa_pend), hl
        call    pa_expect_atat
        ret     c
        ld      a, ' '
        call    pa_expect
        ret     c
        ld      a, '-'
        call    pa_expect
        ret     c
        call    pa_number
        ret     c
        ld      (pa_astart), hl
        ld      hl, 1
        ld      (pa_acnt), hl
        call    pa_maybe_count
        ret     c
        ld      a, ' '
        call    pa_expect
        ret     c
        ld      a, '+'
        call    pa_expect
        ret     c
        call    pa_number
        ret     c
        ld      hl, 1
        ld      (pa_bcnt), hl
        call    pa_maybe_count_b
        ret     c
        ; position: acnt=0 -> after astart, else astart-1
        ld      hl, (pa_acnt)
        ld      a, h
        or      l
        jr      z, pa_pos0
        ld      hl, (pa_astart)
        ld      a, h
        or      l
        jp      z, pa_bad                ; start 0 with count
        dec     hl
        jr      pa_pos
pa_pos0:
        ld      hl, (pa_astart)
pa_pos:
        ld      (pa_target), hl
        ld      de, (pa_cur)
        or      a
        sbc     hl, de
        jp      c, pa_bad                ; target behind us
        ; append A lines up to target
pa_copyto:
        ld      hl, (pa_cur)
        ld      de, (pa_target)
        or      a
        sbc     hl, de
        jr      nc, pa_body
        ld      hl, (pa_cur)
        call    pa_emit_aline
        ld      hl, (pa_cur)
        inc     hl
        ld      (pa_cur), hl
        jr      pa_copyto
pa_body:
        ld      hl, (pa_acnt)
        ld      (pa_arem), hl
        ld      hl, (pa_bcnt)
        ld      (pa_brem), hl
pa_body_lp:
        ld      hl, (pa_arem)
        ld      a, h
        or      l
        jr      nz, pa_body_more
        ld      hl, (pa_brem)
        ld      a, h
        or      l
        jp      z, pa_body_done
pa_body_more:
        call    pa_getline
        jp      c, pa_bad
        ld      hl, (pl_len)
        ld      a, h
        or      l
        jr      z, pa_ctx_empty          ; blank = context ""
        ld      hl, (pl_ptr)
        ld      a, (hl)
        cp      ' '
        jr      z, pa_ctx
        cp      '-'
        jr      z, pa_del
        cp      '+'
        jr      z, pa_add
        cp      5ch
        jr      z, pa_body_marker
        jr      pa_bad
pa_body_marker:
        ; strip LF from previous output line, keep going
        call    out_unemit_lf
        jr      pa_body_lp
pa_ctx_empty:
        ; content is empty; A line must be empty too
        ld      hl, (pl_ptr)
        ld      (pa_cptr), hl
        ld      hl, 0
        ld      (pa_clen), hl
        jr      pa_ctx_check
pa_ctx:
        call    pa_content
pa_ctx_check:
        call    pa_check_aline
        jr      c, pa_bad
        ld      hl, (pa_cur)
        call    pa_emit_aline
        ld      hl, (pa_cur)
        inc     hl
        ld      (pa_cur), hl
        call    pa_dec_arem
        jr      c, pa_bad
        call    pa_dec_brem
        jr      c, pa_bad
        jr      pa_body_lp
pa_del:
        call    pa_content
        call    pa_check_aline
        jr      c, pa_bad
        ld      hl, (pa_cur)
        inc     hl
        ld      (pa_cur), hl
        call    pa_dec_arem
        jr      c, pa_bad
        jp      pa_body_lp
pa_add:
        call    pa_content
        ld      hl, (pa_cptr)
        ld      bc, (pa_clen)
        call    emit_mem
        ld      a, 0ah
        call    emit_byte
        call    pa_dec_brem
        jr      c, pa_bad
        jp      pa_body_lp
pa_body_done:
        or      a
        ret
pa_bad:
        scf
        ret
pa_dec_arem:
        ld      hl, (pa_arem)
        ld      a, h
        or      l
        jr      z, pa_bad
        dec     hl
        ld      (pa_arem), hl
        or      a
        ret
pa_dec_brem:
        ld      hl, (pa_brem)
        ld      a, h
        or      l
        jr      z, pa_bad
        dec     hl
        ld      (pa_brem), hl
        or      a
        ret
; pa_content: (pa_cptr)/(pa_clen) = patch line
; without its first character
pa_content:
        ld      hl, (pl_ptr)
        inc     hl
        ld      (pa_cptr), hl
        ld      hl, (pl_len)
        dec     hl
        ld      (pa_clen), hl
        ret
; pa_check_aline: A line (pa_cur) equals the patch
; content? carry = no (or past end of A)
pa_check_aline:
        ld      hl, (pa_cur)
        ld      de, (na)
        or      a
        sbc     hl, de
        jr      nc, pa_bad
        ld      hl, ATAB
        ld      (gl_tab), hl
        ld      hl, ABUF
        ld      (gl_buf), hl
        ld      hl, (pa_cur)
        ld      (gl_idx), hl
        call    get_line
        ld      hl, (gl_len)
        ld      de, (pa_clen)
        or      a
        sbc     hl, de
        jr      nz, pa_bad
        ld      hl, (gl_len)
        ld      a, h
        or      l
        jr      z, pca_ok
        ld      bc, (gl_len)
        ld      hl, (gl_ptr)
        ld      de, (pa_cptr)
pca_cmp:
        ld      a, (de)
        cp      (hl)
        jr      nz, pa_bad
        inc     hl
        inc     de
        dec     bc
        ld      a, b
        or      c
        jr      nz, pca_cmp
pca_ok:
        or      a
        ret
; pa_emit_aline: HL = A line index; content + LF
pa_emit_aline:
        ld      (gl_idx), hl
        ld      hl, ATAB
        ld      (gl_tab), hl
        ld      hl, ABUF
        ld      (gl_buf), hl
        call    get_line
        ld      hl, (gl_ptr)
        ld      bc, (gl_len)
        call    emit_mem
        ld      a, 0ah
        jp      emit_byte
; pa_emit_aline_rest: as pa_emit_aline, but the
; final line keeps a missing LF
pa_emit_aline_rest:
        push    hl
        inc     hl
        ld      de, (na)
        or      a
        sbc     hl, de
        pop     hl
        jr      nz, pa_emit_aline
        ld      a, (noeol_a)
        or      a
        jr      z, pa_emit_aline
        ld      (gl_idx), hl
        ld      hl, ATAB
        ld      (gl_tab), hl
        ld      hl, ABUF
        ld      (gl_buf), hl
        call    get_line
        ld      hl, (gl_ptr)
        ld      bc, (gl_len)
        jp      emit_mem

; --- @@ header parsing helpers ---
pa_expect_atat:
        ld      a, '@'
        call    pa_expect
        ret     c
        ld      a, '@'
        jr      pa_expect
; pa_expect: A = char at (pa_p); advance. carry=bad
pa_expect:
        ld      b, a
        ld      hl, (pa_p)
        ld      de, (pa_pend)
        push    hl
        or      a
        sbc     hl, de
        pop     hl
        jp      nc, pa_bad
        ld      a, (hl)
        cp      b
        jp      nz, pa_bad
        inc     hl
        ld      (pa_p), hl
        or      a
        ret
; pa_number: decimal at (pa_p) -> HL; carry = none
pa_number:
        ld      hl, 0
        ld      (pa_num), hl
        xor     a
        ld      (pa_ndig), a
pan_lp:
        ld      hl, (pa_p)
        ld      de, (pa_pend)
        push    hl
        or      a
        sbc     hl, de
        pop     hl
        jr      nc, pan_done
        ld      a, (hl)
        cp      '0'
        jr      c, pan_done
        cp      '9' + 1
        jr      nc, pan_done
        sub     '0'
        ld      (pa_digit), a
        ; num = num * 10 + digit
        ld      hl, (pa_num)
        ld      d, h
        ld      e, l
        add     hl, hl
        add     hl, hl
        add     hl, de
        add     hl, hl
        ld      a, (pa_digit)
        ld      e, a
        ld      d, 0
        add     hl, de
        ld      (pa_num), hl
        ld      hl, (pa_p)
        inc     hl
        ld      (pa_p), hl
        ld      hl, pa_ndig
        inc     (hl)
        jr      pan_lp
pan_done:
        ld      a, (pa_ndig)
        or      a
        jp      z, pa_bad
        ld      hl, (pa_num)
        or      a
        ret
; pa_maybe_count: ",N" -> (pa_acnt) if present
pa_maybe_count:
        ld      hl, (pa_p)
        ld      de, (pa_pend)
        push    hl
        or      a
        sbc     hl, de
        pop     hl
        ret     nc
        ld      a, (hl)
        cp      ','
        jr      z, pmc_a
        or      a                       ; no count: not an error
        ret
pmc_a:  inc     hl
        ld      (pa_p), hl
        call    pa_number
        ret     c
        ld      (pa_acnt), hl
        or      a
        ret
pa_maybe_count_b:
        ld      hl, (pa_p)
        ld      de, (pa_pend)
        push    hl
        or      a
        sbc     hl, de
        pop     hl
        ret     nc
        ld      a, (hl)
        cp      ','
        jr      z, pmc_b
        or      a                       ; no count: not an error
        ret
pmc_b:  inc     hl
        ld      (pa_p), hl
        call    pa_number
        ret     c
        ld      (pa_bcnt), hl
        or      a
        ret
        ENDIF

; ---------------------------------------------------------------
; messages and variables
; ---------------------------------------------------------------
msg_verb_short: db      "-v", 0
msg_verb_long:  db      "--verbose", 0
        IF      DP_MODE = 0
msg_banner:     db      "DIFF - UNIFIED DIFF", 13, 10, 0
msg_usage:      db      "USAGE: G 4000 [-v] [-u] [0|1] OLD NEW [-o OUT]"
                db      13, 10, 0
        ELSE
msg_banner:     db      "PATCH - APPLY UNIFIED DIFF", 13, 10, 0
msg_usage:      db      "USAGE: G 4000 [-v] [0|1] FILE PATCHFILE [-o OUT]"
                db      13, 10, 0
        ENDIF
msg_driveq:     db      "DRIVE (0=FD, 1=RD0, 2=RD1, 3=HD0, 4=LO0)? ", 0
msg_oldq:       db      "OLD? ", 0
msg_newq:       db      "NEW? ", 0
msg_fileq:      db      "FILE? ", 0
msg_patchq:     db      "PATCH? ", 0
        IF      DP_MODE = 0
msg_outq:       db      "OUTPUT (EMPTY=SCREEN)? ", 0
        ELSE
msg_outq:       db      "OUTPUT (EMPTY=SAME FILE)? ", 0
        ENDIF
msg_colon:      db      ": ", 0
msg_notosd:     db      "NO TOSD DISK", 13, 10, 0
msg_notfound:   db      "NO FILE", 13, 10, 0
msg_toobig:     db      "TOO BIG (MAX 10240 BYTES)", 13, 10, 0
msg_ioerr:      db      "DISK ERROR", 13, 10, 0
msg_damaged:    db      "DAMAGED INDEX (READ-ONLY)", 13, 10, 0
msg_dirfull:    db      "DIRECTORY FULL", 13, 10, 0
msg_diskfull:   db      "DISK FULL", 13, 10, 0
msg_toomany:    db      "TOO MANY LINES (MAX 512)", 13, 10, 0
msg_outfull:    db      "RESULT TOO BIG FOR RESERVED SPACE", 13, 10, 0
msg_same:       db      "NO DIFFERENCES", 13, 10, 0
msg_differ:     db      "DIFFER", 13, 10, 0
msg_patched:    db      "PATCHED", 13, 10, 0
msg_patchfail:  db      "PATCH FAILED", 13, 10, 0
msg_multifile:  db      "MULTI-FILE PATCH NOT SUPPORTED", 13, 10, 0
msg_badname:    db      "BAD NAME", 13, 10, 0
msg_isdir:      db      "IS A DIRECTORY", 13, 10, 0
msg_notver1:    db      "NOT AN FS2 VOLUME", 13, 10, 0
msg_hdr_old:    db      "--- ", 0
msg_hdr_new:    db      "+++ ", 0
msg_hunk1:      db      "@@ -", 0
msg_hunk2:      db      " +", 0
msg_hunk3:      db      " @@", 0
msg_noeol:      db      5ch, " No newline at end of file", 0ah, 0

dp_on:          db      0
dp_verb:        db      0
dp_drv:         db      0
dp_argc:        db      0
dp_idx:         db      0
dp_poscnt:      db      0
dp_outgiven:    db      0
name_a:         ds      64
name_b:         ds      64
name_out:       ds      64
desc_a:         ds      32
desc_b:         ds      32
desc_out:       ds      32
linebuf:        ds      64
ld_path:        dw      0
ld_desc:        dw      0
ld_buf:         dw      0
ld_start:       dw      0
ld_size:        dw      0
ld_load:        dw      0
ld_units:       dw      0
size_a:         dw      0
size_b:         dw      0
load_a:         dw      0
t_rec:          dw      0
t_buf:          dw      0
t_chunk:        db      0
wr_path:        dw      0
wr_desc:        dw      0
t_drv:          db      0
wr_size:        dw      0
wr_load:        dw      0
wr_units:       dw      0
wr_start:       dw      0
wr_active:      db      0
wr_old_exists:  db      0
wr_old_start:   dw      0
wr_old_size:    dw      0
dst_mode:       db      0
dp_ptr:         dw      0
dp_left:        db      0
dp_best:        dw      0
dp_bestsz:      dw      0
ix_buf:         dw      0
ix_size:        dw      0
ix_tab:         dw      0
ix_pos:         dw      0
ix_n:           dw      0
ix_start:       dw      0
ix_len:         dw      0
ix_noeol:       db      0
na:             dw      0
nb:             dw      0
noeol_a:        db      0
noeol_b:        db      0
gl_tab:         dw      0
gl_buf:         dw      0
gl_idx:         dw      0
gl_ptr:         dw      0
gl_len:         dw      0
le_ai:          dw      0
le_bj:          dw      0
le_aptr:        dw      0
le_alen:        dw      0
out_mode:       db      0
out_err:        db      0
out_pos:        db      0
out_total:      dw      0
out_unit:       dw      0
wr_resv:        dw      0
pb_save:        ds      44
start_a:        dw      0
start_b:        dw      0
units_a:        dw      0
units_b:        dw      0
pd_started:     db      0
ops_n:          dw      0
of_cnt:         dw      0
of_ch:          db      0
df_p:           dw      0
df_s:           dw      0
df_ma:          dw      0
df_mb:          dw      0
dp_stride:      db      0
dd_i:           db      0
dd_j:           db      0
dd_tmp:         db      0
dd_rev:         dw      0
de_i:           dw      0
de_c:           dw      0
de_j:          dw      0
de_k:          dw      0
de_last:        dw      0
de_hstart:      dw      0
de_hend:        dw      0
de_ai:          dw      0
de_bi:          dw      0
de_acnt:        dw      0
de_bcnt:        dw      0
de_op:          db      0
de_rb:          dw      0
de_rc:          dw      0
pp:             dw      0
pp_end:         dw      0
pl_ptr:         dw      0
pl_len:         dw      0
pa_cur:         dw      0
pa_hunks:       dw      0
pa_p:           dw      0
pa_pend:        dw      0
pa_astart:      dw      0
pa_acnt:        dw      0
pa_bcnt:        dw      0
pa_target:      dw      0
pa_arem:        dw      0
pa_brem:        dw      0
pa_cptr:        dw      0
pa_clen:        dw      0
pa_num:         dw      0
pa_ndig:        db      0
pa_digit:       db      0
