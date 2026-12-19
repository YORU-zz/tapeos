; filter.inc - shared body of HEAD / TAIL / SORT
; (user request 2026-12-19: head, tail and sort were
; missing from the filter family; tail and sort in
; particular).  The including file sets FMODE
; (0 = HEAD, 1 = TAIL, 2 = SORT) and includes this
; body, so the three commands share argument
; handling, CFIO loading, input streaming and the
; output layer, and differ only in the feed state
; machine.  TOSD program, load 0x4000, X1 only in
; v1 (the file layer is the CFIO module, itself
; X1-only; same constraint as WC / GREP / SED).
;
; Run: R HEAD (or TAIL / SORT), then
;   G 4000 [options] [-o OUTPUT] [--] FILE...
;   G 4000 [options]        (keyboard input, lines
;        until an empty line)
;   G 4000                  (interactive FILE? /
;        OUTPUT? prompts, default options; an
;        empty FILE? reads the keyboard, an empty
;        OUTPUT? is the screen)
; Argument form follows the roadmap-82 convention:
; with arguments the run completes with no
; keystrokes.  TapeOS has no pipes, so files are
; named directly; "-" as a file operand reads
; standard input (GETLIN lines, empty line ends,
; each line fed with one trailing LF).
;
; Filter principles (user rules 2026-12-14/16):
; standard output is data only, the argument form
; is silent (no banner; -V / --version only), no
; multi-file headings are added and no trailing
; newline is invented.  HEAD and TAIL pass the
; selected bytes through exactly: -o output is
; byte-identical to the selected input range.
; On the screen an LF not preceded by CR is shown
; as CR+LF (CONOUT LF alone does not home the
; cursor); that conversion is display-only.
; A missing input file is silent (no stderr
; channel) and the rest still run; the exit code
; (ARGBUF+63, spec 1.6) reports it: 0 = all
; inputs processed, 1 = error (missing file,
; NO CFIO, usage, output failure, capacity).
; Fatal errors still print, since no data stream
; exists then.
;
; HEAD options: -n N / -N first N lines (default
; 10), -n -N all but the last N lines, -c N first
; N bytes, -c -N all but the last N bytes.
; TAIL options: -n N / -N last N lines (default
; 10), -n +N / +N from line N, -c N last N bytes,
; -c +N from byte N.  -n and -c: the last given
; wins.  Numbers are decimal 0..65535, attached
; (-n5) or separate (-n 5, -n -5, -n +5).
; SORT options: -r reverse, -n numeric key
; (leading integer, blanks and sign allowed),
; -u unique by key, -f fold ASCII case, -b ignore
; leading blanks in the key, -c check order only
; (no output; exit 1 when out of order).  The
; default key is the whole line, bytewise
; unsigned; ties fall back to a whole-line byte
; compare (the POSIX last resort).  All input
; files sort together as one stream of lines;
; a final line without LF still counts, and
; every output line ends with LF (CR before an
; input LF is kept as part of the line).
;
; Capacities (RAM above the CFIO seat): the work
; area is 0xC000..0xE3FF (9216 bytes).  TAIL keeps
; the retained tail there and SORT keeps all
; lines plus the pointer table there; exceeding
; it is a fatal TOO LARGE error with no output
; (nothing has been emitted yet).  HEAD's delay
; forms (-n -N / -c -N) keep the delayed tail at
; 0xD000..0xE3FF (5120 bytes).  -o output is
; buffered (CFIO is single-open) up to 9216
; bytes, 4096 in HEAD delay form and in TAIL keep
; forms (whose retained tail then caps at 5120);
; SORT writes straight to the output file after
; the inputs close, so -o to an input file name
; is safe there.  Without a
; CFIO file on the disk the command refuses with
; NO CFIO and returns to the shell.
;
; Assemble from the tapeos/ directory.

IOCS_BASE       equ     0e400h
C_CONOUT        equ     IOCS_BASE + 3 * 2
C_PRTMSG        equ     IOCS_BASE + 3 * 3
C_CRLF          equ     IOCS_BASE + 3 * 4
C_GETLIN        equ     IOCS_BASE + 3 * 5
C_DREAD         equ     IOCS_BASE + 3 * 15
C_MINFO         equ     IOCS_BASE + 3 * 31
CFIO_BASE       equ     09000h
DIRBUF          equ     08e00h
WORK            equ     0c000h
WORKEND         equ     0e400h
WORKCAP         equ     WORKEND - WORK
DELAY           equ     0d000h
DELAYCAP        equ     WORKEND - DELAY
OUTBUF          equ     0c000h

        org     04000h
        jp      flt_main

        include "src/arglib.inc"
        include "src/veropt.inc"

; ---------------------------------------------------------------
; main
; ---------------------------------------------------------------
flt_main:
        ld      (err_sp), sp
        call    ver_check               ; -V / --version only
        ret     c
        call    cfio_ensure
        jp      c, flt_nocfio
        xor     a
        ld      (out_file), a
        ld      (out_mode), a           ; 0 screen
        ld      (missing_flag), a
        ld      (inter_file), a
        ld      (prev_cr), a
        ld      (opt_r), a
        ld      (opt_u), a
        ld      (opt_f), a
        ld      (opt_b), a
        ld      (opt_check), a
        ld      (opt_num), a
        ld      (num_sign), a           ; plain
        ld      (byte_mode), a          ; lines
        ld      hl, 10
        ld      (num_val), hl           ; default 10 lines
        ld      hl, OUTBUF
        ld      (out_ptr), hl
        ld      hl, WORKCAP
        ld      (out_cap), hl
        call    get_argc
        or      a
        jp      z, flt_inter
        xor     a
        ld      (arg_idx), a
flt_opt_loop:
        ld      a, (arg_idx)
        call    arg_nth
        jp      c, flt_files            ; no files: keyboard
        ld      a, (hl)
        cp      '-'
        jp      z, fo_dash
        cp      '+'
        jp      nz, flt_files
        IF      FMODE = 1
        inc     hl                      ; +N: TAIL legacy
        ld      a, (hl)
        call    is_digit
        jp      nz, flt_files
        dec     hl
        call    parse_num               ; sign = plus
        jp      c, flt_usage
        ld      a, (hl)
        or      a
        jp      nz, flt_usage
        xor     a
        ld      (byte_mode), a
        jp      fo_next
        ELSE
        jp      flt_files
        ENDIF
fo_dash:
        inc     hl
        ld      a, (hl)
        or      a
        jp      z, flt_files            ; "-" alone: a file
        cp      '-'
        jp      nz, fo_chars
        inc     hl
        ld      a, (hl)
        or      a
        jp      nz, flt_usage           ; "--x" is not an option
        ld      hl, arg_idx             ; "--": files follow
        inc     (hl)
        jp      flt_files
