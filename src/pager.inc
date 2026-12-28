; pager.inc - CAT / MORE / LESS: text file display
; (the cat/more/less request). One body, three TOSD
; programs selected by PAGER_MODE in the wrapper:
;   0 CAT   stream the file(s) to the screen
;   1 MORE  page forward (SPACE page, ENTER line,
;           q quit)
;   2 LESS  page both ways (SPACE/f, b, j/k one row,
;           g/G top/bottom, / ? pattern search with
;           n/N repeat, q quit)
;
; Run: R CAT (etc.), then
;   G 4000 FILE...   argument form (roadmap 82)
;   G 4000 -         standard input (all three)
;   G 4000           standard input (all three;
;                    MORE/LESS FILE? prompt removed
;                    2026-12-26, guinea-pig report:
;                    dir | more must page the pipe)
;
; CAT is a filter (user rule 2026-12-16: a filter's
; standard output is data only): file bytes go to
; CONOUT exactly as stored - no "==> NAME <=="
; header, no display conversion (^X, '?', TAB
; expansion, wrap CRLF), no added trailing newline,
; no newline normalisation - so TISH/TSCMSH
; redirection and pipes capture the file itself.
; "-" as an operand, and no operand at all, read
; standard input line by line through GETLIN
; (GTLEDIT in-line editing applies on the console;
; an empty line ends it, the CCAT convention, since
; GETLIN has no EOF code). Each line is written
; with a CRLF. "--" ends option parsing. A missing
; file is silent and sets exit code 1 (ARGBUF+63);
; the rest still run. TapeOS has no stderr channel,
; so a diagnostic in the data stream would corrupt
; redirected output: partial errors go to the exit
; code only, fatal errors (NO CFIO) still print.
; CFIO is loaded lazily at the first file operand,
; so "cat -" works on a disk without .CFIO.
;
; MORE/LESS are interactive display, not filters:
; they keep the display rules below, the header
; (MORE) / status line (LESS) and NO FILE display.
; Their standard input is read line by line through
; GETLIN like CAT (empty line = end, 127-char lines),
; so a TISH pipe feeds them; the page keys then come
; from the console through the TISH hook block's
; saved KEYIN entry (con_keyin, the /dev/tty role),
; never from the pipe feed itself.
;
; File I/O goes through CFIO (roadmap 118), loaded
; by this program itself to 0x9000 when not resident
; (the TinyAWK/GREP pattern), so TOSD/FS1, CP/M,
; FAT12 and Hu-BASIC media all read. Without a CFIO
; file on the disk the program refuses with NO CFIO.
; X1 only in v1 (CFIO is X1-only; same constraint as
; TinyAWK 128, sed 220 and grep 219).
;
; Display rules, MORE/LESS only (current console
; width, 40 or 80 columns via DISP_INFO, CONOUT):
;   - CRLF, LF and lone CR are all one newline.
;   - TAB expands to the next multiple-of-8 column;
;     a tab that would cross the right edge wraps to
;     the next row and is consumed there.
;   - Long lines hard-wrap at the right edge (no
;     marker).
;   - Control bytes print as ^X (DEL as ^?), so a
;     binary file stays readable as text.
;   - Bytes >= 0x80 print as one '?' per character:
;     a Shift_JIS pair is consumed as one '?', a
;     half-width kana byte as one '?'. The console
;     cannot show kanji; use MDV/KSCED for Japanese
;     text.
;   - A final line without a newline gets one, so
;     the shell prompt starts on its own line.
; (CAT does none of this; see above.)
; MORE pages 23 rows at a time; the prompt line
; stays on screen (the console has no erase-line).
; LESS buffers the file at 0x5400 (cap 14848 bytes;
; longer files show the head with TRUNC in the
; status line) and indexes up to 1024 display rows
; at 0x4C00; rows past the index are not reachable.
; (B34: the index/buffer seats moved up from
; 0x4800/0x5000 to give the program room for the
; search code; the buffer cap shrank by 1024 bytes,
; a breaking change for files of 14849..15872
; bytes, which now show TRUNC.) Search is a plain
; case-sensitive substring over the buffered bytes:
; / prompts forward, ? backward, n repeats in the
; same direction, N in the opposite; the match row
; becomes the top row, searches wrap around the
; buffer ends (WRAP in the status line), and a
; missing pattern shows NOT FOUND and stays put.
; The pattern (up to 32 chars) is kept across files
; in one run; an empty pattern at the prompt
; repeats the previous one.
;
; No banner is printed; -V or --version as the first
; argument shows the banner instead.
; Assemble from the tapeos/ directory.

IOCS_BASE       equ     0e400h
C_KEYIN         equ     IOCS_BASE + 3 * 1
C_CONOUT        equ     IOCS_BASE + 3 * 2
C_PRTMSG        equ     IOCS_BASE + 3 * 3
C_CRLF          equ     IOCS_BASE + 3 * 4
C_GETLIN        equ     IOCS_BASE + 3 * 5
C_CLRSCR        equ     IOCS_BASE + 3 * 6
C_DREAD         equ     IOCS_BASE + 3 * 15
C_MINFO         equ     IOCS_BASE + 3 * 31
CFIO_BASE       equ     09000h
DIRBUF          equ     08e00h
LBUF            equ     05400h
LMAX            equ     03a00h          ; 14848 bytes
RIDX            equ     04c00h
RMAX            equ     1024            ; row index entries
; page_rows (below) = DISP_INFO rows - 2 (23 at 25
; rows; follows the font cell height, spec 13.6)
STATUS          equ     0e680h          ; test signature

        org     04000h
        jp      pager_main

        include "src/arglib.inc"
        include "src/veropt.inc"

pager_main:
        rst     008h
        db      061h                    ; DISP_INFO: B = cols,
        ld      a, c                    ; C = rows
        sub     2
        ld      (page_rows), a
        ld      a, b
        inc     a
        ld      (scr_lim), a            ; wrap limit = width + 1
        xor     a
        ld      (files_ok), a
        ld      (files_missing), a
        ld      (prompts), a
        ld      (quit_flag), a
        ld      (trunc_flag), a
        ld      hl, 0
        ld      (less_top), hl
        ld      (less_nrows), hl
        call    ver_check               ; -V / --version only
        ret     c
        xor     a
        ld      (cfio_ready), a
        ld      (stdin_flag), a
        call    get_argc
        or      a
        jr      z, pager_inter
        ld      (nfiles), a
        xor     a
        ld      (file_idx), a
        ; "--" as the first operand ends option parsing
        call    arg_nth                 ; a = 0
        ld      a, (hl)
        cp      '-'
        jr      nz, pager_file_loop
        inc     hl
        ld      a, (hl)
        cp      '-'
        jr      nz, pager_file_loop
        inc     hl
        ld      a, (hl)
        or      a
        jr      nz, pager_file_loop
        ld      a, 1
        ld      (file_idx), a
        ld      a, (nfiles)              ; header count n/a,
        dec     a                       ; keep nfiles honest
        ld      (nfiles), a
        or      a
        jr      z, pager_stdin          ; "--" alone: stdin
pager_file_loop:
        ld      a, (file_idx)
        call    arg_nth
        jr      c, pager_done
        ld      (cur_name), hl
        ld      a, (hl)                 ; "-" = standard input
        cp      '-'
        jr      nz, pfl_file
        inc     hl
        ld      a, (hl)
        or      a
        jr      nz, pfl_file
        call    do_stdin_any
        jr      pfl_next
pfl_file:
        ld      a, (cfio_ready)
        or      a
        jr      nz, pfl_go
        call    cfio_ensure             ; lazy: stdin needs
        jp      c, pager_nocfio         ; no .CFIO at all
        ld      a, 1
        ld      (cfio_ready), a
pfl_go:
        call    do_file
        ld      a, (quit_flag)
        or      a
        jr      nz, pager_done
pfl_next:
        ld      hl, file_idx
        inc     (hl)
        jr      pager_file_loop
pager_inter:
        ld      a, 1
        ld      (nfiles), a
        ld      hl, msg_dash
        ld      (cur_name), hl
pager_stdin:
        call    do_stdin_any            ; no operand: stdin
        jr      pager_done
pager_done:
        call    write_status
        ld      a, (files_missing)
        or      a
        ld      a, 0
        jr      z, pager_exit
        inc     a                       ; missing file: 1
pager_exit:
        jp      set_exit
pager_nocfio:
        ld      hl, msg_nocfio
        call    C_PRTMSG
        call    write_status
        ld      a, 1
        jp      set_exit

; set_exit: a = exit code -> ARGBUF+63 (spec 1.6)
set_exit:
        push    af
        call    C_ARGADR                ; hl = ARGBUF
        pop     af
        ld      de, 63
        add     hl, de
        ld      (hl), a
        ret

; do_stdin_any: standard input per mode.
do_stdin_any:
        IF      PAGER_MODE = 0
        jp      do_stdin
        ENDIF
        IF      PAGER_MODE = 1
        jp      do_stdin_more
        ENDIF
        IF      PAGER_MODE = 2
        jp      do_stdin_less
        ENDIF

        IF      PAGER_MODE = 0
; do_stdin: standard input, one GETLIN line at a
; time (console: GTLEDIT editing applies; shell
; redirection feeds GETLIN instead). An empty line
; ends it and is not output (the CCAT convention;
; GETLIN has no EOF code to tell a blank line from
; end of feed). Lines go out with a CRLF.
do_stdin:
        ld      hl, files_ok
        inc     (hl)
ds_lp:
        ld      hl, namebuf
        ld      b, 127
        call    C_GETLIN
        ld      a, (namebuf)
        or      a
        ret     z                       ; empty line: end
        ld      hl, namebuf
        call    print_str
        call    C_CRLF
        jr      ds_lp
        ENDIF

        IF      PAGER_MODE = 1
; do_stdin_more: page standard input.  Lines come
; through GETLIN (pipe feed or console; empty line
; ends it, the CCAT convention) and stream through
; the same unit layer as a file, CRLF per line.
do_stdin_more:
        ld      hl, files_ok
        inc     (hl)
        ld      a, 1
        ld      (stdin_flag), a
        ld      hl, namebuf
        ld      (sin_ptr), hl
        ld      (sin_end), hl
        xor     a
        ld      (sin_eol), a
        ld      a, (nfiles)
        cp      2
        jr      c, df_stream
        ld      hl, msg_hdr1
        call    print_str
        ld      hl, (cur_name)
        call    print_str
        ld      hl, msg_hdr2
        call    print_str
        call    C_CRLF
        jr      df_stream
        ENDIF
        IF      PAGER_MODE = 2
; do_stdin_less: load standard input lines (LF
; appended) into the LESS buffer, then render as a
; file.  Over-cap input shows the head with TRUNC.
do_stdin_less:
        ld      hl, files_ok
        inc     (hl)
        ld      hl, LBUF
        ld      (src_ptr), hl
        ld      bc, LMAX
dsl_lp:
        push    bc
        ld      hl, namebuf
        ld      b, 127
        call    C_GETLIN
        pop     bc
        ld      a, (namebuf)
        or      a
        jp      z, ll_ready             ; empty line: end
        ld      hl, namebuf
dsl_cp:
        ld      a, (hl)
        or      a
        jr      z, dsl_nl
        push    hl
        ld      hl, (src_ptr)
        ld      (hl), a
        inc     hl
        ld      (src_ptr), hl
        pop     hl
        inc     hl
        dec     bc
        ld      a, b
        or      c
        jr      nz, dsl_cp
        jr      dsl_trunc
dsl_nl:
        ld      hl, (src_ptr)
        ld      (hl), 00ah
        inc     hl
        ld      (src_ptr), hl
        dec     bc
        ld      a, b
        or      c
        jr      nz, dsl_lp
dsl_trunc:
        ld      a, 1
        ld      (trunc_flag), a
        jp      ll_ready
        ENDIF

; do_file: display (cur_name) per PAGER_MODE.
do_file:
        xor     a
        ld      (stdin_flag), a
        ld      hl, (cur_name)
        ld      a, 'r'
        call    CFIO_BASE + 4           ; open
        jr      c, df_missing
        ld      hl, files_ok
        inc     (hl)
        IF      PAGER_MODE = 2
        jp      less_load
        ELSE
        IF      PAGER_MODE = 1
        ld      a, (nfiles)
        cp      2
        jr      c, df_stream
        ld      hl, msg_hdr1
        call    print_str
        ld      hl, (cur_name)
        call    print_str
        ld      hl, msg_hdr2
        call    print_str
        call    C_CRLF
        ENDIF