fo_chars:
        ld      a, (hl)
        or      a
        jp      z, fo_next
        IF      FMODE < 2
        call    is_digit
        jp      nz, fo_letter
        dec     hl                      ; -N legacy lines
        call    parse_num               ; sign = minus...
        jp      c, flt_usage
        ld      a, (hl)
        or      a
        jp      nz, flt_usage
        xor     a                       ; ...but legacy is plain
        ld      (num_sign), a
        ld      (byte_mode), a
        jp      fo_next
fo_letter:
        ENDIF
        ld      a, (hl)
        cp      'V'
        jp      nz, fo_o
        push    hl
        ld      hl, msg_banner
        call    C_PRTMSG
        pop     hl
        ret
fo_o:
        cp      'o'
        jp      z, fo_o_yes
        cp      'O'
        jp      nz, fo_mode
fo_o_yes:
        inc     hl
        ld      a, (hl)
        or      a
        jp      nz, fo_o_have            ; -oFILE
        ld      a, (arg_idx)
        inc     a
        call    arg_nth                 ; -o FILE
        jp      c, flt_usage
        ld      (arg_output), hl
        ld      hl, arg_idx
        inc     (hl)
        jp      fo_o_set
fo_o_have:
        ld      (arg_output), hl
fo_o_set:
        ld      a, 1
        ld      (out_file), a
        jp      fo_next
fo_mode:
        IF      FMODE < 2
        cp      'n'
        jp      z, fo_n
        cp      'N'
        jp      z, fo_n
        cp      'c'
        jp      z, fo_c
        cp      'C'
        jp      nz, flt_usage
fo_c:
        ld      a, 1
        ld      (byte_mode), a
        jp      fo_num
fo_n:
        xor     a
        ld      (byte_mode), a
fo_num:
        inc     hl
        ld      a, (hl)
        or      a
        jp      nz, fo_num_have         ; -n5 / -n-5 / -n+5
        ld      a, (arg_idx)
        inc     a
        call    arg_nth                 ; -n NUM
        jp      c, flt_usage
        ld      hl, arg_idx
        inc     (hl)
        ld      a, (arg_idx)
        call    arg_nth
fo_num_have:
        call    parse_num
        jp      c, flt_usage
        ld      a, (hl)
        or      a
        jp      nz, flt_usage
        jp      fo_next
        ELSE
        cp      'r'
        jp      z, fo_r
        cp      'R'
        jp      z, fo_r
        cp      'n'
        jp      z, fo_sn
        cp      'N'
        jp      z, fo_sn
        cp      'u'
        jp      z, fo_u
        cp      'U'
        jp      z, fo_u
        cp      'f'
        jp      z, fo_f
        cp      'F'
        jp      z, fo_f
        cp      'b'
        jp      z, fo_b
        cp      'B'
        jp      z, fo_b
        cp      'c'
        jp      z, fo_sc
        cp      'C'
        jp      nz, flt_usage
fo_sc:
        ld      a, 1
        ld      (opt_check), a
        jp      fo_adv
fo_r:
        ld      a, 1
        ld      (opt_r), a
        jp      fo_adv
fo_sn:
        ld      a, 1
        ld      (opt_num), a
        jp      fo_adv
fo_u:
        ld      a, 1
        ld      (opt_u), a
        jp      fo_adv
fo_f:
        ld      a, 1
        ld      (opt_f), a
        jp      fo_adv
fo_b:
        ld      a, 1
        ld      (opt_b), a
fo_adv:
        inc     hl
        jp      fo_chars
        ENDIF
fo_next:
        ld      hl, arg_idx
        inc     (hl)
        jp      flt_opt_loop
flt_files:
        ld      a, (arg_idx)
        ld      (file_idx), a
        call    get_argc
        ld      hl, file_idx
        sub     (hl)
        ld      (nfiles), a             ; may be 0: keyboard
        jp      flt_run
flt_inter:
        ld      hl, msg_fileq
        call    C_PRTMSG
        ld      hl, namebuf2
        ld      b, 48
        call    C_GETLIN
        ld      hl, namebuf2
        ld      (inter_name), hl
        ld      hl, msg_outputq
        call    C_PRTMSG
        ld      hl, namebuf3
        ld      b, 32
        call    C_GETLIN
        ld      hl, namebuf3
        ld      a, (hl)
        or      a
        jp      z, fi_2
        ld      (arg_output), hl
        ld      a, 1
        ld      (out_file), a
fi_2:
        xor     a
        ld      (nfiles), a
        ld      hl, (inter_name)
        ld      a, (hl)
        or      a
        jp      z, flt_run              ; keyboard
        ld      a, 1
        ld      (nfiles), a
        ld      (inter_file), a
flt_run:
        IF      FMODE = 2
        ld      a, (opt_check)
        or      a
        jp      z, fr_sort
        ld      a, (out_file)
        or      a
        jp      nz, flt_usage           ; -c with -o: no output
fr_sort:
        call    sort_init
        ENDIF
        ld      a, (nfiles)
        or      a
        jp      nz, flt_file_loop
        call    process_keyboard
        jp      flt_finish
flt_file_loop:
        xor     a
        ld      (file_i), a
ffl_loop:
        ld      a, (file_i)
        ld      hl, nfiles
        cp      (hl)
        jp      nc, flt_finish
        ld      a, (inter_file)
        or      a
        jp      nz, ffl_inter
        ld      a, (file_idx)
        ld      hl, file_i
        add     a, (hl)
        call    arg_nth
        jp      ffl_have
ffl_inter:
        ld      hl, (inter_name)
ffl_have:
        ld      (cur_name), hl
        ld      a, (hl)                 ; "-" = standard input
        cp      '-'
        jp      nz, ffl_file
        inc     hl
        ld      a, (hl)
        or      a
        jp      nz, ffl_file
        call    process_keyboard
        jp      ffl_next
ffl_file:
        call    process_file            ; carry = no file
        jp      nc, ffl_next
        ld      a, 1
        ld      (missing_flag), a       ; silent: exit code 1
ffl_next:
        ld      hl, file_i
        inc     (hl)
        jp      ffl_loop
flt_finish:
        IF      FMODE = 2
        call    sort_finish             ; sort / check / output
        jp      flt_exit
        ELSE
        ld      a, (out_file)
        or      a
        jp      z, flt_exit
        ld      a, (out_mode)
        cp      2
        jp      z, flt_exit             ; direct: already written
        ; buffered -o: write OUTBUF..out_ptr
        ld      hl, (arg_output)
        ld      a, 'w'
        call    CFIO_BASE + 4
        jp      c, flt_nooutput
        ld      hl, OUTBUF
        ld      (rw_ptr), hl
ff_lp:
        ld      hl, (rw_ptr)
        ld      de, (out_ptr)
        or      a
        sbc     hl, de
        jp      nc, ff_done
        ld      hl, (rw_ptr)
        ld      a, (hl)
        inc     hl
        ld      (rw_ptr), hl
        call    CFIO_BASE + 13          ; putc
        jp      ff_lp
ff_done:
        call    CFIO_BASE + 7           ; close
        jp      nc, flt_exit
        ld      hl, msg_outerr
        call    C_PRTMSG
        ld      a, 1
        jp      set_exit
        ENDIF
flt_exit:
        ld      a, (missing_flag)
        IF      FMODE = 2
        ld      hl, check_bad
        or      (hl)
        ENDIF
        jp      set_exit
flt_nocfio:
        ld      hl, msg_nocfio
        call    C_PRTMSG
        ld      a, 1
        jp      set_exit
flt_nooutput:
        ld      hl, msg_nooutput
        call    C_PRTMSG
        ld      a, 1
        jp      set_exit
flt_usage:
        ld      hl, msg_usage
        call    C_PRTMSG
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

; flt_error: HL = message. Aborts the run; buffered
; -o output is discarded (nothing is written).
flt_error:
        ld      sp, (err_sp)
        xor     a
        ld      (out_mode), a           ; report on screen
        push    hl
        ld      hl, msg_errpfx
        call    C_PRTMSG
        pop     hl
        call    C_PRTMSG
        call    C_CRLF
        ld      a, 1
        jp      set_exit

; is_digit: A = char -> Z if '0'..'9' (A preserved)
is_digit:
        cp      '0'
        ret     c                       ; below: NZ
        cp      '9' + 1
        jp      c, id_yes
        cp      '9'                     ; above: NZ
        ret
id_yes:
        cp      a                       ; Z
        ret

; parse_num: HL -> [+-]digits. Sets num_val and
; num_sign (0 plain, 1 plus, 2 minus), HL past the
; digits. Carry = malformed or > 65535.
parse_num:
        xor     a
        ld      (num_sign), a
        ld      a, (hl)
        cp      '+'
        jp      nz, pn_minus
        ld      a, 1
        ld      (num_sign), a
        inc     hl
        jp      pn_digits
pn_minus:
        cp      '-'
        jp      nz, pn_digits
        ld      a, 2
        ld      (num_sign), a
        inc     hl
pn_digits:
        ld      a, (hl)
        call    is_digit
        jp      nz, pn_bad
        ld      de, 0                   ; value
pn_lp:
        ld      a, (hl)
        call    is_digit
        jp      nz, pn_done
        push    hl
        ld      hl, 6553
        or      a
        sbc     hl, de                 ; 6553 - value
        pop     hl
        jp      c, pn_bad               ; value > 6553
        jp      nz, pn_mul
        ld      a, (hl)                 ; value = 6553:
        cp      '5' + 1                 ; digit must be <= 5
        jp      nc, pn_bad
pn_mul:
        push    hl
        ex      de, hl                  ; hl = value
        add     hl, hl                  ; 2v
        ld      d, h
        ld      e, l                    ; de = 2v
        add     hl, hl                  ; 4v
        add     hl, hl                  ; 8v
        add     hl, de                  ; 10v
        ex      de, hl                  ; de = 10v
        pop     hl
        ld      a, (hl)
        sub     '0'
        add     a, e
        ld      e, a
        jp      nc, pn_adv
        inc     d
pn_adv:
        inc     hl
        jp      pn_lp
pn_done:
        ld      (num_val), de
        or      a
        ret
pn_bad:
        scf
        ret

; ---------------------------------------------------------------
; input streaming
; ---------------------------------------------------------------
; operand_begin: reset the per-operand state machine.
; Sets submode and the counters from the options.
;   HEAD: 0 plain lines, 1 plain bytes,
;         2 delay lines, 3 delay bytes, 4 emit all,
;         5 discard (zero quota)
;   TAIL: 0 keep lines, 1 keep bytes (ring),
;         2 skip lines, 3 skip bytes, 5 discard
;   SORT: 6 accumulate
operand_begin:
        xor     a
        ld      (done_flag), a
        ld      (at_line_start), a
        inc     a
        ld      (at_line_start), a
        ld      hl, 0
        ld      (buf_len), hl
        ld      (buf_lines), hl
        ld      (ring_start), hl
        ld      (ring_count), hl
        ld      (ring_w), hl
        ld      (total_bytes), hl
        ld      hl, (num_val)
        ld      (remain), hl
        IF      FMODE = 2
        ld      a, 6
        ld      (submode), a
        ret
        ENDIF
        IF      FMODE = 0
        ld      a, (num_sign)
        cp      2
        jp      z, ob_head_delay
        ld      hl, (num_val)
        ld      a, h
        or      l
        jp      z, ob_discard           ; -n 0 / -c 0
        ld      a, (byte_mode)
        ld      (submode), a            ; 0 lines / 1 bytes
        ret
ob_head_delay:
        ld      hl, (num_val)
        ld      a, h
        or      l
        jp      z, ob_all               ; -n -0: everything
        ld      a, (byte_mode)
        add     a, 2
        ld      (submode), a            ; 2 lines / 3 bytes
        ld      hl, DELAY
        ld      (work_base), hl
        ld      hl, DELAYCAP
        ld      (work_cap), hl
        ld      hl, 4096                ; -o buffer shrinks
        ld      (out_cap), hl
        call    ring_setup
        ret
ob_all:
        ld      a, 4
        ld      (submode), a
        ret
        ENDIF
        IF      FMODE = 1
        ld      a, (num_sign)
        cp      1
        jp      z, ob_tail_skip
        ld      hl, (num_val)
        ld      a, h
        or      l
        jp      z, ob_discard           ; -n 0 / -c 0
        ld      a, (byte_mode)
        ld      (submode), a            ; 0 lines / 1 bytes
        ld      a, (out_file)
        or      a
        jp      nz, ob_tail_o
        ld      hl, WORK
        ld      (work_base), hl
        ld      hl, WORKCAP
        ld      (work_cap), hl
        jp      ob_tail_ring
ob_tail_o:
        ; -o output buffers at OUTBUF, so the retained
        ; tail moves up (5120) and output caps at 4096
        ld      hl, DELAY
        ld      (work_base), hl
        ld      hl, DELAYCAP
        ld      (work_cap), hl
        ld      hl, 4096
        ld      (out_cap), hl
ob_tail_ring:
        call    ring_setup
        ret
ob_tail_skip:
        ld      hl, (num_val)
        ld      a, h
        or      l
        jp      z, ob_all2              ; +0: everything
        dec     hl                      ; skip N-1
        ld      (remain), hl
        ld      a, h
        or      l
        jp      z, ob_all2              ; +1: everything
        ld      a, (byte_mode)
        add     a, 2
        ld      (submode), a            ; 2 lines / 3 bytes
        ret
ob_all2:
        ld      a, 4
        ld      (submode), a
        ret
        ENDIF
ob_discard:
        ld      a, 5
        ld      (submode), a
        ret

; ring_setup: ring_cap = min(num_val, work_cap)
ring_setup:
        ld      hl, (num_val)
        ld      de, (work_cap)
        or      a
        sbc     hl, de
        jp      c, rs_num               ; num < cap
        ld      hl, (work_cap)
        ld      (ring_cap), hl
        ret