df_stream:
        IF      PAGER_MODE = 0
        ; CAT: bytes exactly as stored, nothing added
df_raw:
        call    CFIO_BASE + 10          ; getc
        ld      a, h
        cp      0ffh
        jr      z, df_close
        ld      a, l
        call    C_CONOUT
        jr      df_raw
df_close:
        jp      CFIO_BASE + 7           ; close
        ELSE
        xor     a
        ld      (col), a
        ld      (rows_page), a
        ld      (prev_cr), a
        ld      a, (page_rows)
        ld      (page_limit), a
df_lp:
        call    next_unit
        jr      c, df_eof
        call    emit_unit
        ld      a, (quit_flag)
        or      a
        jr      nz, df_close
        jr      df_lp
df_eof:
        ld      a, (col)
        or      a
        call    nz, C_CRLF
df_close:
        ld      a, (stdin_flag)
        or      a
        ret     nz                      ; stdin: no close
        jp      CFIO_BASE + 7           ; close
        ENDIF
        ENDIF
df_missing:
        ld      hl, files_missing
        inc     (hl)
        IF      PAGER_MODE = 0
        ret                             ; silent: exit code
        ELSE
        ld      hl, msg_nofile
        call    print_str
        ld      hl, (cur_name)
        call    print_str
        jp      C_CRLF
        ENDIF

        IF      PAGER_MODE = 2
; ---------------------------------------------------------------
; LESS: load, index rows, render pages
; ---------------------------------------------------------------
less_load:
        ld      hl, LBUF
        ld      (src_ptr), hl
        ld      bc, LMAX
ll_lp:
        push    bc
        call    CFIO_BASE + 10          ; getc
        pop     bc
        ld      a, h
        cp      0ffh
        jr      z, ll_done
        ld      a, l
        ld      hl, (src_ptr)
        ld      (hl), a
        inc     hl
        ld      (src_ptr), hl
        dec     bc
        ld      a, b
        or      c
        jr      nz, ll_lp
        ; buffer full: one more byte means truncated
        call    CFIO_BASE + 10
        ld      a, h
        cp      0ffh
        jr      z, ll_done
        ld      a, 1
        ld      (trunc_flag), a
ll_done:
        call    CFIO_BASE + 7           ; close
ll_ready:
        ld      hl, (src_ptr)
        ld      de, LBUF
        or      a
        sbc     hl, de
        ld      (less_len), hl
        call    less_index
        ld      hl, 0
        ld      (less_top), hl
less_loop:
        call    less_render
        call    con_keyin
        cp      'q'
        jr      z, less_quit
        cp      'Q'
        jr      z, less_quit
        cp      01bh
        jr      z, less_quit
        cp      ' '
        jr      z, less_page_dn
        cp      'f'
        jr      z, less_page_dn
        cp      'F'
        jr      z, less_page_dn
        cp      'b'
        jr      z, less_page_up
        cp      'B'
        jr      z, less_page_up
        cp      00dh
        jr      z, less_row_dn
        cp      'j'
        jr      z, less_row_dn
        cp      'k'
        jr      z, less_row_up
        cp      'g'
        jr      z, less_top_go
        cp      'G'
        jr      z, less_bot_go
        cp      '/'
        jp      z, less_search_fwd
        cp      '?'
        jp      z, less_search_bwd
        cp      'n'
        jp      z, less_search_next
        cp      'N'
        jp      z, less_search_prev
        jr      less_loop
less_quit:
        call    C_CRLF
        ret
less_page_dn:
        ld      hl, (less_top)
        ld      a, (page_rows)
        ld      e, a
        ld      d, 0
        add     hl, de
        jr      less_clamp
less_page_up:
        ld      hl, (less_top)
        ld      a, (page_rows)
        ld      e, a
        ld      d, 0
        or      a
        sbc     hl, de
        jr      c, less_top_go
        jr      less_set
less_row_dn:
        ld      hl, (less_top)
        inc     hl
        jr      less_clamp
less_row_up:
        ld      hl, (less_top)
        ld      a, h
        or      l
        jr      z, less_loop
        dec     hl
        jr      less_set
less_top_go:
        ld      hl, 0
        jr      less_set
less_bot_go:
        ld      hl, (less_nrows)
        ld      a, (page_rows)
        ld      e, a
        ld      d, 0
        or      a
        sbc     hl, de
        jr      c, less_top_go
        jr      less_set
less_clamp:
        ; hl = wanted top; clamp to last page start
        push    hl
        ld      hl, (less_nrows)
        ld      a, (page_rows)
        ld      e, a
        ld      d, 0
        or      a
        sbc     hl, de
        jr      c, lc_zero
        pop     de
        push    hl
        or      a
        sbc     hl, de                  ; max - wanted
        pop     hl
        jr      nc, lc_want
        jr      less_set                 ; hl = max
lc_zero:
        pop     hl
        ld      hl, 0
        jr      less_set
lc_want:
        ex      de, hl
less_set:
        ld      (less_top), hl
        xor     a
        ld      (srch_msg), a
        jp      less_loop


; ---------------------------------------------------------------
; LESS search (B34): / forward, ? backward, n/N
; repeat. Plain case-sensitive substring over the
; buffered bytes; the row containing the match
; becomes the top row. Forward starts at the row
; below the top row (so a match inside the top row
; is not refound by n), backward just before the
; top row; both wrap (srch_msg 2 = WRAP, 1 = NOT
; FOUND, 3 = NO PATTERN). The pattern survives
; across files; an empty prompt entry repeats it.
; ---------------------------------------------------------------
less_search_fwd:
        xor     a
        ld      (srch_repeat), a
        ld      a, 1
        ld      (srch_dir), a
        call    srch_prompt
        jp      c, less_loop
        ld      a, (srch_dir)
        jr      srch_go
less_search_bwd:
        xor     a
        ld      (srch_repeat), a
        ld      (srch_dir), a
        call    srch_prompt
        jp      c, less_loop
        ld      a, (srch_dir)
        jr      srch_go
less_search_next:
        ld      a, 1
        ld      (srch_repeat), a
        ld      a, (pat_len)
        or      a
        jr      z, srch_nopat
        ld      a, (srch_dir)
        jr      srch_go