rs_num:
        ld      hl, (num_val)
        ld      (ring_cap), hl
        ret

; operand_end: flush retained state (TAIL keep forms).
operand_end:
        IF      FMODE = 1
        ld      a, (submode)
        or      a
        jp      z, oe_lines
        cp      1
        ret     nz
        jp      ring_flush
oe_lines:
        ld      hl, (work_base)
        ld      de, (buf_len)
        jp      emit_range
        ELSE
        ret
        ENDIF

; process_file: (cur_name) streamed through CFIO.
; carry = open failure.
process_file:
        call    operand_begin
        ld      hl, (cur_name)
        ld      a, 'r'
        call    CFIO_BASE + 4
        ret     c
        ld      a, (submode)
        cp      5
        jp      z, pf_close             ; zero quota: check only
pf_lp:
        call    CFIO_BASE + 10          ; getc, HL = byte/-1
        ld      a, h
        cp      0ffh
        jp      z, pf_eof
        ld      a, l
        call    feed_byte
        ld      a, (done_flag)
        or      a
        jp      nz, pf_close
        jp      pf_lp
pf_eof:
        IF      FMODE = 2
        call    sort_eof                ; commit partial line
        ENDIF
pf_close:
        call    CFIO_BASE + 7           ; close
        call    operand_end
        or      a
        ret

; process_keyboard: GETLIN lines until an empty line;
; each line fed with one trailing LF.
process_keyboard:
        call    operand_begin
        ld      a, (submode)
        cp      5
        ret     z                       ; zero quota: no reading
pk_lp:
        ld      hl, linebuf
        ld      b, 255
        call    C_GETLIN
        or      a
        jp      z, pk_eof               ; empty line: EOF
        ld      hl, linebuf
pk_chars:
        ld      a, (hl)
        or      a
        jp      z, pk_lf
        push    hl
        call    feed_byte
        pop     hl
        ld      a, (done_flag)
        or      a
        ret     nz
        inc     hl
        jp      pk_chars
pk_lf:
        ld      a, 10
        call    feed_byte
        ld      a, (done_flag)
        or      a
        ret     nz
        jp      pk_lp
pk_eof:
        IF      FMODE = 2
        call    sort_eof
        ENDIF
        jp      operand_end

; ---------------------------------------------------------------
; feed state machines: A = one input byte
; ---------------------------------------------------------------
feed_byte:
        ld      (cur_byte), a
        ld      a, (submode)
        or      a
        jp      z, fb_0
        cp      1
        jp      z, fb_1
        cp      2
        jp      z, fb_2
        cp      3
        jp      z, fb_3
        cp      4
        jp      z, fb_emit              ; emit all
        cp      5
        ret     z                       ; discard
        IF      FMODE = 2
        jp      sort_feed
        ELSE
        ret
        ENDIF
fb_emit:
        ld      a, (cur_byte)
        jp      out_char
fb_0:
        IF      FMODE = 0
        ; HEAD plain lines: emit, count LF down
        ld      a, (cur_byte)
        call    out_char
        ld      a, (cur_byte)
        cp      10
        ret     nz
        jp      dec_remain_done
        ELSE
        ; TAIL keep lines: append; eager drop so the
        ; buffer holds at most N-1 completed lines
        ; plus the partial line in progress
        ld      a, (at_line_start)
        or      a
        jp      z, fb0_app
        xor     a
        ld      (at_line_start), a
        ld      hl, (buf_lines)
        ld      de, (num_val)
        or      a
        sbc     hl, de
        jp      c, fb0_app              ; lines < N: keep
        call    drop_oldest_line        ; lines = N: drop one
fb0_app:
        ld      a, (cur_byte)
        call    work_append
        ld      a, (cur_byte)
        cp      10
        ret     nz
        ld      hl, (buf_lines)
        inc     hl
        ld      (buf_lines), hl
        ld      a, 1
        ld      (at_line_start), a
        ret
        ENDIF
fb_1:
        IF      FMODE = 0
        ; HEAD plain bytes
        ld      a, (cur_byte)
        call    out_char
        jp      dec_remain_done
        ELSE
        ; TAIL keep bytes: ring of the last N
        ld      hl, (total_bytes)
        inc     hl
        ld      (total_bytes), hl
        ld      de, (work_cap)
        or      a
        sbc     hl, de
        jp      c, fb1_ring              ; total <= cap
        jp      z, fb1_ring
        ld      hl, (num_val)           ; total > cap:
        ld      de, (work_cap)
        or      a
        sbc     hl, de
        jp      c, fb1_ring             ; N < cap: ring holds N
        jp      z, fb1_ring
        ld      hl, msg_toobig          ; retained > cap
        jp      flt_error
fb1_ring:
        ld      a, (cur_byte)
        jp      ring_push
        ENDIF
fb_2:
        IF      FMODE = 0
        ; HEAD delay lines: buffer; emit oldest once
        ; more than K completed lines are held
        ld      a, (cur_byte)
        call    work_append
        ld      a, (cur_byte)
        cp      10
        ret     nz
        ld      hl, (buf_lines)
        inc     hl
        ld      (buf_lines), hl
        ld      de, (num_val)
        or      a
        sbc     hl, de
        ret     c                       ; lines < K
        ret     z                       ; lines = K
        call    emit_oldest_line        ; lines > K
        ld      hl, (buf_lines)
        dec     hl
        ld      (buf_lines), hl
        ret
        ELSE
        ; TAIL skip lines: drop remain LFs, then emit
        ld      a, (cur_byte)
        cp      10
        ret     nz
        call    dec_remain
        ret     nz
        ld      a, 4
        ld      (submode), a
        ret
        ENDIF
fb_3:
        IF      FMODE = 0
        ; HEAD delay bytes: ring; emit the byte that
        ; leaves once K bytes are held
        ld      a, (cur_byte)
        jp      ring_push_delay
        ELSE
        ; TAIL skip bytes
        call    dec_remain
        ret     nz
        ld      a, 4
        ld      (submode), a
        ret
        ENDIF

; dec_remain: remain-- -> Z when it reached zero
dec_remain:
        ld      hl, (remain)
        dec     hl
        ld      (remain), hl
        ld      a, h
        or      l
        ret
; dec_remain_done: HEAD quota reached -> done_flag
dec_remain_done:
        call    dec_remain
        ret     nz
        ld      a, 1
        ld      (done_flag), a
        ret

; work_append: A = byte appended at work_base+buf_len.
; Full buffer is a fatal TOO LARGE (the retained set
; itself exceeds the work area; callers drop eagerly
; whenever dropping is correct).
work_append:
        push    bc
        push    de
        push    hl
        ld      b, a
        ld      hl, (buf_len)
        ld      de, (work_cap)
        or      a
        sbc     hl, de
        jp      nc, wa_full
        ld      hl, (work_base)
        ld      de, (buf_len)
        add     hl, de
        ld      (hl), b
        inc     de
        ld      (buf_len), de
        pop     hl
        pop     de
        pop     bc
        ret
wa_full:
        ld      hl, msg_toobig
        jp      flt_error

; first_line_len: -> HL = bytes of the first line in
; the work buffer including its LF (buf_len when the
; buffer holds no LF)
first_line_len:
        ld      hl, (work_base)
        ld      de, (buf_len)
        ld      bc, 0
fll_lp:
        ld      a, d
        or      e
        jp      z, fll_done
        ld      a, (hl)
        inc     hl
        inc     bc
        dec     de
        cp      10
        jp      nz, fll_lp
fll_done:
        ld      h, b
        ld      l, c
        ret

; drop_oldest_line: remove the first line from the
; work buffer (buf_lines decremented by the caller
; when it counts completed lines; TAIL's eager drop
; decrements here because the count must fall).
drop_oldest_line:
        call    first_line_len
        ld      (drop_len), hl
        IF      FMODE = 1
        ld      hl, (buf_lines)
        dec     hl
        ld      (buf_lines), hl
        ENDIF
        jp      work_drop
; emit_oldest_line: HEAD delay: emit then drop
emit_oldest_line:
        call    first_line_len
        ld      (drop_len), hl
        ex      de, hl
        ld      hl, (work_base)
        call    emit_range
        jp      work_drop
; work_drop: remove (drop_len) bytes from the front
work_drop:
        ld      hl, (buf_len)
        ld      de, (drop_len)
        or      a
        sbc     hl, de
        ld      (buf_len), hl            ; new length
        ld      b, h
        ld      c, l
        ld      a, b
        or      c
        ret     z
        ld      hl, (work_base)
        ld      de, (drop_len)
        add     hl, de                  ; source
        ld      de, (work_base)         ; dest
        ldir
        ret

; emit_range: HL = start, DE = length -> output
emit_range:
        ld      a, d
        or      e
        ret     z
        ld      a, (hl)
        inc     hl
        dec     de
        push    hl
        push    de
        call    out_char
        pop     de
        pop     hl
        jp      emit_range

; ---------------------------------------------------------------
; byte ring (TAIL keep bytes / HEAD delay bytes)
; ---------------------------------------------------------------
; ring_push: A = byte into the ring (oldest lost
; once ring_cap bytes are held)
ring_push:
        push    bc
        push    de
        push    hl
        ld      b, a
        ld      hl, (work_base)
        ld      de, (ring_w)
        add     hl, de
        ld      (hl), b
        ld      hl, (ring_w)
        inc     hl
        ld      de, (ring_cap)
        or      a
        sbc     hl, de
        jp      c, rp_w_ok
        ld      hl, 0
rp_w_ok:
        ld      (ring_w), hl
        ld      hl, (ring_count)
        ld      de, (ring_cap)
        or      a
        sbc     hl, de
        jp      nc, rp_full
        ld      hl, (ring_count)
        inc     hl
        ld      (ring_count), hl
        jp      rp_done
rp_full:
        ld      hl, (ring_start)
        inc     hl
        ld      de, (ring_cap)
        or      a
        sbc     hl, de
        jp      c, rp_s_ok
        ld      hl, 0
rp_s_ok:
        ld      (ring_start), hl
rp_done:
        pop     hl
        pop     de
        pop     bc
        ret

; ring_push_delay: HEAD -c -K. Emit the oldest byte
; once K are held; K beyond the work area with a
; longer input is TOO LARGE.
ring_push_delay:
        ld      (cur_byte), a
        ld      hl, (ring_count)
        ld      de, (num_val)
        or      a
        sbc     hl, de
        jp      c, rpd_push              ; count < K
        jp      z, rpd_emit             ; count = K: emit oldest
        ld      hl, msg_toobig          ; count > K: K > cap
        jp      flt_error
rpd_emit:
        call    ring_oldest             ; A = oldest byte
        call    out_char
rpd_push:
        ld      hl, (ring_count)
        ld      de, (ring_cap)
        or      a
        sbc     hl, de
        jp      c, rpd_go               ; count < cap
        ld      hl, (num_val)
        ld      de, (ring_cap)
        or      a
        sbc     hl, de
        jp      z, rpd_go               ; K = cap: overwrite ok
        ld      hl, msg_toobig          ; K > cap, input longer
        jp      flt_error
rpd_go:
        ld      a, (cur_byte)
        jp      ring_push

; ring_oldest: -> A = byte at ring_start
ring_oldest:
        ld      hl, (work_base)
        ld      de, (ring_start)
        add     hl, de
        ld      a, (hl)
        ret

; ring_flush: TAIL keep bytes: emit ring in order
ring_flush:
        ld      hl, (ring_count)
        ld      a, h
        or      l
        ret     z
        call    ring_oldest
        call    out_char
        ld      hl, (ring_start)
        inc     hl
        ld      de, (ring_cap)
        or      a
        sbc     hl, de
        jp      c, rf_ok
        ld      hl, 0
rf_ok:
        ld      (ring_start), hl
        ld      hl, (ring_count)
        dec     hl
        ld      (ring_count), hl
        jp      ring_flush

        IF      FMODE = 2
; ---------------------------------------------------------------
; SORT accumulation, ordering and output
; ---------------------------------------------------------------
; Lines accumulate in WORK upward; the entry table
; (ptr, len) grows down from WORKEND.  Meeting in
; the middle is TOO LARGE.
sort_init:
        ld      hl, WORK
        ld      (store_ptr), hl
        ld      (cur_start), hl
        ld      hl, WORKEND
        ld      (table_ptr), hl
        ld      hl, 0
        ld      (nlines), hl
        ld      (cur_len), hl
        xor     a
        ld      (check_bad), a
        ret

sort_feed:
        ld      a, (cur_byte)
        cp      10
        jp      z, sort_commit
        ld      hl, (store_ptr)
        ld      de, (table_ptr)
        ld      bc, 4
        add     hl, bc                  ; need entry room too
        or      a
        sbc     hl, de
        jp      nc, sf_full             ; store+4 >= table
        ld      hl, (store_ptr)
        ld      a, (cur_byte)
        ld      (hl), a
        inc     hl
        ld      (store_ptr), hl
        ld      hl, (cur_len)
        inc     hl
        ld      (cur_len), hl
        ret
sf_full:
        ld      hl, msg_toobig
        jp      flt_error

; sort_commit: LF seen: record the current line
sort_commit:
        ld      hl, (table_ptr)
        ld      de, 4
        or      a
        sbc     hl, de
        ld      (table_ptr), hl
        ld      de, (cur_start)
        ld      (hl), e
        inc     hl
        ld      (hl), d
        inc     hl
        ld      de, (cur_len)
        ld      (hl), e
        inc     hl
        ld      (hl), d
        ld      hl, (nlines)
        inc     hl
        ld      (nlines), hl
        ld      hl, (store_ptr)
        ld      (cur_start), hl
        ld      hl, 0
        ld      (cur_len), hl
        ret