less_search_prev:
        ld      a, 1
        ld      (srch_repeat), a
        ld      a, (pat_len)
        or      a
        jr      z, srch_nopat
        ld      a, (srch_dir)
        xor     1                       ; opposite, not stored:
        jr      srch_go                 ; n keeps its direction
srch_nopat:
        ld      a, 3
        ld      (srch_msg), a
        jp      less_loop
srch_go:                                ; A = direction
        ld      (srch_cur), a
        xor     a
        ld      (srch_msg), a
        ld      a, (srch_cur)
        or      a
        jr      z, srch_bwd
        ; forward: a fresh search starts just past
        ; the top row's first byte; n/N start at the
        ; row below the top row, so the match inside
        ; the top row is not refound
        ld      a, (srch_repeat)
        or      a
        jr      nz, srch_fwd_next
        call    srch_top_off
        inc     hl
        ld      (srch_pos), hl
        jr      srch_fwd_scan
srch_fwd_next:
        ld      hl, (less_top)
        inc     hl
        ld      de, (less_nrows)
        or      a
        sbc     hl, de
        jr      nc, srch_fwd_wrap       ; top is the last row
        ld      hl, (less_top)
        inc     hl
        add     hl, hl
        ld      de, RIDX
        add     hl, de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ex      de, hl
        ld      (srch_pos), hl
srch_fwd_scan:
        call    srch_scan_fwd           ; carry = found
        jr      c, srch_found
srch_fwd_wrap:
        ld      hl, 0                   ; wrap to the head
        ld      (srch_pos), hl
        call    srch_scan_fwd
        jr      c, srch_wrap
        jr      srch_notfound
srch_bwd:
        call    srch_top_off
        ld      a, h
        or      l
        jr      z, srch_bwd_wrap
        dec     hl
        ld      (srch_pos), hl
        call    srch_scan_bwd
        jr      c, srch_found
srch_bwd_wrap:
        ld      hl, (less_len)
        ld      a, h
        or      l
        jr      z, srch_notfound
        dec     hl
        ld      (srch_pos), hl
        call    srch_scan_bwd
        jr      c, srch_wrap
        jr      srch_notfound
srch_wrap:
        ld      a, 2
        ld      (srch_msg), a
srch_found:
        call    srch_row_of             ; (srch_pos) -> top
        jp      less_loop
srch_notfound:
        ld      a, 1
        ld      (srch_msg), a
        jp      less_loop

; srch_top_off: HL = byte offset of the top row.
srch_top_off:
        ld      hl, (less_top)
        add     hl, hl
        ld      de, RIDX
        add     hl, de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ex      de, hl
        ret

; srch_match: does the pattern match at buffer
; offset (srch_pos)? Carry set = match. The match
; must fit inside the buffer.
srch_match:
        ld      hl, (srch_pos)
        ld      a, (pat_len)
        ld      e, a
        ld      d, 0
        add     hl, de                  ; end offset
        ld      de, (less_len)
        or      a
        sbc     hl, de
        jr      c, sm_fit
        jr      nz, sm_no               ; end > length
sm_fit:
        ld      hl, LBUF
        ld      de, (srch_pos)
        add     hl, de
        ld      de, patbuf
        ld      a, (pat_len)
        ld      b, a
sm_lp:
        ld      a, (de)
        cp      (hl)
        jr      nz, sm_no
        inc     hl
        inc     de
        djnz    sm_lp
        scf
        ret
sm_no:
        or      a
        ret

; srch_scan_fwd: from (srch_pos) upward; carry =
; found with (srch_pos) at the match.
srch_scan_fwd:
        ld      hl, (srch_pos)
        ld      de, (less_len)
        or      a
        sbc     hl, de
        jr      nc, ssf_no               ; pos >= length
        call    srch_match
        ret     c
        ld      hl, (srch_pos)
        inc     hl
        ld      (srch_pos), hl
        jr      srch_scan_fwd            ; iterative: a recursive
                                        ; scan would eat 2 stack
                                        ; bytes per byte scanned
ssf_no:
        or      a
        ret

; srch_scan_bwd: from (srch_pos) downward to 0.
srch_scan_bwd:
        call    srch_match
        ret     c
        ld      hl, (srch_pos)
        ld      a, h
        or      l
        jr      z, ssf_no
        dec     hl
        ld      (srch_pos), hl
        jr      srch_scan_bwd

; srch_row_of: less_top = last row whose offset is
; <= (srch_pos), clamped to the last page start
; (keeping srch_msg, unlike less_set).
srch_row_of:
        ld      hl, 0
        ld      (srch_row), hl
        ld      hl, RIDX
        ld      (srch_ptr), hl
sro_lp:
        ld      hl, (srch_row)
        ld      de, (less_nrows)
        or      a
        sbc     hl, de
        jr      nc, sro_done
        ld      hl, (srch_ptr)
        ld      e, (hl)
        inc     hl
        ld      d, (hl)                  ; de = row offset
        ld      hl, (srch_pos)
        or      a
        sbc     hl, de
        jr      c, sro_done              ; offset > pos
        ld      hl, (srch_row)
        ld      (less_top), hl
        inc     hl
        ld      (srch_row), hl
        ld      hl, (srch_ptr)
        inc     hl
        inc     hl
        ld      (srch_ptr), hl
        jr      sro_lp
sro_done:
        ld      hl, (less_top)
        push    hl
        ld      hl, (less_nrows)
        ld      a, (page_rows)
        ld      e, a
        ld      d, 0
        or      a
        sbc     hl, de
        jr      c, sro_zero
        pop     de
        push    hl
        or      a
        sbc     hl, de                  ; max - wanted
        pop     hl
        jr      nc, sro_want
        ld      (less_top), hl          ; hl = max
        ret
sro_zero:
        pop     hl
        ld      hl, 0
        ld      (less_top), hl
        ret
sro_want:
        ex      de, hl
        ld      (less_top), hl
        ret

; srch_prompt: read a pattern from the console
; (con_keyin, never the pipe feed) after printing
; the / or ? prompt. ENTER confirms, ESC cancels
; (carry), BS/DEL erase. An empty entry keeps the
; previous pattern; with none, it cancels.
srch_prompt:
        call    C_CRLF
        ld      a, (srch_dir)
        or      a
        ld      a, '?'
        jr      z, sp_pr
        ld      a, '/'
sp_pr:
        call    C_CONOUT
        xor     a
        ld      (srch_inlen), a
sp_lp:
        call    con_keyin
        cp      01bh
        jr      z, sp_cancel
        cp      00dh
        jr      z, sp_done
        cp      008h
        jr      z, sp_bs
        cp      07fh
        jr      z, sp_bs
        cp      020h
        jr      c, sp_lp                 ; control: ignore
        ld      b, a
        ld      a, (srch_inlen)
        cp      32
        jr      nc, sp_lp                ; pattern full
        ld      e, a
        ld      d, 0
        ld      hl, srch_inbuf
        add     hl, de
        ld      (hl), b
        inc     a
        ld      (srch_inlen), a
        ld      a, b
        call    C_CONOUT
        jr      sp_lp
sp_bs:
        ld      a, (srch_inlen)
        or      a
        jr      z, sp_lp
        dec     a
        ld      (srch_inlen), a
        ld      a, 008h
        call    C_CONOUT
        ld      a, ' '
        call    C_CONOUT
        ld      a, 008h
        call    C_CONOUT
        jr      sp_lp
sp_done:
        ld      a, (srch_inlen)
        or      a
        jr      z, sp_keep
        ld      (pat_len), a
        ld      hl, srch_inbuf
        ld      de, patbuf
        ld      c, a
        ld      b, 0
        ldir
        or      a
        ret
sp_keep:
        ld      a, (pat_len)
        or      a
        jr      z, sp_cancel
        or      a
        ret
sp_cancel:
        scf
        ret

; less_index: scan the buffer with the same unit /
; width / wrap rules as the renderer and record the
; byte offset of each display row start.
less_index:
        ld      hl, 0
        ld      (less_nrows), hl
        ld      hl, (less_len)
        ld      a, h
        or      l
        ret     z                       ; empty: no rows
        ld      hl, LBUF
        ld      (src_ptr), hl
        ld      de, (less_len)
        add     hl, de
        ld      (src_end), hl
        xor     a
        ld      (prev_cr), a
        ld      (scan_col), a
        ld      hl, 0
        call    idx_add                 ; row 0 at offset 0
li_lp:
        ld      hl, (src_ptr)
        ld      (pre_ptr), hl
        call    next_unit
        jr      c, li_eof
        ld      a, d
        cp      1
        jr      z, li_newline
        cp      2
        jr      z, li_tab
        ; normal unit, width in b
        ld      a, (scan_col)
        add     a, b
        ld      hl, scr_lim
        cp      (hl)
        jr      c, li_col
        ; wrap before this unit
        call    idx_add_pre
        ld      a, b
li_col:
        ld      (scan_col), a
        jr      li_lp
li_tab:
        ld      a, (scan_col)
        and     0f8h
        add     a, 8
        ld      hl, scr_lim
        cp      (hl)
        jr      c, li_col
        ; tab crosses the edge: wrap, tab consumed;
        ; next row starts after the tab byte
        ld      hl, (src_ptr)
        ld      de, LBUF
        or      a
        sbc     hl, de
        call    idx_add
        xor     a
        ld      (scan_col), a
        jr      li_lp
li_newline:
        xor     a
        ld      (scan_col), a
        ; a CRLF row start must skip the LF, or the
        ; renderer would see it as a blank row
        ld      a, (prev_cr)
        or      a
        jr      z, li_nl_add
        ld      hl, (src_ptr)
        ld      de, (src_end)
        or      a
        sbc     hl, de
        jr      nc, li_nl_add
        ld      hl, (src_ptr)
        ld      a, (hl)
        cp      00ah
        jr      nz, li_nl_add
        inc     hl
        ld      (src_ptr), hl
        xor     a
        ld      (prev_cr), a
li_nl_add:
        ld      hl, (src_ptr)
        ld      de, LBUF
        or      a
        sbc     hl, de
        call    idx_add                 ; tentative next row
        jr      li_lp
li_eof:
        ; a trailing newline recorded a row that does
        ; not exist; drop it when the file ends exactly
        ; at a row start past the last byte
        ld      hl, (less_nrows)
        ld      a, h
        or      l
        ret     z
        dec     hl
        add     hl, hl
        ld      de, RIDX
        add     hl, de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)                  ; de = last row offset
        ld      hl, (less_len)
        or      a
        sbc     hl, de
        ret     nz                      ; last row has bytes
        ld      hl, (less_nrows)
        dec     hl
        ld      (less_nrows), hl
        ret

; idx_add: hl = row offset; append if room.
idx_add:
        push    hl
        ld      hl, (less_nrows)
        ld      de, RMAX
        or      a
        sbc     hl, de
        jr      nc, ia_full
        ld      hl, (less_nrows)
        add     hl, hl
        ld      de, RIDX
        add     hl, de
        pop     de
        ld      (hl), e
        inc     hl
        ld      (hl), d
        ld      hl, (less_nrows)
        inc     hl
        ld      (less_nrows), hl
        ret
ia_full:
        pop     hl
        ld      a, 1
        ld      (trunc_flag), a
        ret
idx_add_pre:
        ld      hl, (pre_ptr)
        ld      de, LBUF
        or      a
        sbc     hl, de
        jp      idx_add

; less_render: clear, draw page_rows rows from
; less_top, then the status line.
less_render:
        call    C_CLRSCR
        ld      hl, (less_nrows)
        ld      a, h
        or      l
        jr      z, lr_status            ; empty file
        ld      hl, (less_top)
        add     hl, hl
        ld      de, RIDX
        add     hl, de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      hl, LBUF
        add     hl, de
        ld      (src_ptr), hl
        ld      hl, LBUF
        ld      de, (less_len)
        add     hl, de
        ld      (src_end), hl
        xor     a
        ld      (col), a
        ld      (rows_page), a
        ld      (prev_cr), a
        ld      (page_limit), a         ; no prompt here
lr_lp:
        ld      a, (rows_page)
        ld      hl, page_rows
        cp      (hl)
        jr      nc, lr_status
        call    next_unit
        jr      c, lr_eof
        call    emit_unit
        jr      lr_lp
lr_eof:
        ld      a, (col)
        or      a
        call    nz, C_CRLF