; sort_eof: commit a final partial line, if any
sort_eof:
        ld      hl, (cur_len)
        ld      a, h
        or      l
        ret     z
        jp      sort_commit

; entry_addr: HL = index -> HL = entry address.
; The table grows down from WORKEND, so index 0
; (the first line read) is the highest entry.
entry_addr:
        push    de
        ex      de, hl                  ; de = index
        ld      hl, (nlines)
        dec     hl
        or      a
        sbc     hl, de                  ; nlines-1-index
        add     hl, hl
        add     hl, hl                  ; * 4
        ld      de, (table_ptr)
        add     hl, de
        pop     de
        ret

; load_entry: HL = index, DE = dest (4 bytes)
load_entry:
        push    de
        call    entry_addr
        pop     de
        ld      bc, 4
        ldir
        ret

; sort_finish: check, or sort then output
sort_finish:
        ld      a, (opt_check)
        or      a
        jp      nz, sf_check
        call    sort_entries
        jp      sort_output
sf_check:
        ld      hl, 0
        ld      (idx_i), hl
sfc_lp:
        ld      hl, (idx_i)
        inc     hl
        ld      de, (nlines)
        or      a
        sbc     hl, de
        ret     nc                      ; i+1 >= nlines: done
        ld      hl, (idx_i)
        ld      de, ent_a
        call    load_entry
        ld      hl, (idx_i)
        inc     hl
        ld      de, ent_b
        call    load_entry
        call    cmp_entries             ; A = -1/0/1
        cp      1
        jp      nz, sfc_next
        ld      a, 1
        ld      (check_bad), a
        ret
sfc_next:
        ld      hl, (idx_i)
        inc     hl
        ld      (idx_i), hl
        jp      sfc_lp

; sort_entries: stable insertion sort of the table
sort_entries:
        ld      hl, 1
        ld      (idx_i), hl
se_outer:
        ld      hl, (idx_i)
        ld      de, (nlines)
        or      a
        sbc     hl, de
        ret     nc                      ; i >= nlines
        ld      hl, (idx_i)
        ld      de, ent_key
        call    load_entry
        ld      hl, (idx_i)
        ld      (idx_j), hl             ; j = i (slot)
se_inner:
        ld      hl, (idx_j)
        ld      a, h
        or      l
        jp      z, se_place             ; j = 0
        dec     hl
        ld      de, ent_a
        call    load_entry              ; ent_a = entry[j-1]
        ld      hl, ent_key
        ld      de, ent_b
        ld      bc, 4
        ldir                            ; ent_b = key
        call    cmp_entries
        cp      1
        jp      nz, se_place            ; entry[j-1] <= key
        ; shift entry[j-1] up to entry[j]
        ld      hl, (idx_j)
        dec     hl
        call    entry_addr
        push    hl
        ld      hl, (idx_j)
        call    entry_addr
        ex      de, hl
        pop     hl
        ld      bc, 4
        ldir
        ld      hl, (idx_j)
        dec     hl
        ld      (idx_j), hl
        jp      se_inner
se_place:
        ld      hl, (idx_j)
        call    entry_addr
        ex      de, hl
        ld      hl, ent_key
        ld      bc, 4
        ldir
        ld      hl, (idx_i)
        inc     hl
        ld      (idx_i), hl
        jp      se_outer

; sort_output: emit entries in order; -u skips
; key-equal repeats.  -o writes directly (inputs
; are closed, the store is the output).
sort_output:
        ld      a, (out_file)
        or      a
        jp      z, so_go
        call    open_direct
so_go:
        ld      hl, 0
        ld      (idx_i), hl
        xor     a
        ld      (have_prev), a
so_lp:
        ld      hl, (idx_i)
        ld      de, (nlines)
        or      a
        sbc     hl, de
        jp      nc, so_done
        ld      hl, (idx_i)
        ld      de, ent_b
        call    load_entry
        ld      a, (opt_u)
        or      a
        jp      z, so_emit
        ld      a, (have_prev)
        or      a
        jp      z, so_emit
        call    cmp_entries             ; ent_a=prev, ent_b=cur
        ld      a, (key_eq)
        or      a
        jp      nz, so_skip             ; same key: unique
so_emit:
        ld      hl, ent_b
        ld      de, ent_a
        ld      bc, 4
        ldir                            ; prev = cur
        ld      a, 1
        ld      (have_prev), a
        ld      hl, (ent_b)             ; ptr
        ld      de, (ent_b + 2)         ; len
        call    emit_range
        ld      a, 10
        call    out_char
so_skip:
        ld      hl, (idx_i)
        inc     hl
        ld      (idx_i), hl
        jp      so_lp
so_done:
        ld      a, (out_mode)
        cp      2
        ret     nz
        jp      close_direct

; cmp_entries: ent_a vs ent_b -> A = -1 / 0 / 1
; (full order, -r applied), key_eq = key equality
cmp_entries:
        xor     a
        ld      (key_eq), a
        ld      a, (opt_num)
        or      a
        jp      nz, ce_num
        call    cmp_lex_key
        jp      ce_key_done
ce_num:
        call    cmp_num_key
ce_key_done:
        ld      (cmp_res), a
        or      a
        jp      nz, ce_sign
        ld      a, 1
        ld      (key_eq), a
        ; last-resort whole-line byte compare
        ld      hl, (ent_a)
        ld      (ka_ptr), hl
        ld      hl, (ent_a + 2)
        ld      (ka_len), hl
        ld      hl, (ent_b)
        ld      (kb_ptr), hl
        ld      hl, (ent_b + 2)
        ld      (kb_len), hl
        xor     a
        ld      (cmp_fold), a
        call    cmp_bytes
        ld      (cmp_res), a
ce_sign:
        ld      a, (opt_r)
        or      a
        jp      z, ce_ret
        ld      a, (cmp_res)
        neg
        ld      (cmp_res), a
ce_ret:
        ld      a, (cmp_res)
        ret

; cmp_lex_key: key = line (leading blanks skipped
; with -b), folded with -f
cmp_lex_key:
        ld      hl, (ent_a)
        ld      de, (ent_a + 2)
        call    skip_blanks
        ld      (ka_ptr), hl
        ld      (ka_len), de
        ld      hl, (ent_b)
        ld      de, (ent_b + 2)
        call    skip_blanks
        ld      (kb_ptr), hl
        ld      (kb_len), de
        ld      a, (opt_f)
        ld      (cmp_fold), a
        jp      cmp_bytes

; skip_blanks: HL/DE = ptr/len -> trimmed when -b
skip_blanks:
        ld      a, (opt_b)
        or      a
        ret     z