lr_status:
        ld      hl, msg_less1
        call    print_str
        ld      hl, (cur_name)
        call    print_name
        ld      a, ' '
        call    C_CONOUT
        ld      hl, (less_top)
        inc     hl
        ld      a, (less_nrows)
        ld      b, a
        ld      a, (less_nrows + 1)
        or      b
        jr      nz, lr_num
        ld      hl, 0
lr_num:
        call    print_dec
        ld      a, '/'
        call    C_CONOUT
        ld      hl, (less_nrows)
        call    print_dec
        ld      a, (trunc_flag)
        or      a
        jr      z, lr_keys
        ld      hl, msg_trunc
        call    print_str
lr_keys:
        ld      a, (srch_msg)
        or      a
        jr      z, lr_keys2
        cp      1
        ld      hl, msg_notfound
        jr      z, lr_msg
        cp      2
        ld      hl, msg_wrap
        jr      z, lr_msg
        ld      hl, msg_nopat
lr_msg:
        call    print_str
lr_keys2:
        ld      hl, msg_less2
        jp      print_str
        ENDIF

        IF      PAGER_MODE
; ---------------------------------------------------------------
; unit layer: next_unit / emit_unit (MORE/LESS only;
; CAT streams raw bytes and carries none of this)
; ---------------------------------------------------------------
; next_unit: read one display unit.
;   carry set: EOF
;   d = kind (0 normal, 1 newline, 2 tab)
;   normal: a = first char, b = width, c = 2nd char
next_unit:
        call    src_getc
        ret     c
        ld      e, a                    ; e = byte
        ld      a, (prev_cr)
        or      a
        jr      z, nu_go
        xor     a
        ld      (prev_cr), a
        ld      a, e
        cp      00ah
        jr      z, next_unit            ; CRLF: swallow LF
nu_go:
        ld      a, e
        cp      00dh
        jr      z, nu_cr
        cp      00ah
        jr      z, nu_nl
        cp      009h
        jr      z, nu_tab
        cp      020h
        jr      c, nu_ctrl
        cp      07fh
        jr      z, nu_del
        jr      c, nu_ascii
        ; >= 0x80: one '?' per character
        cp      081h
        jr      c, nu_q                  ; 0x80 alone
        cp      0a0h
        jr      c, nu_pair              ; 81-9F lead
        cp      0e0h
        jr      c, nu_q                  ; A0-DF kana etc.
        cp      0fdh
        jr      c, nu_pair              ; E0-FC lead
nu_q:
        ld      a, '?'
        ld      b, 1
        ld      d, 0
        or      a
        ret
nu_pair:
        push    de
        call    src_getc                ; trail byte, dropped
        pop     de
        jr      nu_q
nu_cr:
        ld      a, 1
        ld      (prev_cr), a
nu_nl:
        ld      d, 1
        or      a
        ret
nu_tab:
        ld      d, 2
        or      a
        ret
nu_ctrl:
        add     a, 040h
        ld      c, a
        ld      a, '^'
        ld      b, 2
        ld      d, 0
        or      a
        ret
nu_del:
        ld      c, '?'
        ld      a, '^'
        ld      b, 2
        ld      d, 0
        or      a
        ret
nu_ascii:
        ld      b, 1
        ld      d, 0
        or      a
        ret

; src_getc: a = byte, carry = EOF. Stream mode reads
; CFIO; LESS reads the buffer (src_ptr/src_end).
src_getc:
        IF      PAGER_MODE = 2
        push    hl
        push    de
        ld      hl, (src_ptr)
        ld      de, (src_end)
        or      a
        sbc     hl, de
        jr      nc, sg_eof
        ld      hl, (src_ptr)
        ld      a, (hl)
        inc     hl
        ld      (src_ptr), hl
        pop     de
        pop     hl
        or      a
        ret
sg_eof:
        pop     de
        pop     hl
        scf
        ret
        ELSE
        ld      a, (stdin_flag)
        or      a
        jr      nz, stdin_getc
        push    bc
        push    de
        call    CFIO_BASE + 10          ; getc
        ld      a, h
        cp      0ffh
        jr      z, sg_eof2
        ld      a, l
        pop     de
        pop     bc
        or      a
        ret
sg_eof2:
        pop     de
        pop     bc
        scf
        ret
        ENDIF

; stdin_getc: a = byte, carry = EOF.  GETLIN lines
; from namebuf, one CR per line.  Preserves BC/DE
; like the CFIO src_getc form.
stdin_getc:
        push    bc
        push    de
        ld      hl, (sin_ptr)
        ld      de, (sin_end)
        or      a
        sbc     hl, de
        jr      c, sg_have
        ld      a, (sin_eol)
        or      a
        jr      z, sg_fetch
        xor     a
        ld      (sin_eol), a
        ld      a, 00dh                 ; line end CR
        pop     de
        pop     bc
        or      a
        ret
sg_fetch:
        ld      hl, namebuf
        ld      b, 127
        call    C_GETLIN
        ld      a, (namebuf)
        or      a
        jr      z, sg_eof3              ; empty line: EOF
        ld      hl, namebuf
        ld      (sin_ptr), hl
sg_scan:
        ld      a, (hl)
        or      a
        jr      z, sg_scanned
        inc     hl
        jr      sg_scan
sg_scanned:
        ld      (sin_end), hl
        ld      a, 1
        ld      (sin_eol), a
sg_have:
        ld      hl, (sin_ptr)
        ld      a, (hl)
        inc     hl
        ld      (sin_ptr), hl
        pop     de
        pop     bc
        or      a
        ret
sg_eof3:
        pop     de
        pop     bc
        scf
        ret