sb_lp:
        ld      a, d
        or      e
        ret     z
        ld      a, (hl)
        cp      ' '
        jp      z, sb_adv
        cp      9
        ret     nz
sb_adv:
        inc     hl
        dec     de
        jp      sb_lp

; cmp_bytes: ka vs kb -> A = -1 / 0 / 1
cmp_bytes:
cb_lp:
        ld      hl, (ka_len)
        ld      a, h
        or      l
        jp      z, cb_a_end
        ld      hl, (kb_len)
        ld      a, h
        or      l
        jp      z, cb_gt                 ; b ended, a longer
        ld      hl, (ka_ptr)
        ld      a, (hl)
        call    fold_a
        ld      b, a
        ld      hl, (kb_ptr)
        ld      a, (hl)
        call    fold_a
        cp      b
        jp      c, cb_gt                ; b < a
        jp      nz, cb_lt               ; b > a
        ld      hl, (ka_ptr)
        inc     hl
        ld      (ka_ptr), hl
        ld      hl, (kb_ptr)
        inc     hl
        ld      (kb_ptr), hl
        ld      hl, (ka_len)
        dec     hl
        ld      (ka_len), hl
        ld      hl, (kb_len)
        dec     hl
        ld      (kb_len), hl
        jp      cb_lp
cb_a_end:
        ld      hl, (kb_len)
        ld      a, h
        or      l
        jp      z, cb_eq
cb_lt:
        ld      a, -1
        ret
cb_gt:
        ld      a, 1
        ret
cb_eq:
        xor     a
        ret

; fold_a: A folded to lower case when cmp_fold
fold_a:
        push    bc
        ld      b, a
        ld      a, (cmp_fold)
        or      a
        ld      a, b
        pop     bc
        ret     z
        cp      'A'
        ret     c
        cp      'Z' + 1
        ret     nc
        add     a, 32
        ret

; cmp_num_key: leading-integer key compare
cmp_num_key:
        ld      hl, (ent_a)
        ld      de, (ent_a + 2)
        ld      bc, num_a
        call    parse_key_num
        ld      hl, (ent_b)
        ld      de, (ent_b + 2)
        ld      bc, num_b
        call    parse_key_num
        ld      a, (num_a)              ; sign -1/0/1
        ld      hl, num_b
        cp      (hl)
        jp      z, cn_mag
        ; signed compare: -1 < 0 < 1; as unsigned
        ; bytes 0FFh sorts high, so map via +1
        add     a, 1
        ld      b, a
        ld      a, (num_b)
        add     a, 1
        cp      b
        jp      c, cn_gt                ; b < a
        jp      cn_lt
cn_mag:
        ld      a, (num_a)
        or      a
        jp      z, cn_eq                ; both zero
        ld      hl, (num_a + 3)         ; digit counts
        ld      de, (num_b + 3)
        or      a
        sbc     hl, de
        jp      c, cn_shorter
        jp      nz, cn_longer
        ; same count: lex compare of digit strings
        ld      hl, (num_a + 1)
        ld      (ka_ptr), hl
        ld      hl, (num_a + 3)
        ld      (ka_len), hl
        ld      hl, (num_b + 1)
        ld      (kb_ptr), hl
        ld      hl, (num_b + 3)
        ld      (kb_len), hl
        xor     a
        ld      (cmp_fold), a
        call    cmp_bytes
        or      a
        jp      z, cn_eq
        ld      b, a
        ld      a, (num_a)
        cp      -1
        ld      a, b
        ret     nz                      ; positive: as-is
        neg                             ; negative: invert
        ret
cn_shorter:
        ld      a, (num_a)
        cp      -1
        jp      z, cn_gt                ; -5 > -55
        jp      cn_lt
cn_longer:
        ld      a, (num_a)
        cp      -1
        jp      z, cn_lt
        jp      cn_gt
cn_lt:
        ld      a, -1
        ret
cn_gt:
        ld      a, 1
        ret
cn_eq:
        xor     a
        ret

; parse_key_num: HL/DE = line, BC = dest record
; (sign byte, digit ptr word, digit count word).
; Blanks, optional sign, digits; leading zeros
; stripped; no digits or all zeros -> sign 0.
parse_key_num:
        ld      (pk_dest), bc
        ld      a, 1
        ld      (pk_sign), a
pkn_blanks:
        ld      a, d
        or      e
        jp      z, pkn_none
        ld      a, (hl)
        cp      ' '
        jp      z, pkn_badv
        cp      9
        jp      nz, pkn_sign
pkn_badv:
        inc     hl
        dec     de
        jp      pkn_blanks
pkn_sign:
        cp      '-'
        jp      nz, pkn_plus
        ld      a, -1
        ld      (pk_sign), a
        inc     hl
        dec     de
        jp      pkn_digits
pkn_plus:
        cp      '+'
        jp      nz, pkn_digits
        inc     hl
        dec     de
pkn_digits:
        ld      (pk_ptr), hl
        ld      bc, 0                   ; digit count
pkn_dlp:
        ld      a, d
        or      e
        jp      z, pkn_strip
        ld      a, (hl)
        call    is_digit
        jp      nz, pkn_strip
        inc     hl
        dec     de
        inc     bc
        jp      pkn_dlp
pkn_strip:
        ld      a, b
        or      c
        jp      z, pkn_none
        ld      hl, (pk_ptr)
pkn_zlp:
        ld      a, b
        or      c
        jp      z, pkn_none             ; all zeros
        ld      a, (hl)
        cp      '0'
        jp      nz, pkn_store
        inc     hl
        dec     bc
        jp      pkn_zlp
pkn_store:
        ld      (pk_ptr), hl
        ld      (pk_cnt), bc
        ld      hl, (pk_dest)
        ld      a, (pk_sign)
        ld      (hl), a
        inc     hl
        ld      de, (pk_ptr)
        ld      (hl), e
        inc     hl
        ld      (hl), d
        inc     hl
        ld      de, (pk_cnt)
        ld      (hl), e
        inc     hl
        ld      (hl), d
        ret
pkn_none:
        ld      hl, (pk_dest)
        xor     a
        ld      (hl), a                 ; sign 0
        inc     hl
        ld      (hl), a
        inc     hl
        ld      (hl), a
        inc     hl
        ld      (hl), a
        inc     hl
        ld      (hl), a
        ret
        ENDIF

; ---------------------------------------------------------------
; output layer
; ---------------------------------------------------------------
; open_direct: -o file opened for direct putc output
; (TAIL keep flush / SORT output; inputs closed).
open_direct:
        ld      hl, (arg_output)
        ld      a, 'w'
        call    CFIO_BASE + 4
        jp      c, flt_nooutput
        ld      a, 2
        ld      (out_mode), a
        ret
close_direct:
        call    CFIO_BASE + 7           ; close
        ret     nc
        ld      hl, msg_outerr
        call    C_PRTMSG
        ld      a, 1
        jp      set_exit

; out_char: A = byte to the output.  Screen mode
; shows LF as CR+LF unless CR preceded it; buffered
; and direct modes pass bytes exactly.
out_char:
        push    bc
        push    de
        push    hl
        ld      b, a
        ld      a, (out_file)
        or      a
        jp      nz, oc_file
        ld      a, b
        cp      10
        jp      nz, oc_scr
        ld      a, (prev_cr)
        or      a
        jp      nz, oc_lf
        ld      a, 13
        call    C_CONOUT
oc_lf:
        ld      a, 10
        call    C_CONOUT
        xor     a
        ld      (prev_cr), a
        jp      oc_done
oc_scr:
        ld      a, b
        call    C_CONOUT
        ld      a, b
        cp      13
        jp      nz, oc_clr
        ld      a, 1
        ld      (prev_cr), a
        jp      oc_done
oc_clr:
        xor     a
        ld      (prev_cr), a
        jp      oc_done
oc_file:
        ld      a, (out_mode)
        cp      2
        jp      z, oc_direct
        ld      hl, (out_ptr)
        ld      (hl), b
        inc     hl
        ld      (out_ptr), hl
        ld      de, OUTBUF
        or      a
        sbc     hl, de                 ; buffered length
        ld      de, (out_cap)
        or      a
        sbc     hl, de
        jp      c, oc_done              ; length < cap
        jp      z, oc_done              ; length = cap: full
        ld      hl, msg_outbig
        jp      flt_error
oc_direct:
        ld      a, b
        call    CFIO_BASE + 13          ; putc
oc_done:
        pop     hl
        pop     de
        pop     bc
        ret

; ---------------------------------------------------------------
; CFIO loading (the TinyAWK pattern, shared with
; sed, grep and wc)
; ---------------------------------------------------------------
cfio_ensure:
        ld      hl, cfe_id
        call    pool_resident           ; ID or legacy magic
        ret     nc                      ; resident
        ld      hl, cfe_id
        call    pool_destr              ; occupant judgement
        ld      (cfe_dflag), a
cfe_load:
        xor     a
        ld      (CFIO_BASE), a
        ld      (CFIO_BASE + 1), a
        xor     a                       ; drive 0 = FD
        ld      hl, DIRBUF
        call    C_MINFO
        ret     c
        ld      a, (DIRBUF + 4)         ; FS1 ver.1?
        cp      3
        jp      nz, cfe_legacy
        ld      a, (DIRBUF + 14)
        and     2
        jp      z, cfe_legacy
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
        jp      z, cfe_lp
        ld      hl, DIRBUF
        ld      b, 16
cfe_lp:
        ld      a, (hl)
        or      a
        jp      z, cfe_nx
        push    hl
        push    bc
        ld      de, cfe_name
        ld      b, 10
cfe_cmp:
        ld      a, (de)
        cp      (hl)
        jp      nz, cfe_dif
        inc     hl
        inc     de
        djnz    cfe_cmp
        pop     bc
        pop     hl
        jp      cfe_fd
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
        jp      c, cfe_blk
        scf
        ret
cfe_fd:
        ld      de, 10
        add     hl, de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)                  ; de = first record
        inc     hl
        ld      c, (hl)
        inc     hl
        ld      b, (hl)                  ; bc = size
cfe_have:
        ld      a, c
        or      a
        ld      a, b
        jp      z, cfe_nc
        inc     a
cfe_nc:
        ld      b, a                    ; b = record count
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
        jp      c, cfe_bad
        ld      a, (cfe_dflag)
        call    pool_apply              ; record destruction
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
; messages and work areas
; ---------------------------------------------------------------
        IF      FMODE = 0
msg_banner:
        db      "HEAD - FIRST LINES", 13, 10, 0
msg_usage:
        db      "USAGE: G 4000 [-N NUM] [-C NUM] [-O OUTPUT] FILE...", 13, 10, 0
msg_errpfx:
        db      "HEAD ERR: ", 0
        ENDIF
        IF      FMODE = 1
msg_banner:
        db      "TAIL - LAST LINES", 13, 10, 0
msg_usage:
        db      "USAGE: G 4000 [-N NUM] [-C NUM] [-O OUTPUT] FILE...", 13, 10, 0
msg_errpfx:
        db      "TAIL ERR: ", 0
        ENDIF
        IF      FMODE = 2
msg_banner:
        db      "SORT - SORT LINES", 13, 10, 0
msg_usage:
        db      "USAGE: G 4000 [-RNUFBC] [-O OUTPUT] FILE...", 13, 10, 0
msg_errpfx:
        db      "SORT ERR: ", 0
        ENDIF
msg_nocfio:
        db      "NO CFIO", 13, 10, 0
msg_nooutput:
        db      "NO OUTPUT", 13, 10, 0
msg_outerr:
        db      "OUTPUT ERROR", 13, 10, 0
msg_fileq:
        db      "FILE? ", 0
msg_outputq:
        db      "OUTPUT? ", 0
msg_toobig:
        db      "TOO LARGE", 0
msg_outbig:
        db      "OUTPUT TOO LARGE", 0

err_sp:         dw      0
out_ptr:        dw      0
out_cap:        dw      0
arg_output:     dw      0
cur_name:       dw      0
inter_name:     dw      0
rw_ptr:         dw      0
num_val:        dw      0
remain:         dw      0
work_base:      dw      WORK
work_cap:       dw      WORKCAP
buf_len:        dw      0
buf_lines:      dw      0
drop_len:       dw      0
ring_cap:       dw      0
ring_start:     dw      0
ring_count:     dw      0
ring_w:         dw      0
total_bytes:    dw      0
arg_idx:        db      0
file_idx:       db      0
file_i:         db      0
nfiles:         db      0
inter_file:     db      0
out_file:       db      0
out_mode:       db      0
missing_flag:   db      0
prev_cr:        db      0
num_sign:       db      0
byte_mode:      db      0
submode:        db      0
done_flag:      db      0
at_line_start:  db      0
cur_byte:       db      0
opt_r:          db      0
opt_u:          db      0
opt_f:          db      0
opt_b:          db      0
opt_check:      db      0
opt_num:        db      0
        IF      FMODE = 2
store_ptr:      dw      0
table_ptr:      dw      0
cur_start:      dw      0
cur_len:        dw      0
nlines:         dw      0
idx_i:          dw      0
idx_j:          dw      0
ka_ptr:         dw      0
ka_len:         dw      0
kb_ptr:         dw      0
kb_len:         dw      0
pk_dest:        dw      0
pk_ptr:         dw      0
pk_cnt:         dw      0
pk_sign:        db      0
cmp_res:        db      0
key_eq:         db      0
cmp_fold:       db      0
have_prev:      db      0
check_bad:      db      0
ent_a:          ds      4
ent_b:          ds      4
ent_key:        ds      4
num_a:          ds      5
num_b:          ds      5
        ENDIF

namebuf2:       ds      48
namebuf3:       ds      32
linebuf:        ds      256