; con_keyin: page key from the console.  When stdin
; is the TISH pipe feed (KEYIN entry points at the
; hook block's feed), call the saved console KEYIN
; from the hook block instead (tishhook.inc ABI);
; otherwise plain KEYIN.  Preserves BC/DE/HL.
        include "src/tishhook.inc"
con_keyin:
        push    hl
        push    de
        push    bc
        ld      hl, (HK_MAGIC)
        ld      de, 'T' + 'S' * 256
        or      a
        sbc     hl, de
        jr      nz, ck_norm
        ld      hl, (C_KEYIN + 1)
        ld      de, HK_FEEDKEYIN
        or      a
        sbc     hl, de
        jr      nz, ck_norm
        ld      hl, (HK_SVKEYIN)
        ld      (ck_call + 1), hl
        pop     bc
        pop     de
        pop     hl
ck_call:
        jp      0
ck_norm:
        pop     bc
        pop     de
        pop     hl
        jp      C_KEYIN

; emit_unit: display one unit from next_unit,
; tracking col / rows_page; MORE prompts at the
; page boundary before emitting further.
emit_unit:
        ld      (unit_a), a
        ld      a, b
        ld      (unit_b), a
        ld      a, c
        ld      (unit_c), a
        ld      a, d
        ld      (unit_d), a
        call    page_check
        ld      a, (quit_flag)
        or      a
        ret     nz
        ld      a, (unit_d)
        cp      1
        jr      z, eu_newline
        cp      2
        jr      z, eu_tab
        ld      a, (col)
        ld      hl, unit_b
        add     a, (hl)
        ld      hl, scr_lim
        cp      (hl)
        jr      c, eu_put
        call    eu_wrap
        ld      a, (quit_flag)
        or      a
        ret     nz
eu_put:
        ld      a, (unit_a)
        call    C_CONOUT
        ld      a, (unit_b)
        cp      2
        jr      nz, eu_col
        ld      a, (unit_c)
        call    C_CONOUT
eu_col:
        ld      a, (col)
        ld      hl, unit_b
        add     a, (hl)
        ld      (col), a
        ret
eu_newline:
        call    C_CRLF
        xor     a
        ld      (col), a
        ld      hl, rows_page
        inc     (hl)
        ret
eu_wrap:
        call    C_CRLF
        xor     a
        ld      (col), a
        ld      hl, rows_page
        inc     (hl)
        jp      page_check
eu_tab:
        ld      a, (col)
        and     0f8h
        add     a, 8
        ld      hl, scr_lim
        cp      (hl)
        jr      c, eu_tab_go
        ; crosses the edge: wrap, tab consumed
        jp      eu_wrap
eu_tab_go:
        ld      b, a
        ld      a, (col)
        sub     b
        neg                             ; a = spaces
        ld      b, a
eu_tab_lp:
        ld      a, ' '
        push    bc
        call    C_CONOUT
        pop     bc
        ld      hl, col
        inc     (hl)
        djnz    eu_tab_lp
        ret

; page_check: MORE only. When the page is full,
; prompt before anything more is emitted.
page_check:
        IF      PAGER_MODE = 1
        ld      a, (page_limit)
        or      a
        ret     z
        ld      hl, rows_page
        cp      (hl)
        ret     nc                      ; rows < limit
        ld      hl, prompts
        inc     (hl)
        ld      hl, msg_more1
        call    print_str
        ld      hl, (cur_name)
        call    print_name
        ld      hl, msg_more2
        call    print_str
pc_key:
        call    con_keyin
        cp      ' '
        jr      z, pc_page
        cp      00dh
        jr      z, pc_line
        cp      'q'
        jr      z, pc_quit
        cp      'Q'
        jr      z, pc_quit
        cp      01bh
        jr      z, pc_quit
        jr      pc_key
pc_page:
        xor     a
        ld      (rows_page), a
        jp      C_CRLF
pc_line:
        ld      a, (page_rows)
        dec     a
        ld      (rows_page), a
        jp      C_CRLF
pc_quit:
        ld      a, 1
        ld      (quit_flag), a
        jp      C_CRLF
        ELSE
        ret                     ; LESS: no prompt
        ENDIF
        ENDIF

; print_str: hl = NUL-terminated string
print_str:
        ld      a, (hl)
        or      a
        ret     z
        push    hl
        call    C_CONOUT
        pop     hl
        inc     hl
        jr      print_str

        IF      PAGER_MODE
; print_name: hl = file name, at most 10 chars
; (status/prompt lines must not wrap)
print_name:
        ld      b, 10
pn_lp:
        ld      a, (hl)
        or      a
        ret     z
        push    hl
        push    bc
        call    C_CONOUT
        pop     bc
        pop     hl
        inc     hl
        djnz    pn_lp
        ret

; print_dec: hl = value in decimal
print_dec:
        ld      bc, 0
pd_lp:
        push    bc
        call    div10
        pop     bc
        add     a, '0'
        push    af
        inc     bc
        ld      a, h
        or      l
        jr      nz, pd_lp
pd_out:
        pop     af
        push    bc
        call    C_CONOUT
        pop     bc
        dec     bc
        ld      a, b
        or      c
        jr      nz, pd_out
        ret
div10:
        ld      de, 10
        ld      bc, 0
d10_lp:
        or      a
        sbc     hl, de
        jr      c, d10_done
        inc     bc
        jr      d10_lp
d10_done:
        add     hl, de
        ld      a, l
        ld      h, b
        ld      l, c
        ret

        ENDIF

; write_status: test signature at STATUS
write_status:
        ld      hl, msg_sig
        ld      de, STATUS
        ld      bc, 4
        ldir
        ld      a, (files_ok)
        ld      (STATUS + 4), a
        ld      a, (files_missing)
        ld      (STATUS + 5), a
        ld      a, (prompts)
        ld      (STATUS + 6), a
        ld      a, (quit_flag)
        ld      (STATUS + 7), a
        ld      hl, (less_nrows)
        ld      (STATUS + 8), hl
        ld      hl, (less_top)
        ld      (STATUS + 10), hl
        ld      a, (trunc_flag)
        ld      (STATUS + 12), a
        IF      PAGER_MODE = 2
        ld      a, (srch_msg)
        ld      (STATUS + 13), a
        ld      a, (pat_len)
        ld      (STATUS + 14), a
        ENDIF
        ret

; ---------------------------------------------------------------
; CFIO loading (the TinyAWK/GREP pattern)
; ---------------------------------------------------------------
cfio_ensure:
        ld      hl, cfe_id
        call    pool_resident
        ret     nc
        ld      hl, cfe_id
        call    pool_destr
        ld      (cfe_dflag), a
        xor     a
        ld      (CFIO_BASE), a
        ld      (CFIO_BASE + 1), a
        xor     a                       ; drive 0 = FD
        ld      hl, DIRBUF
        call    C_MINFO
        ret     c
        ld      a, (DIRBUF + 4)         ; FS2?
        cp      3
        jr      nz, cfe_legacy
        ld      a, (DIRBUF + 14)
        and     2
        jr      z, cfe_legacy
        ; FS2: .CFIO sits in the root (bootstrap
        ; exception); resolve it with FS2_PATH and
        ; read its extent, instead of scanning the
        ; legacy directory records that a FS2
        ; volume does not have.
        ld      hl, 0e9c0h              ; FSMPB
        ld      b, 64
        xor     a
cfe_pbclr:
        ld      (hl), a
        inc     hl
        djnz    cfe_pbclr
        ld      hl, cfe_v1name
        ld      (0e9c0h + 36), hl       ; PB path ptr
        rst     008h
        db      059h                    ; FS2_PATH
        ret     c
        ld      a, (0e9c0h + 1)         ; PB flags
        and     2                       ; directory?
        jp      nz, cfe_bad
        ld      de, (0e9c0h + 22)       ; start block
        ld      bc, (0e9c0h + 26)       ; size
        jp      cfe_have
cfe_legacy:
        ld      a, (DIRBUF + 5)
        ld      (cfe_nblk), a
        xor     a
        ld      (cfe_cur), a
cfe_blk:
        ld      a, (cfe_cur)
        ld      e, a
        ld      d, 0
        ld      hl, 32
        add     hl, de
        ex      de, hl
        ld      hl, DIRBUF
        call    C_DREAD
        ret     c
        ld      hl, DIRBUF + 16
        ld      b, 15
        ld      a, (cfe_cur)
        or      a
        jr      z, cfe_lp
        ld      hl, DIRBUF
        ld      b, 16
cfe_lp:
        ld      a, (hl)
        or      a
        jr      z, cfe_nx
        push    hl
        push    bc
        ld      de, cfe_name
        ld      b, 10
cfe_cmp:
        ld      a, (de)
        cp      (hl)
        jr      nz, cfe_dif
        inc     hl
        inc     de
        djnz    cfe_cmp
        pop     bc
        pop     hl
        jr      cfe_fd
cfe_dif:
        pop     bc
        pop     hl
cfe_nx:
        ld      de, 16
        add     hl, de
        djnz    cfe_lp
        ld      a, (cfe_cur)
        inc     a
        ld      (cfe_cur), a
        ld      hl, cfe_nblk
        cp      (hl)
        jr      c, cfe_blk
        scf
        ret
cfe_fd:
        ld      de, 10
        add     hl, de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        inc     hl
        ld      c, (hl)
        inc     hl
        ld      b, (hl)
cfe_have:
        ld      a, c
        or      a
        ld      a, b
        jr      z, cfe_nc
        inc     a
cfe_nc:
        ld      b, a
        ld      hl, CFIO_BASE
cfe_rd:
        push    bc
        push    de
        push    hl
        call    C_DREAD
        pop     hl
        pop     de
        pop     bc
        ret     c
        inc     de
        inc     h
        djnz    cfe_rd
        ld      hl, cfe_id
        call    pool_resident
        jr      c, cfe_bad
        ld      a, (cfe_dflag)
        call    pool_apply
        or      a
        ret
cfe_bad:
        scf
        ret
cfe_id:
        db      "CFIO"
cfe_dflag:
        db      0
cfe_name:
        db      ".CFIO     "
cfe_v1name:
        db      "/.CFIO", 0
cfe_nblk:
        db      0
cfe_cur:
        db      0

        include "src/poolhdr.inc"

; ---------------------------------------------------------------
; messages and state
; ---------------------------------------------------------------
        IF      PAGER_MODE = 0
msg_banner:
        db      "CAT - TEXT DISPLAY", 0dh, 0ah, 0
msg_sig:
        db      "CAT1"
        ENDIF
        IF      PAGER_MODE = 1
msg_banner:
        db      "MORE - TEXT PAGER", 0dh, 0ah, 0
msg_sig:
        db      "MOR1"
        ENDIF
        IF      PAGER_MODE = 2
msg_banner:
        db      "LESS - TEXT PAGER", 0dh, 0ah, 0
msg_sig:
        db      "LES1"
msg_less1:
        db      "--LESS-- ", 0
msg_less2:
        db      " SPC/b/j/k/g/G//?nN/q", 0
msg_notfound:
        db      " NOT FOUND", 0
msg_wrap:
        db      " WRAP", 0
msg_nopat:
        db      " NO PATTERN", 0
msg_trunc:
        db      " TRUNC", 0
        ENDIF
msg_dash:
        db      "-", 0
        IF      PAGER_MODE
msg_nofile:
        db      "NO FILE: ", 0
        ENDIF
msg_nocfio:
        db      "NO CFIO", 0dh, 0ah, 0
        IF      PAGER_MODE = 1
msg_hdr1:
        db      "==> ", 0
msg_hdr2:
        db      " <==", 0
        ENDIF
        IF      PAGER_MODE = 1
msg_more1:
        db      "--MORE-- ", 0
msg_more2:
        db      " SPACE/ENTER/q ", 0
        ENDIF

cur_name:
        dw      0
nfiles:
        db      0
file_idx:
        db      0
files_ok:
        db      0
files_missing:
        db      0
prompts:
        db      0
quit_flag:
        db      0
trunc_flag:
        db      0
col:
        db      0
rows_page:
        db      0
page_rows:
        db      23
page_limit:
        db      0
prev_cr:
        db      0
unit_a:
        db      0
unit_b:
        db      0
unit_c:
        db      0
unit_d:
        db      0
less_len:
        dw      0
less_nrows:
        dw      0
less_top:
        dw      0
src_ptr:
        dw      0
src_end:
        dw      0
pre_ptr:
        dw      0
scan_col:
        db      0
scr_lim:
        db      41                      ; width + 1 (40-col default)
cfio_ready:
        db      0
stdin_flag:
        db      0
sin_ptr:
        dw      0
sin_end:
        dw      0
sin_eol:
        db      0
        IF      PAGER_MODE = 2
srch_cur:       db      0
srch_repeat:    db      0
srch_dir:
        db      1
srch_msg:
        db      0
srch_pos:
        dw      0
srch_row:
        dw      0
srch_ptr:
        dw      0
srch_inlen:
        db      0
pat_len:
        db      0
patbuf:
        ds      32
srch_inbuf:
        ds      32
        ENDIF
namebuf:
        ds      128                     ; CAT stdin line / FILE?
