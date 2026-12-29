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
; Capacities: HEAD/TAIL use the work area
; 0x6000..0x83FF (9216 bytes, clear of the CFIO
; seat 0x9000..0xCFFF and the module seat
; 0xD000; the original 0xC000/0xD000 placement
; sat inside the CFIO seat, and the ring index
; advance stored the sbc difference instead of
; index+1, so byte-ring forms read and wrote
; below the work area - both found 2026-12-30,
; B39);
; TAIL keeps the retained tail there, HEAD's
; delay forms keep the delayed tail at
; 0x7000..0x83FF (5120 bytes), and -o output
; is buffered up to 9216
; bytes (4096 in HEAD delay / TAIL keep forms);
; exceeding it is a fatal TOO LARGE error with
; no output.  SORT (2026-12-26) first sums the
; input sizes when they resolve: small inputs
; sort in RAM (0x6000..0x8DFF, lines plus table),
; large ones sort externally through intermediate
; files .SORTTMP0/.SORTTMP1 in the root of the
; current FD/RD volume (FD0: otherwise), chunked
; runs merged ping-pong; a RAM overflow converts
; mid-stream, so stdin/keyboard/foreign inputs
; work too.  External lines cap at 2048 bytes
; (128 runs); -c checks streaming on large
; inputs.  SORT -o to a regular FD/RD file is an
; ALLOC streaming destination (no 2048-byte CFIO
; staging cap), written after the inputs are
; consumed, so -o to an input name is safe.
; Without a CFIO file on the disk the command
; refuses with NO CFIO and returns to the shell.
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
WORK            equ     06000h
WORKEND         equ     08400h
WORKCAP         equ     WORKEND - WORK
DELAY           equ     07000h
DELAYCAP        equ     WORKEND - DELAY
OUTBUF          equ     06000h
C_DWRITE        equ     IOCS_BASE + 3 * 16
C_RREAD         equ     IOCS_BASE + 3 * 24
C_RWRITE        equ     IOCS_BASE + 3 * 25
CUR_DRV         equ     0e904h
K_NAMEBUF       equ     0e358h
K_FW_LEN        equ     0e909h
K_FW_SEC        equ     0e90bh
K_FW_LOAD       equ     0e920h
; SORT work area: clear of the CFIO seat (9000-CFFF),
; the module seat (D000) and DIRBUF (8E00).  Chunk
; store / merge line buffers at SWORK, run directory
; DIR_A/DIR_B, sector buffers SEC_A/SEC_B/SEC_W.
SWORK           equ     06000h
SWORKEND        equ     08a00h
CHUNKTBL        equ     08200h
DIR_A           equ     08200h
DIR_B           equ     08600h
SEC_A           equ     08a00h
SEC_B           equ     08b00h
SEC_W           equ     08c00h
LINE_A          equ     06000h
LINE_B          equ     06800h
LINE_P          equ     07000h
CHKCUR          equ     07800h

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
        call    sort_presize            ; input sizes first
        call    sort_decide             ; RAM or external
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
        IF      FMODE = 2
        push    hl
        call    sort_abort_cleanup
        pop     hl
        ENDIF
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
        jp      nc, rp_w_wrap
        add     hl, de                  ; undo the sbc
        jp      rp_w_ok
rp_w_wrap:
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
        jp      nc, rp_s_wrap
        add     hl, de                  ; undo the sbc
        jp      rp_s_ok
rp_s_wrap:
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
        jp      nc, rf_wrap
        add     hl, de                  ; undo the sbc
        jp      rf_ok
rf_wrap:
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
        ld      hl, SWORK
        ld      (store_ptr), hl
        ld      (cur_start), hl
        ld      hl, SWORKEND
        ld      (table_ptr), hl
        ld      hl, 0
        ld      (nlines), hl
        ld      (cur_len), hl
        xor     a
        ld      (check_bad), a
        ld      (ext_mode), a
        ld      (chk_stream), a
        ld      (temp_alloc), a
        ld      (o_alloc), a
        ld      (o_cfio), a
        ld      (wr_inhibit), a
        ret

sort_feed:
        ld      a, (chk_stream)
        or      a
        jp      z, sf_notchk
        ld      a, (cur_byte)
        jp      chk_feed
sf_notchk:
        ld      a, (cur_byte)
        cp      10
        jp      z, sort_commit_dispatch
        ld      a, (ext_mode)
        or      a
        jp      nz, ext_feed
        ld      hl, (store_ptr)
        ld      de, (table_ptr)
        ld      bc, 4
        add     hl, bc                  ; need entry room too
        or      a
        sbc     hl, de
        jp      nc, sf_convert          ; RAM full: external
        ld      hl, (store_ptr)
        ld      a, (cur_byte)
        ld      (hl), a
        inc     hl
        ld      (store_ptr), hl
        ld      hl, (cur_len)
        inc     hl
        ld      (cur_len), hl
        ret
sf_convert:
        ld      a, (opt_check)
        or      a
        jp      nz, sf_conv_chk
        call    sort_convert_ext
        jr      sort_feed               ; re-feed the byte
sf_conv_chk:
        call    chk_convert
        jr      sort_feed
; ext_feed: one byte into the current chunk; a line
; over 2048 bytes cannot be merge-compared.
ext_feed:
        ld      hl, (cur_len)
        ld      de, 2048
        or      a
        sbc     hl, de
        jp      nc, sf_full             ; line too long
        ld      hl, (store_ptr)
        ld      de, (table_ptr)
        ld      bc, 5
        add     hl, bc
        or      a
        sbc     hl, de
        jp      c, ef_store
        call    spill_carry             ; spill, keep partial
ef_store:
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
; spill_carry: spill complete lines, keep partial
spill_carry:
        ld      hl, (cur_len)
        ld      (conv_len), hl
        ld      hl, (cur_start)
        ld      (conv_start), hl
        call    spill_chunk
        ld      hl, (conv_start)        ; partial survives
        ld      de, SWORK               ; the spill in place
        ld      bc, (conv_len)
        ld      a, b
        or      c
        jp      z, sc_done
        ldir                            ; dest < src: safe
sc_done:
        ld      hl, SWORK
        ld      (cur_start), hl
        ld      de, (conv_len)
        add     hl, de
        ld      (store_ptr), hl
        ld      hl, (conv_len)
        ld      (cur_len), hl
        ret

; sort_commit_dispatch: LF seen.
sort_commit_dispatch:
        ld      a, (ext_mode)
        or      a
        jp      nz, ext_commit
        ld      hl, (table_ptr)
        ld      de, 4
        or      a
        sbc     hl, de
        ld      de, (store_ptr)
        or      a
        sbc     hl, de
        jp      nc, sort_commit          ; table room exists
        jp      sf_convert              ; re-feed LF after
; ext_commit: record the line, spill a full chunk.
ext_commit:
        ld      hl, (table_ptr)
        ld      de, 4
        or      a
        sbc     hl, de
        ld      de, (store_ptr)
        or      a
        sbc     hl, de
        jp      nc, ec_record
        call    spill_carry
ec_record:
        call    sort_commit
        ld      hl, (store_ptr)
        ld      de, SWORK + 5632
        or      a
        sbc     hl, de
        jp      nc, spill_chunk         ; chunk data full
        ld      hl, (table_ptr)
        ld      de, (store_ptr)
        or      a
        sbc     hl, de
        ld      de, 2056
        or      a
        sbc     hl, de
        jp      c, spill_chunk          ; table crowding
        ret

; sort_commit: record the current line in the table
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
        ld      a, (chk_stream)
        or      a
        jp      z, se_notchk
        ld      hl, (cur_len)
        ld      a, h
        or      l
        ret     z
        jp      chk_commit
se_notchk:
        ld      hl, (cur_len)
        ld      a, h
        or      l
        ret     z
        ld      a, (ext_mode)
        or      a
        jp      nz, ext_commit
        jp      sort_commit_dispatch

; entry_addr: HL = index -> HL = entry address.
; The table grows down, so index 0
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

; sort_finish: check, external merge, or RAM sort
sort_finish:
        ld      a, (chk_stream)
        or      a
        ret     nz                      ; already checked
        ld      a, (opt_check)
        or      a
        jp      nz, check_entries
        ld      a, (ext_mode)
        or      a
        jp      nz, ext_finish
        call    sort_entries
        jp      sort_output
; check_entries: RAM -c over the accumulated table
check_entries:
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
        jr      sfc_lp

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
        jr      se_inner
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
        jr      se_outer

; sort_output: RAM emit in order; -u skips
; key-equal repeats.  -o opens after the inputs
; are consumed, so overwriting an input is safe.
sort_output:
        call    sort_open_output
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
        call    sink_emit
so_skip:
        ld      hl, (idx_i)
        inc     hl
        ld      (idx_i), hl
        jr      so_lp
so_done:
        jp      sort_close_output

; ---------------------------------------------------------------
; SORT external merge (2026-12-26 user instruction:
; keeping every line in RAM is wrong; get the input
; size first, keep small inputs in RAM, and use
; intermediate files for large ones).
;
; Decision: sort_presize sums the operand sizes when
; every operand resolves on an FS2 volume
; (FS2_PATH).  A known total over 11000 bytes starts
; external (or streaming for -c) at once.  Otherwise
; lines accumulate in RAM (SWORK..SWORKEND, clear of
; the CFIO seat and the module seat) and an overflow
; converts to external mid-stream, so stdin /
; keyboard / foreign-format inputs of any size work
; too.  External mode sorts RAM chunks of lines
; (each at most 2048 bytes) into runs appended to
; one intermediate file, then merge-pairs runs
; ping-pong between .SORTTMP0 and .SORTTMP1 in the
; root of the current FD/RD volume (FD0: when the
; current drive is neither), finally merging to the
; screen or -o.  The intermediates are pre-allocated
; and committed at full size (the TISH spool pattern)
; and then read/written as raw sectors, so no FS
; service is held open while merging.  They are
; truncated to empty on exit, success or fatal error.
; -c never needs intermediates: large inputs check
; streaming against the previous line only.
; -o to a regular FD/RD file is an ALLOC streaming
; destination (the DD pattern), so a large result is
; not stopped by the 2048-byte CFIO staging cap;
; other -o targets keep the CFIO stream.
; ---------------------------------------------------------------
F2_MINIMAL      equ     1
        include "src/fs2cons.inc"

upcase:
        cp      'a'
        ret     c
        cp      'z' + 1
        ret     nc
        and     0dfh
        ret

; --- 32-bit helpers (little endian, memory) ---
; copy32: HL = src, DE = dst
copy32:
        ld      bc, 4
        ldir
        ret
; zero32: HL = dst
zero32:
        xor     a
        ld      b, 4
z32_lp:
        ld      (hl), a
        inc     hl
        djnz    z32_lp
        ret
; set32_16: HL = dst, DE = value
set32_16:
        ld      (hl), e
        inc     hl
        ld      (hl), d
        inc     hl
        xor     a
        ld      (hl), a
        inc     hl
        ld      (hl), a
        ret
; add32: (HL) += (DE)
add32:
        or      a
        ld      b, 4
a32_lp:
        ld      a, (de)
        adc     a, (hl)
        ld      (hl), a
        inc     hl
        inc     de
        djnz    a32_lp
        ret
; sub32: (HL) -= (DE)
sub32:
        or      a
        ld      b, 4
s32_lp:
        ld      a, (de)
        ld      c, a
        ld      a, (hl)
        sbc     a, c
        ld      (hl), a
        inc     hl
        inc     de
        djnz    s32_lp
        ret
; cmp32: (HL) vs (DE) -> carry = HL < DE, Z = equal
cmp32:
        push    hl
        push    de
        ld      bc, 3
        add     hl, bc
        ex      de, hl
        add     hl, bc
        ex      de, hl                  ; hl/de at byte 3
        ld      b, 4
c32_lp:
        ld      a, (de)
        cp      (hl)
        jp      nz, c32_ne
        dec     hl
        dec     de
        djnz    c32_lp
        pop     de
        pop     hl
        xor     a                       ; equal: Z, no carry
        ret
c32_ne:
        ccf                             ; carry = HL < DE
        pop     de
        pop     hl
        ret                             ; carry = DE > HL byte
; inc32: (HL)++
inc32:
        inc     (hl)
        ret     nz
        inc     hl
        inc     (hl)
        ret     nz
        inc     hl
        inc     (hl)
        ret     nz
        inc     hl
        inc     (hl)
        ret

; --- raw sector I/O on FD0:/RD0: ---
; sec_io: (io_drv) 0/1, (io_rec), (io_buf),
; A = 0 read / 1 write -> carry = error.
sec_io:
        ld      (io_rw), a
        ld      a, (CUR_DRV)
        ld      (io_savedrv), a
        ld      a, (io_drv)
        or      a
        jp      nz, sio_rd
        ld      de, (io_rec)
        ld      hl, (io_buf)
        ld      a, (io_rw)
        or      a
        jp      nz, sio_dw
        call    C_DREAD
        jr      sio_done
sio_dw:
        call    C_DWRITE
        jr      sio_done
sio_rd:
        ld      (CUR_DRV), a
        ld      de, (io_rec)
        ld      hl, (io_buf)
        ld      a, (io_rw)
        or      a
        jp      nz, sio_rw
        call    C_RREAD
        jr      sio_done
sio_rw:
        call    C_RWRITE
sio_done:
        push    af
        ld      a, (io_savedrv)
        ld      (CUR_DRV), a
        pop     af
        ret

; --- sector writer (temp runs / ALLOC -o) ---
; wr_init: HL = base record, DE = cap32 ptr,
; BC = start offset32 ptr (sector aligned).
wr_init:
        ld      (wr_base), hl
        push    bc
        ld      hl, wr_cap
        ex      de, hl
        call    copy32                  ; wr_cap = (DE)
        pop     hl
        ld      de, wr_off
        call    copy32                  ; wr_off = (BC)
        ld      hl, (wr_off + 1)        ; off >> 8 (low)
        ld      de, (wr_base)
        add     hl, de
        ld      (wr_rec), hl
        ld      hl, 0
        ld      (wr_pos), hl
        ret
; wr_put: A = byte. Preserves BC, DE, HL.
wr_put:
        push    bc
        push    de
        push    hl
        ld      (wr_byte), a
        ld      hl, wr_off
        ld      de, wr_cap
        call    cmp32
        jp      nc, wr_over             ; off >= cap
        ld      hl, SEC_W
        ld      de, (wr_pos)
        add     hl, de
        ld      a, (wr_byte)
        ld      (hl), a
        inc     de
        ld      (wr_pos), de
        ld      hl, wr_off
        call    inc32
        ld      hl, (wr_pos)
        ld      a, h
        or      a
        jp      z, wr_done              ; pos < 256
        call    wr_flush
        jp      c, wr_ioerr
wr_done:
        pop     hl
        pop     de
        pop     bc
        ret
wr_over:
        ld      hl, (wr_err_msg)
        jp      flt_error
wr_ioerr:
        ld      a, (wr_inhibit)
        or      a
        jp      nz, wr_done
        ld      hl, msg_outerr
        jp      flt_error
; wr_flush: write SEC_W at wr_rec, advance.
wr_flush:
        ld      a, (wr_drv)
        ld      (io_drv), a
        ld      hl, (wr_rec)
        ld      (io_rec), hl
        ld      hl, SEC_W
        ld      (io_buf), hl
        ld      a, 1
        call    sec_io
        ret     c
        ld      hl, (wr_rec)
        inc     hl
        ld      (wr_rec), hl
        ld      hl, 0
        ld      (wr_pos), hl
        or      a
        ret
; wr_finish: pad and flush a partial sector.
wr_finish:
        ld      hl, (wr_pos)
        ld      a, h
        or      l
        ret     z
        ld      de, SEC_W
        add     hl, de                  ; pad start
        ld      a, (wr_pos)
        ld      c, a
        xor     a
        sub     c
        ld      b, a
        xor     a
wrf_pad:
        ld      (hl), a
        inc     hl
        djnz    wrf_pad
        jr      wr_flush
; wr_align: finish, round wr_off up to a sector.
wr_align:
        call    wr_finish
        ld      a, (wr_off)
        or      a
        ret     z
        xor     a
        ld      (wr_off), a
        ld      hl, wr_off + 1
        call    inc32
        ld      hl, (wr_off + 1)
        ld      de, (wr_base)
        add     hl, de
        ld      (wr_rec), hl
        ret

; sink_put: A = byte to sink (0 out_char, 1 writer).
; Preserves BC, DE, HL.
sink_put:
        push    af
        ld      a, (sink_mode)
        or      a
        jp      nz, sk_wr
        pop     af
        jp      out_char
sk_wr:
        pop     af
        jp      wr_put
; sink_emit: HL = ptr, DE = len, plus LF.
sink_emit:
        ld      a, d
        or      e
        jp      z, ske_lf
        ld      a, (hl)
        inc     hl
        dec     de
        push    hl
        push    de
        call    sink_put
        pop     de
        pop     hl
        jr      sink_emit
ske_lf:
        ld      a, 10
        jr      sink_put
; sink_emit_u: as sink_emit, with -u against LINE_P
; when (mg_u) is set.  HL = ptr, DE = len (<= 2048).
sink_emit_u:
        ld      (seu_ptr), hl
        ld      (seu_len), de
        ld      a, (mg_u)
        or      a
        jp      z, seu_go
        ld      a, (opt_u)
        or      a
        jp      z, seu_go
        ld      a, (have_prev)
        or      a
        jp      z, seu_go
        ld      hl, LINE_P
        ld      (ent_a), hl
        ld      hl, (len_p)
        ld      (ent_a + 2), hl
        ld      hl, (seu_ptr)
        ld      (ent_b), hl
        ld      hl, (seu_len)
        ld      (ent_b + 2), hl
        call    cmp_entries
        ld      a, (key_eq)
        or      a
        ret     nz                      ; duplicate key
seu_go:
        ld      hl, (seu_ptr)
        ld      de, (seu_len)
        call    sink_emit
        ld      a, (mg_u)
        or      a
        ret     z
        ld      hl, (seu_ptr)
        ld      de, LINE_P
        ld      bc, (seu_len)
        ld      a, b
        or      c
        jp      z, seu_setlen
        ldir
seu_setlen:
        ld      hl, (seu_len)
        ld      (len_p), hl
        ld      a, 1
        ld      (have_prev), a
        ret

; --- run reader ---
; struct: +0 base rec, +2 rem32, +6 pos, +8 buflen,
; +10 buf, +12 next rec, +14 loaded flag
; rd_init: HL = struct, DE = dir entry, BC = buf,
; (rd_base_tmp) = temp base record.
rd_init:
        ld      (rd_cur), hl
        push    de
        push    bc
        ld      hl, (rd_base_tmp)
        ld      de, (rd_cur)
        ex      de, hl
        ld      (hl), e
        inc     hl
        ld      (hl), d
        pop     bc
        ld      hl, (rd_cur)
        ld      de, 10
        add     hl, de
        ld      (hl), c
        inc     hl
        ld      (hl), b
        pop     de                      ; dir entry
        push    de
        ld      hl, (rd_cur)
        ld      bc, 2
        add     hl, bc
        ex      de, hl
        ld      bc, 4
        add     hl, bc                  ; entry len32
        call    copy32                  ; rem = len
        pop     de                      ; entry off32
        ld      a, (de)                 ; pos = off & 255
        ld      hl, (rd_cur)
        ld      bc, 6
        add     hl, bc
        ld      (hl), a
        inc     hl
        ld      (hl), 0
        inc     hl                      ; buflen = 256
        ld      (hl), 0
        inc     hl
        ld      (hl), 1
        inc     de                      ; off >> 8
        ld      a, (de)
        ld      l, a
        inc     de
        ld      a, (de)
        ld      h, a
        ld      de, (rd_base_tmp)
        add     hl, de                  ; rec = base+off>>8
        ex      de, hl
        ld      hl, (rd_cur)
        ld      bc, 12
        add     hl, bc
        ld      (hl), e
        inc     hl
        ld      (hl), d
        inc     hl
        ld      (hl), 0                 ; not loaded
        ret
; rd_getc: HL = struct -> A = byte, carry = EOF.
; Preserves BC, DE, HL.
rd_getc:
        push    bc
        push    de
        push    hl
        ld      (rd_cur), hl
        ld      bc, 2
        add     hl, bc                  ; rem32
        ld      a, (hl)
        inc     hl
        or      (hl)
        inc     hl
        or      (hl)
        inc     hl
        or      (hl)
        jp      z, rdg_eof
        ld      hl, (rd_cur)
        ld      bc, 14
        add     hl, bc
        ld      a, (hl)
        or      a
        jp      nz, rdg_have
        call    rd_refill
        jp      c, rdg_eof
rdg_have:
        ld      hl, (rd_cur)
        ld      bc, 6
        add     hl, bc
        ld      e, (hl)
        inc     hl
        ld      d, (hl)                  ; pos
        ld      hl, (rd_cur)
        ld      bc, 10
        add     hl, bc
        ld      a, (hl)
        inc     hl
        ld      h, (hl)
        ld      l, a                    ; buf
        add     hl, de
        ld      a, (hl)
        ld      (rd_byte), a
        inc     de                      ; pos++
        ld      hl, (rd_cur)
        ld      bc, 6
        add     hl, bc
        ld      (hl), e
        inc     hl
        ld      (hl), d
        ld      a, d
        or      a
        jp      z, rdg_dec               ; pos < 256
        ld      hl, (rd_cur)            ; sector done
        ld      bc, 14
        add     hl, bc
        ld      (hl), 0
        ld      hl, (rd_cur)
        ld      bc, 6
        add     hl, bc
        xor     a
        ld      (hl), a
        inc     hl
        ld      (hl), a
rdg_dec:
        ld      hl, (rd_cur)
        ld      bc, 2
        add     hl, bc
        ld      a, (hl)
        sub     1
        ld      (hl), a
        inc     hl
        ld      a, (hl)
        sbc     a, 0
        ld      (hl), a
        inc     hl
        ld      a, (hl)
        sbc     a, 0
        ld      (hl), a
        inc     hl
        ld      a, (hl)
        sbc     a, 0
        ld      (hl), a
        ld      a, (rd_byte)
        pop     hl
        pop     de
        pop     bc
        or      a
        ret
rdg_eof:
        pop     hl
        pop     de
        pop     bc
        scf
        ret
; rd_refill: read next sector of (rd_cur).
rd_refill:
        ld      a, (temp_drv)
        ld      (io_drv), a
        ld      hl, (rd_cur)
        ld      bc, 12
        add     hl, bc
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      (io_rec), de
        inc     de
        ld      (hl), d
        dec     hl
        ld      (hl), e
        ld      hl, (rd_cur)
        ld      bc, 10
        add     hl, bc
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      (io_buf), de
        xor     a
        call    sec_io
        ret     c
        ld      hl, (rd_cur)
        ld      bc, 14
        add     hl, bc
        ld      (hl), 1
        or      a
        ret
; rd_line: HL = struct, DE = line buffer (2048).
; -> carry = no line; (rd_llen) = length excl LF.
rd_line:
        ld      (rd_cur2), hl
        ld      (rd_lbuf), de
        ld      hl, 0
        ld      (rd_llen), hl
rdl_lp:
        ld      hl, (rd_cur2)
        call    rd_getc
        jp      c, rdl_eof
        cp      10
        jp      z, rdl_done
        ld      hl, (rd_llen)
        ld      de, 2048
        or      a
        sbc     hl, de
        jp      nc, rdl_big              ; llen >= 2048
        ld      hl, (rd_lbuf)
        ld      de, (rd_llen)
        add     hl, de
        ld      (hl), a
        inc     de
        ld      (rd_llen), de
        jr      rdl_lp
rdl_eof:
        ld      hl, (rd_llen)
        ld      a, h
        or      l
        jp      nz, rdl_done
        scf
        ret
rdl_done:
        or      a
        ret
rdl_big:
        ld      hl, msg_toobig
        jp      flt_error

; --- intermediate file allocation ---
; tmp_name_ptr: A = index -> HL = name
tmp_name_ptr:
        or      a
        ld      hl, tmpname0
        ret     z
        ld      hl, tmpname1
        ret
; namebuf_set: HL = name text (no slash) -> NAMEBUF
; space padded 10.  Carry = too long.
namebuf_set:
        ld      de, K_NAMEBUF
        ld      b, 10
        ld      a, ' '
nbs_pad:
        ld      (de), a
        inc     de
        djnz    nbs_pad
        ld      de, K_NAMEBUF
        ld      c, 0
nbs_lp:
        ld      a, (hl)
        or      a
        jp      z, nbs_done
        ld      a, c
        cp      10
        jp      nc, nbs_bad
        ld      a, (hl)
        ld      (de), a
        inc     hl
        inc     de
        inc     c
        jr      nbs_lp
nbs_done:
        ld      a, c
        or      a
        jp      z, nbs_bad
        or      a
        ret
nbs_bad:
        scf
        ret
; alloc_one: A = temp index, HL = sectors.
; -> (alloc_base), carry = failure.  The file is
; committed at the full requested size at once.
alloc_one:
        ld      (alloc_idx), a
        ld      (alloc_sec), hl
        call    tmp_name_ptr
        ld      (alloc_name), hl
        ld      a, (temp_ver1)
        or      a
        jp      nz, ao_v1
        ld      hl, (alloc_name)
        inc     hl                      ; skip '/'
        call    namebuf_set
        ret     c
        ld      a, (CUR_DRV)
        ld      (alloc_savedrv), a
        ld      a, (temp_drv)
        ld      (CUR_DRV), a
        ld      hl, (alloc_sec)
        ld      (K_FW_SEC), hl
        ld      hl, 0
        ld      (K_FW_LOAD), hl
        ld      a, 1                    ; no-reuse
        rst     008h
        db      051h                    ; FS_ALLOC
        jp      c, ao_v0_fail
        ld      (alloc_base), hl
        ld      hl, (alloc_sec)
        or      a
        sbc     hl, de                  ; wanted - reserved
        jp      c, ao_v0_commit         ; reserved > wanted
        jp      z, ao_v0_commit
        ld      hl, 0                   ; short: reclaim
        ld      (K_FW_LEN), hl
        rst     008h
        db      052h                    ; FS_COMMIT
        jr      ao_v0_fail
ao_v0_commit:
        ld      hl, (alloc_sec)
        ld      h, l
        ld      l, 0                    ; sec * 256
        ld      (K_FW_LEN), hl
        rst     008h
        db      052h                    ; FS_COMMIT
        jp      c, ao_v0_fail
        ld      a, (alloc_savedrv)
        ld      (CUR_DRV), a
        or      a
        ret
ao_v0_fail:
        ld      a, (alloc_savedrv)
        ld      (CUR_DRV), a
        scf
        ret
ao_v1:
        ld      hl, (alloc_name)
        ld      a, (temp_drv)
        call    f2_path
        jp      nc, ao_v1_have
        or      a
        jp      nz, ao_fail              ; A = 1: bad path
ao_v1_have:
        ld      a, (F2PB + F2_FLAG)
        and     2
        jp      nz, ao_fail             ; directory
        ld      a, 1                    ; no-reuse
        ld      (F2PB + F2_FLAG), a
        ld      hl, (alloc_sec)
        ld      h, l
        ld      l, 0
        ld      (F2PB + F2_SIZE), hl
        ld      hl, (alloc_sec)
        ld      h, 0
        ld      l, h
        ld      a, (alloc_sec + 1)
        ld      l, a
        ld      (F2PB + F2_SIZE + 2), hl
        ld      hl, 0
        ld      (F2PB + F2_LOAD), hl
        rst     008h
        db      054h                    ; FS2_ALLOC
        jp      c, ao_fail
        ld      hl, (F2PB + F2_START + 2)
        ld      a, h
        or      l
        jp      nz, ao_v1_rebuild
        ld      hl, (F2PB + F2_START)
        ld      (alloc_base), hl
        ld      hl, (alloc_sec)
        ld      h, l
        ld      l, 0
        ld      (F2PB + F2_SIZE), hl
        ld      a, (alloc_sec + 1)
        ld      l, a
        ld      h, 0
        ld      (F2PB + F2_SIZE + 2), hl
        ld      hl, 0
        ld      (F2PB + F2_LOAD), hl
        rst     008h
        db      055h                    ; FS2_COMMIT
        ret     c
        or      a
        ret
ao_v1_rebuild:
        ld      hl, SEC_W
        ld      (F2PB + F2_PTR), hl
        rst     008h
        db      05eh                     ; FS2_REBUILD
ao_fail:
        scf
        ret
; trunc_one: A = temp index. Truncate to empty;
; errors ignored (next no-reuse ALLOC reclaims).
trunc_one:
        ld      (alloc_idx), a
        call    tmp_name_ptr
        ld      (alloc_name), hl
        ld      a, (temp_ver1)
        or      a
        jp      nz, to_v1
        ld      hl, (alloc_name)
        inc     hl
        call    namebuf_set
        ret     c
        ld      a, (CUR_DRV)
        ld      (alloc_savedrv), a
        ld      a, (temp_drv)
        ld      (CUR_DRV), a
        ld      hl, 1
        ld      (K_FW_SEC), hl
        ld      (K_FW_LOAD), hl
        ld      hl, 0
        ld      (K_FW_LOAD), hl
        ld      a, 1
        rst     008h
        db      051h                    ; FS_ALLOC
        jp      c, to_v0_done
        ld      hl, 0
        ld      (K_FW_LEN), hl
        rst     008h
        db      052h                    ; FS_COMMIT
to_v0_done:
        ld      a, (alloc_savedrv)
        ld      (CUR_DRV), a
        ret
to_v1:
        ld      hl, (alloc_name)
        ld      a, (temp_drv)
        call    f2_path
        jp      nc, to_v1_have
        or      a
        ret     nz
to_v1_have:
        ld      a, (F2PB + F2_FLAG)
        and     2
        ret     nz
        ld      a, 1
        ld      (F2PB + F2_FLAG), a
        ld      hl, 256
        ld      (F2PB + F2_SIZE), hl
        ld      hl, 0
        ld      (F2PB + F2_SIZE + 2), hl
        ld      (F2PB + F2_LOAD), hl
        rst     008h
        db      054h                    ; FS2_ALLOC
        ret     c
        ld      hl, 0
        ld      (F2PB + F2_SIZE), hl
        ld      (F2PB + F2_SIZE + 2), hl
        ld      (F2PB + F2_LOAD), hl
        rst     008h
        db      055h                    ; FS2_COMMIT
        ret
tmp_cleanup:
        ld      a, (temp_alloc)
        or      a
        ret     z
        xor     a
        ld      (temp_alloc), a
        xor     a
        call    trunc_one
        ld      a, 1
        jp      trunc_one
; ext_alloc_temps: HL = wanted sectors each.
; Halves down to 16; fatal NO TMP below that.
ext_alloc_temps:
        ld      (tmp_sec), hl
        ld      a, (CUR_DRV)
        cp      2
        jp      c, eat_drv
        xor     a                       ; FD0: fallback
eat_drv:
        ld      (temp_drv), a
        call    f2_is_ver1
        ld      a, 0
        jp      c, eat_ver
        inc     a
eat_ver:
        ld      (temp_ver1), a
        or      a
        jp      nz, eat_try
        ld      hl, (tmp_sec)           ; FS0: 255 max
        ld      de, 256
        or      a
        sbc     hl, de
        jp      c, eat_try
        ld      hl, 255
        ld      (tmp_sec), hl
eat_try:
        xor     a
        ld      hl, (tmp_sec)
        call    alloc_one
        jp      c, eat_halve
        ld      hl, (alloc_base)
        ld      (tmp_base0), hl
        ld      a, 1
        ld      hl, (tmp_sec)
        call    alloc_one
        jp      nc, eat_got
        xor     a
        call    trunc_one
eat_halve:
        ld      hl, (tmp_sec)
        srl     h
        rr      l
        ld      (tmp_sec), hl
        ld      de, 16
        or      a
        sbc     hl, de
        jp      nc, eat_try
        ld      hl, msg_notmp
        jp      flt_error
eat_got:
        ld      hl, (alloc_base)
        ld      (tmp_base1), hl
        ld      a, 1
        ld      (temp_alloc), a
        ld      hl, tmp_cap
        ld      a, (tmp_sec)
        ld      (hl), 0
        inc     hl
        ld      (hl), a
        inc     hl
        ld      a, (tmp_sec + 1)
        ld      (hl), a
        inc     hl
        ld      (hl), 0
        ret

; ext_begin: HL = wanted sectors. External state on.
ext_begin:
        call    ext_alloc_temps
        ld      a, 1
        ld      (ext_mode), a
        xor     a
        ld      (tmp_cur), a
        ld      hl, 0
        ld      (nruns), hl
        ld      hl, tmp_used
        call    zero32
        ld      hl, DIR_A
        ld      (dir_cur), hl
        jr      chunk_reset
chunk_reset:
        ld      hl, SWORK
        ld      (store_ptr), hl
        ld      (cur_start), hl
        ld      hl, CHUNKTBL
        ld      (table_ptr), hl
        ld      hl, 0
        ld      (nlines), hl
        ld      (cur_len), hl
        ret
; tmp_base_cur / other -> HL
tmp_base_cur:
        ld      a, (tmp_cur)
        or      a
        ld      hl, (tmp_base0)
        ret     z
        ld      hl, (tmp_base1)
        ret
tmp_base_other:
        ld      a, (tmp_cur)
        or      a
        ld      hl, (tmp_base1)
        ret     z
        ld      hl, (tmp_base0)
        ret
; dir_entry: HL = dir base, DE = index -> HL entry
dir_entry:
        ex      de, hl
        add     hl, hl
        add     hl, hl
        add     hl, hl                  ; index * 8
        add     hl, de
        ret

; spill_chunk: sort the chunk, append it as a run
; to the current intermediate, reset the chunk.
spill_chunk:
        ld      hl, (nlines)
        ld      a, h
        or      l
        jp      z, chunk_reset
        ld      hl, (nruns)
        ld      de, 128
        or      a
        sbc     hl, de
        jp      nc, sp_toomany
        call    sort_entries
        call    tmp_base_cur
        ld      de, tmp_cap
        ld      bc, tmp_used
        ld      a, (temp_drv)
        ld      (wr_drv), a
        ld      hl, msg_notmp
        ld      (wr_err_msg), hl
        call    tmp_base_cur
        call    wr_init
        ld      hl, wr_off
        ld      de, run_off
        call    copy32                  ; run_off = wr_off
        ld      hl, 0
        ld      (idx_i), hl
sp_lp:
        ld      hl, (idx_i)
        ld      de, (nlines)
        or      a
        sbc     hl, de
        jp      nc, sp_done
        ld      hl, (idx_i)
        ld      de, ent_b
        call    load_entry
        ld      hl, (ent_b)
        ld      de, (ent_b + 2)
        call    sink_emit_wr
        ld      hl, (idx_i)
        inc     hl
        ld      (idx_i), hl
        jr      sp_lp
sp_done:
        ld      hl, wr_off
        ld      de, run_len
        call    copy32                  ; exact run end
        call    wr_align
        ld      hl, wr_off
        ld      de, tmp_used
        call    copy32                  ; tmp_used = aligned
        ld      hl, run_len
        ld      de, run_off
        call    sub32                   ; run_len -= run_off
        ld      hl, (dir_cur)
        ld      de, (nruns)
        call    dir_entry
        ex      de, hl
        ld      hl, run_off
        call    copy32
        ld      hl, (dir_cur)
        ld      de, (nruns)
        call    dir_entry
        ld      bc, 4
        add     hl, bc
        ex      de, hl
        ld      hl, run_len
        call    copy32
        ld      hl, (nruns)
        inc     hl
        ld      (nruns), hl
        jp      chunk_reset
sp_toomany:
        ld      hl, msg_toobig
        jp      flt_error
; sink_emit_wr: HL/DE line + LF through the writer
sink_emit_wr:
        ld      a, 1
        ld      (sink_mode), a
        jp      sink_emit

; merge_core: merge run (mg_i) and, when (mg_two),
; run (mg_i)+1 of (dir_cur) on the current temp to
; the sink; -u when (mg_u).
merge_core:
        call    tmp_base_cur
        ld      (rd_base_tmp), hl
        ld      hl, (dir_cur)
        ld      de, (mg_i)
        call    dir_entry
        ex      de, hl
        ld      hl, rd_a
        ld      bc, SEC_A
        call    rd_init
        ld      a, (mg_two)
        or      a
        jp      z, mg_load_a
        ld      hl, (dir_cur)
        ld      de, (mg_i)
        inc     de
        call    dir_entry
        ex      de, hl
        ld      hl, rd_b
        ld      bc, SEC_B
        call    rd_init
mg_load_a:
        xor     a
        ld      (have_prev), a
        ld      hl, rd_a
        ld      de, LINE_A
        call    rd_line
        ld      a, 1
        jp      nc, mg_a_ok
        xor     a
mg_a_ok:
        ld      (have_a), a
        ld      hl, (rd_llen)
        ld      (len_a), hl
        xor     a
        ld      (have_b), a
        ld      a, (mg_two)
        or      a
        jp      z, mg_lp
        ld      hl, rd_b
        ld      de, LINE_B
        call    rd_line
        ld      a, 1
        jp      nc, mg_b_ok
        xor     a
mg_b_ok:
        ld      (have_b), a
        ld      hl, (rd_llen)
        ld      (len_b), hl
mg_lp:
        ld      a, (have_a)
        or      a
        jp      nz, mg_have_a
        ld      a, (have_b)
        or      a
        ret     z                       ; both done
        jr      mg_take_b
mg_have_a:
        ld      a, (have_b)
        or      a
        jp      z, mg_take_a
        ld      hl, LINE_A
        ld      (ent_a), hl
        ld      hl, (len_a)
        ld      (ent_a + 2), hl
        ld      hl, LINE_B
        ld      (ent_b), hl
        ld      hl, (len_b)
        ld      (ent_b + 2), hl
        call    cmp_entries
        cp      1
        jp      z, mg_take_b            ; A > B
mg_take_a:                              ; A <= B: stable
        ld      hl, LINE_A
        ld      de, (len_a)
        call    sink_emit_u
        ld      hl, rd_a
        ld      de, LINE_A
        call    rd_line
        ld      a, 1
        jp      nc, mg_a2_ok
        xor     a
mg_a2_ok:
        ld      (have_a), a
        ld      hl, (rd_llen)
        ld      (len_a), hl
        jr      mg_lp
mg_take_b:
        ld      hl, LINE_B
        ld      de, (len_b)
        call    sink_emit_u
        ld      hl, rd_b
        ld      de, LINE_B
        call    rd_line
        ld      a, 1
        jp      nc, mg_b2_ok
        xor     a
mg_b2_ok:
        ld      (have_b), a
        ld      hl, (rd_llen)
        ld      (len_b), hl
        jr      mg_lp

; merge_pairs: one pass, dir_cur/tmp_cur ping-pong.
merge_pairs:
        ld      hl, (dir_cur)
        ld      de, DIR_A
        or      a
        sbc     hl, de
        ld      hl, DIR_B
        jp      z, mp_dir
        ld      hl, DIR_A
mp_dir:
        ld      (dir_other), hl
        ld      a, (temp_drv)
        ld      (wr_drv), a
        ld      hl, msg_notmp
        ld      (wr_err_msg), hl
        ld      hl, zero32val
        ld      (mp_zero), hl
        call    tmp_base_other
        ld      de, tmp_cap
        ld      bc, zero32val
        call    wr_init
        ld      a, 1
        ld      (sink_mode), a
        xor     a
        ld      (mg_u), a
        ld      hl, 0
        ld      (mg_i), hl
        ld      (mp_out), hl
mp_lp:
        ld      hl, (mg_i)
        ld      de, (nruns)
        or      a
        sbc     hl, de
        jp      nc, mp_done
        ld      hl, wr_off
        ld      de, run_off
        call    copy32
        ld      hl, (mg_i)
        inc     hl
        ld      de, (nruns)
        or      a
        sbc     hl, de
        ld      a, 1
        jp      c, mp_two
        xor     a
mp_two:
        ld      (mg_two), a
        call    merge_core
        ld      hl, wr_off
        ld      de, run_len
        call    copy32                  ; exact run end
        call    wr_align
        ld      hl, run_len
        ld      de, run_off
        call    sub32
        ld      hl, (dir_other)
        ld      de, (mp_out)
        call    dir_entry
        ex      de, hl
        ld      hl, run_off
        call    copy32
        ld      hl, (dir_other)
        ld      de, (mp_out)
        call    dir_entry
        ld      bc, 4
        add     hl, bc
        ex      de, hl
        ld      hl, run_len
        call    copy32
        ld      hl, (mp_out)
        inc     hl
        ld      (mp_out), hl
        ld      hl, (mg_i)
        inc     hl
        inc     hl
        ld      (mg_i), hl
        jr      mp_lp
mp_done:
        ld      hl, (dir_other)
        ld      (dir_cur), hl
        ld      a, (tmp_cur)
        xor     1
        ld      (tmp_cur), a
        ld      hl, (mp_out)
        ld      (nruns), hl
        ld      hl, wr_off
        ld      de, tmp_used
        call    copy32
        ret

; ext_finish: spill the last chunk, merge down to
; at most two runs, merge to the output, clean up.
ext_finish:
        ld      hl, (cur_len)
        ld      a, h
        or      l
        jp      z, ef_spill
        call    ext_commit
ef_spill:
        ld      hl, (nlines)
        ld      a, h
        or      l
        jp      z, ef_merge
        call    spill_chunk
ef_merge:
        ld      hl, (nruns)
        ld      de, 3
        or      a
        sbc     hl, de
        jp      c, ef_final             ; nruns < 3
        call    merge_pairs
        jr      ef_merge
ef_final:
        call    sort_open_output
        ld      hl, (nruns)
        ld      a, h
        or      l
        jp      z, ef_close
        ld      hl, 0
        ld      (mg_i), hl
        ld      hl, (nruns)
        dec     hl
        ld      a, h
        or      l
        ld      a, 1
        jp      nz, ef_two
        xor     a
ef_two:
        ld      (mg_two), a
        ld      a, 1
        ld      (mg_u), a
        call    merge_core
ef_close:
        call    sort_close_output
        jp      tmp_cleanup

; --- conversion from RAM accumulation ---
; sort_convert_ext: the RAM store filled.  Spill the
; accumulated lines as run 0 and continue external;
; the partial line in progress is carried over.
sort_convert_ext:
        ld      a, (no_ext)
        or      a
        jp      nz, sce_big
        ld      hl, (cur_len)
        ld      de, 2049
        or      a
        sbc     hl, de
        jp      nc, sce_big             ; partial > 2048
        ld      hl, 0
        ld      (idx_i), hl
sce_scan:
        ld      hl, (idx_i)
        ld      de, (nlines)
        or      a
        sbc     hl, de
        jp      nc, sce_ok
        ld      hl, (idx_i)
        ld      de, ent_b
        call    load_entry
        ld      hl, (ent_b + 2)
        ld      de, 2049
        or      a
        sbc     hl, de
        jp      nc, sce_big             ; a line > 2048
        ld      hl, (idx_i)
        inc     hl
        ld      (idx_i), hl
        jr      sce_scan
sce_ok:
        ld      hl, (cur_len)
        ld      (conv_len), hl
        ld      hl, (cur_start)
        ld      (conv_start), hl
        ld      hl, 256
        call    ext_alloc_temps
        ld      a, 1
        ld      (ext_mode), a
        xor     a
        ld      (tmp_cur), a
        ld      hl, 0
        ld      (nruns), hl
        ld      hl, tmp_used
        call    zero32
        ld      hl, DIR_A
        ld      (dir_cur), hl
        call    spill_chunk             ; run 0
        ld      hl, (conv_start)        ; partial in place
        ld      de, SWORK
        ld      bc, (conv_len)
        ld      a, b
        or      c
        jp      z, sce_done
        ldir                            ; dest < src: safe
sce_done:
        ld      hl, SWORK
        ld      (cur_start), hl
        ld      de, (conv_len)
        add     hl, de
        ld      (store_ptr), hl
        ld      hl, (conv_len)
        ld      (cur_len), hl
        ret
sce_big:
        ld      hl, msg_toobig
        jp      flt_error

; --- streaming -c ---
; chk_convert: RAM filled during -c.  Check what is
; accumulated, keep the last line, stream the rest.
chk_convert:
        call    check_entries
        ld      a, 1
        ld      (chk_stream), a
        ld      a, (check_bad)
        or      a
        jp      nz, chc_bad
        ld      hl, (cur_len)
        ld      de, 5633
        or      a
        sbc     hl, de
        jp      nc, sce_big
        xor     a
        ld      (have_prev), a
        ld      hl, (nlines)
        ld      a, h
        or      l
        jp      z, chc_only_partial
        ld      hl, (nlines)
        dec     hl
        ld      de, ent_b
        call    load_entry
        ld      hl, (ent_b + 2)
        ld      de, 6145
        or      a
        sbc     hl, de
        jp      nc, sce_big
        ld      hl, (ent_b + 2)
        ld      (len_p), hl
        ld      hl, (ent_b)             ; prev+partial are
        ld      de, SWORK               ; contiguous in store
        ld      bc, (len_p)
        ld      hl, (cur_len)
        add     hl, bc
        ld      b, h
        ld      c, l
        ld      hl, (ent_b)
        ld      a, b
        or      c
        jp      z, chc_prev
        ldir                            ; dest < src: safe
chc_prev:
        ld      a, 1
        ld      (have_prev), a
        ld      hl, (cur_len)
        ld      a, h
        or      l
        jp      z, chc_done
        ld      hl, SWORK               ; partial src end-1
        ld      de, (len_p)
        add     hl, de
        ld      de, (cur_len)
        add     hl, de
        dec     hl
        ex      de, hl
        ld      hl, CHKCUR              ; partial dst end-1
        ld      bc, (cur_len)
        add     hl, bc
        dec     hl
        ex      de, hl                  ; hl src, de dst
        lddr                            ; backward: safe
chc_done:
        ret
chc_only_partial:
        ld      hl, (cur_start)
        ld      de, CHKCUR
        ld      bc, (cur_len)
        ld      a, b
        or      c
        ret     z
        ld      hl, (cur_start)
        ld      de, (cur_len)
        add     hl, de
        dec     hl
        ex      de, hl
        ld      hl, CHKCUR
        ld      bc, (cur_len)
        add     hl, bc
        dec     hl
        ex      de, hl
        lddr
        ret
chc_bad:
        ld      hl, 0
        ld      (cur_len), hl
        ret
; chk_feed: A = byte (cur_byte already set by caller
; path: sort_feed dispatches with A = cur_byte)
chk_feed:
        cp      10
        jp      z, chk_commit
        ld      a, (check_bad)
        or      a
        ret     nz                      ; discard the rest
        ld      hl, (cur_len)
        ld      de, 5632
        or      a
        sbc     hl, de
        jp      nc, sce_big
        ld      hl, CHKCUR
        ld      de, (cur_len)
        add     hl, de
        ld      a, (cur_byte)
        ld      (hl), a
        inc     de
        ld      (cur_len), de
        ret
chk_commit:
        ld      a, (check_bad)
        or      a
        jp      z, chkc_go
        ld      hl, 0
        ld      (cur_len), hl
        ret
chkc_go:
        ld      a, (have_prev)
        or      a
        jp      z, chkc_copy
        ld      hl, SWORK
        ld      (ent_a), hl
        ld      hl, (len_p)
        ld      (ent_a + 2), hl
        ld      hl, CHKCUR
        ld      (ent_b), hl
        ld      hl, (cur_len)
        ld      (ent_b + 2), hl
        call    cmp_entries
        cp      1
        jp      nz, chkc_copy
        ld      a, 1
        ld      (check_bad), a
chkc_copy:
        ld      hl, CHKCUR
        ld      de, SWORK
        ld      bc, (cur_len)
        ld      a, b
        or      c
        jp      z, chkc_len
        ldir
chkc_len:
        ld      hl, (cur_len)
        ld      (len_p), hl
        ld      hl, 0
        ld      (cur_len), hl
        ld      a, 1
        ld      (have_prev), a
        ret

; --- input size pre-scan ---
; parse_drv: HL = name -> A = drive (0 FD, 1 RD0,
; 2 RD1, 3+ other), HL = rest after any prefix.
parse_drv:
        ld      (pd_name), hl
        ld      a, (hl)
        cp      '/'
        jp      z, pd_slash
        call    upcase
        ld      b, a
        inc     hl
        ld      a, (hl)
        call    upcase
        ld      c, a
        inc     hl
        ld      a, (hl)
        ld      d, a
        inc     hl
        ld      a, (hl)
        cp      ':'
        jp      nz, pd_bare
        inc     hl
        ld      a, b
        cp      'F'
        jp      z, pd_fd
        cp      'R'
        jp      z, pd_rd
        jr      pd_other
pd_fd:
        ld      a, c
        cp      'D'
        jp      nz, pd_other
        ld      a, d
        cp      '0'
        jp      nz, pd_other
        xor     a
        ret
pd_rd:
        ld      a, c
        cp      'D'
        jp      nz, pd_other
        ld      a, d
        cp      '0'
        jp      z, pd_rd0
        cp      '1'
        jp      nz, pd_other
        ld      a, 2
        ret
pd_rd0:
        ld      a, 1
        ret
pd_slash:
        inc     hl
        ld      a, (hl)
        call    upcase
        cp      'D'
        jp      nz, pd_bare2
        inc     hl
        ld      a, (hl)
        call    upcase
        cp      'E'
        jp      nz, pd_bare2
        inc     hl
        ld      a, (hl)
        call    upcase
        cp      'V'
        jp      z, pd_other
pd_bare2:
        ld      hl, (pd_name)
pd_bare:
        ld      hl, (pd_name)
        ld      b, 4
pd_colon:
        ld      a, (hl)
        or      a
        jp      z, pd_cur
        cp      ':'
        jp      z, pd_other
        inc     hl
        djnz    pd_colon
pd_cur:
        ld      hl, (pd_name)
        ld      a, (CUR_DRV)
        ret
pd_other:
        ld      hl, (pd_name)
        ld      a, 3
        ret
; contains_tmp: HL = name -> Z if it names an
; intermediate (.SORTTMPn, any case)
contains_tmp:
        ld      a, (hl)
        or      a
        jp      z, ct_no
        cp      '.'
        jp      nz, ct_adv
        push    hl
        inc     hl
        ld      de, tmpword
ct_cmp:
        ld      a, (de)
        or      a
        jp      z, ct_yes_pop
        ld      b, a
        ld      a, (hl)
        call    upcase
        cp      b
        jp      nz, ct_no_pop
        inc     hl
        inc     de
        jr      ct_cmp
ct_yes_pop:
        pop     hl
        cp      a                       ; Z
        ret
ct_no_pop:
        pop     hl
ct_adv:
        inc     hl
        jr      contains_tmp
ct_no:
        or      1                       ; NZ
        ret
tmpword:
        db      "SORTTMP", 0
; sort_presize: sum operand sizes when resolvable.
sort_presize:
        xor     a
        ld      (size_known), a
        ld      (no_ext), a
        ld      hl, pres_total
        call    zero32
        ld      a, (nfiles)
        or      a
        ret     z                       ; keyboard: unknown
        xor     a
        ld      (pres_i), a
spz_lp:
        ld      a, (pres_i)
        ld      hl, nfiles
        cp      (hl)
        jp      nc, spz_known
        ld      a, (inter_file)
        or      a
        jp      nz, spz_inter
        ld      a, (file_idx)
        ld      hl, pres_i
        add     a, (hl)
        call    arg_nth
        jr      spz_have
spz_inter:
        ld      hl, (inter_name)
spz_have:
        ld      (pres_name), hl
        ld      a, (hl)
        cp      '-'
        jp      nz, spz_notstdin
        inc     hl
        ld      a, (hl)
        or      a
        ret     z                       ; "-": unknown
spz_notstdin:
        ld      hl, (pres_name)
        call    contains_tmp
        jp      nz, spz_size
        ld      a, 1
        ld      (no_ext), a
        ret
spz_size:
        ld      hl, (pres_name)
        call    parse_drv
        cp      3
        ret     nc                      ; other drive
        ld      (pres_drv), a
        call    f2_is_ver1
        ret     c                       ; not FS2: unknown
        ld      hl, (pres_name)
        ld      a, (pres_drv)
        call    f2_path
        jp      nc, spz_exists
        or      a
        ret     nz                      ; bad path: unknown
        jr      spz_next                ; absent: size 0
spz_exists:
        ld      a, (F2PB + F2_FLAG)
        and     2
        ret     nz                      ; directory: unknown
        ld      hl, pres_total
        ld      de, F2PB + F2_SIZE
        call    add32
spz_next:
        ld      hl, pres_i
        inc     (hl)
        jr      spz_lp
spz_known:
        ld      a, 1
        ld      (size_known), a
        ret
; sort_decide: known-large inputs start external
; (or streaming -c) before the first byte is read.
sort_decide:
        ld      a, (no_ext)
        or      a
        ret     nz
        ld      a, (size_known)
        or      a
        ret     z
        ld      hl, pres_total
        ld      de, big_thresh
        call    cmp32
        ret     c                       ; total < thresh
        jp      z, sd_big               ; equal: external
sd_big:
        ld      a, (opt_check)
        or      a
        jp      z, sd_ext
        ld      a, 1
        ld      (chk_stream), a
        xor     a
        ld      (have_prev), a
        ld      hl, 0
        ld      (cur_len), hl
        ret
sd_ext:
        ld      a, (pres_total + 1)     ; sec = total>>8
        ld      l, a
        ld      a, (pres_total + 2)
        ld      h, a
        ld      de, 8
        add     hl, de
        ld      de, 1025
        or      a
        sbc     hl, de
        jp      c, sd_sec
        ld      hl, 1024
        jr      sd_go
sd_sec:
        ld      a, (pres_total + 1)
        ld      l, a
        ld      a, (pres_total + 2)
        ld      h, a
        ld      de, 8
        add     hl, de
sd_go:
        jp      ext_begin
big_thresh:
        dw      11000, 0

; --- -o output opening (ALLOC streaming / CFIO) ---
sort_open_output:
        xor     a
        ld      (sink_mode), a
        ld      (o_alloc), a
        ld      (o_cfio), a
        ld      a, (out_file)
        or      a
        ret     z                       ; screen
        ld      hl, (arg_output)
        call    contains_tmp
        jp      z, soo_noout            ; intermediate name
        ld      hl, (arg_output)
        call    parse_drv
        cp      3
        jp      nc, soo_cfio
        ld      (o_drv), a
        ld      (o_rest), hl
        ld      a, (hl)
        or      a
        jp      z, soo_cfio             ; bare device
        ld      a, (o_drv)
        call    f2_is_ver1
        jp      c, soo_v0
        ; FS2: ALLOC the largest extent (DD pattern)
        ld      hl, (arg_output)
        ld      a, (o_drv)
        call    f2_path
        jp      nc, soo_v1_have
        or      a
        jp      nz, soo_noout
soo_v1_have:
        ld      a, (F2PB + F2_FLAG)
        and     2
        jp      nz, soo_noout           ; directory
        ld      a, 3                    ; no-reuse + max
        ld      (F2PB + F2_FLAG), a
        ld      hl, 0
        ld      (F2PB + F2_LOAD), hl
        ld      (F2PB + F2_SIZE), hl
        ld      (F2PB + F2_SIZE + 2), hl
        rst     008h
        db      054h                    ; FS2_ALLOC
        jp      c, soo_noout
        ld      hl, (F2PB + F2_START + 2)
        ld      a, h
        or      l
        jp      nz, soo_v1_rebuild
        ld      hl, (F2PB + F2_START)
        ld      (o_base), hl
        ld      hl, (F2PB + F2_SIZE + 1)
        ld      (o_sec), hl             ; reserved sectors
        ld      a, 2
        ld      (o_alloc), a
        jr      soo_writer
soo_v1_rebuild:
        ld      hl, SEC_W
        ld      (F2PB + F2_PTR), hl
        rst     008h
        db      05eh                     ; FS2_REBUILD
        jp      soo_noout
soo_v0:
        ld      hl, (o_rest)
        ld      b, 0
soo_v0_scan:
        ld      a, (hl)
        or      a
        jp      z, soo_v0_name
        cp      '/'
        jp      z, soo_cfio
        cp      05ch
        jp      z, soo_cfio
        inc     hl
        inc     b
        ld      a, b
        cp      11
        jp      nc, soo_cfio
        jr      soo_v0_scan
soo_v0_name:
        ld      hl, (o_rest)
        call    namebuf_set
        jp      c, soo_cfio
        ld      a, (CUR_DRV)
        ld      (alloc_savedrv), a
        ld      a, (o_drv)
        ld      (CUR_DRV), a
        ld      hl, 0
        ld      (K_FW_SEC), hl          ; reserve the max
        ld      (K_FW_LOAD), hl
        ld      a, 1
        rst     008h
        db      051h                    ; FS_ALLOC
        jp      c, soo_v0_fail
        ld      (o_base), hl
        ld      (o_sec), de
        ld      a, 1
        ld      (o_alloc), a
        jr      soo_writer
soo_v0_fail:
        ld      a, (alloc_savedrv)
        ld      (CUR_DRV), a
        jr      soo_noout
soo_writer:
        ld      a, (o_drv)
        ld      (wr_drv), a
        ld      hl, msg_outbig
        ld      (wr_err_msg), hl
        ld      hl, o_cap
        ld      a, (o_sec)
        ld      (hl), 0
        inc     hl
        ld      (hl), a
        inc     hl
        ld      a, (o_sec + 1)
        ld      (hl), a
        inc     hl
        ld      (hl), 0
        ld      a, (o_alloc)
        cp      1
        jp      nz, soo_wr_go
        ld      hl, o_cap               ; FS0 len cap
        ld      de, cap65535
        call    cmp32
        jp      c, soo_wr_go
        ld      hl, cap65535
        ld      de, o_cap
        call    copy32
soo_wr_go:
        ld      hl, (o_base)
        ld      de, o_cap
        ld      bc, zero32val
        call    wr_init
        ld      a, 1
        ld      (sink_mode), a
        ret
soo_cfio:
        call    open_direct
        ld      a, 1
        ld      (o_cfio), a
        xor     a
        ld      (sink_mode), a
        ret
soo_noout:
        jp      flt_nooutput
cap65535:
        dw      65535, 0
zero32val:
        dw      0, 0
; sort_close_output: commit ALLOC / close CFIO.
sort_close_output:
        ld      a, (o_alloc)
        or      a
        jp      nz, sco_alloc
        ld      a, (o_cfio)
        or      a
        ret     z
        xor     a
        ld      (o_cfio), a
        call    CFIO_BASE + 7           ; close
        ret     nc
        jr      sco_err
sco_alloc:
        call    wr_finish
        jp      c, sco_err
        call    o_commit
        jp      c, sco_err
        xor     a
        ld      (o_alloc), a
        ret
sco_err:
        xor     a
        ld      (o_alloc), a
        ld      hl, msg_outerr
        call    C_PRTMSG
        ld      a, 1
        ld      (missing_flag), a
        ret
; o_commit: commit the ALLOC -o at wr_off exact.
o_commit:
        ld      a, (o_alloc)
        cp      2
        jp      z, oc_v1
        ld      hl, (wr_off)
        ld      (K_FW_LEN), hl
        ld      hl, 0
        ld      (K_FW_LOAD), hl
        rst     008h
        db      052h                    ; FS_COMMIT
        push    af
        ld      a, (alloc_savedrv)
        ld      (CUR_DRV), a
        pop     af
        ret
oc_v1:
        ld      hl, wr_off
        ld      de, F2PB + F2_SIZE
        call    copy32
        ld      hl, 0
        ld      (F2PB + F2_LOAD), hl
        rst     008h
        db      055h                    ; FS2_COMMIT
        ret
; sort_abort_cleanup: fatal error path (flt_error).
; Commit a partial ALLOC -o, truncate intermediates.
sort_abort_cleanup:
        ld      a, 1
        ld      (wr_inhibit), a
        ld      a, (o_alloc)
        or      a
        jp      z, sac_tmp
        call    wr_finish
        call    o_commit
        xor     a
        ld      (o_alloc), a
sac_tmp:
        jp      tmp_cleanup

; --- external / check state (fixed page below
; DIRBUF, outside the binary; every cell is set
; before use, sort_init resets the mode flags) ---
ext_mode        equ     08d00h
chk_stream      equ     08d01h
no_ext          equ     08d02h
size_known      equ     08d03h
temp_alloc      equ     08d04h
temp_drv        equ     08d05h
temp_ver1       equ     08d06h
tmp_cur         equ     08d07h
sink_mode       equ     08d08h
mg_two          equ     08d09h
mg_u            equ     08d0ah
have_a          equ     08d0bh
have_b          equ     08d0ch
o_alloc         equ     08d0dh
o_cfio          equ     08d0eh
o_drv           equ     08d0fh
pres_i          equ     08d10h
pres_drv        equ     08d11h
wr_drv          equ     08d12h
wr_byte         equ     08d13h
wr_inhibit      equ     08d14h
io_drv          equ     08d15h
io_rw           equ     08d16h
io_savedrv      equ     08d17h
alloc_idx       equ     08d18h
alloc_savedrv   equ     08d19h
rd_byte         equ     08d1ah
tmp_sec         equ     08d1bh
tmp_base0       equ     08d1dh
tmp_base1       equ     08d1fh
nruns           equ     08d21h
dir_cur         equ     08d23h
dir_other       equ     08d25h
mg_i            equ     08d27h
mp_out          equ     08d29h
mp_zero         equ     08d2bh
len_a           equ     08d2dh
len_b           equ     08d2fh
len_p           equ     08d31h
conv_len        equ     08d33h
conv_start      equ     08d9dh
pres_name       equ     08d35h
pd_name         equ     08d37h
o_rest          equ     08d39h
o_base          equ     08d3bh
o_sec           equ     08d3dh
alloc_sec       equ     08d3fh
alloc_base      equ     08d41h
alloc_name      equ     08d43h
wr_base         equ     08d45h
wr_rec          equ     08d47h
wr_pos          equ     08d49h
wr_err_msg      equ     08d4bh
io_rec          equ     08d4dh
io_buf          equ     08d4fh
rd_cur          equ     08d51h
rd_cur2         equ     08d53h
rd_lbuf         equ     08d55h
rd_llen         equ     08d57h
rd_base_tmp     equ     08d59h
seu_ptr         equ     08d5bh
seu_len         equ     08d5dh
pres_total      equ     08d5fh
tmp_used        equ     08d63h
tmp_cap         equ     08d67h
run_off         equ     08d6bh
run_len         equ     08d6fh
wr_cap          equ     08d73h
wr_off          equ     08d77h
o_cap           equ     08d7bh
rd_a            equ     08d7fh
rd_b            equ     08d8eh
tmpname0:
        db      "/.SORTTMP0", 0
tmpname1:
        db      "/.SORTTMP1", 0

; cmp_entries: ent_a vs ent_b -> A = -1 / 0 / 1
; (full order, -r applied), key_eq = key equality
cmp_entries:
        xor     a
        ld      (key_eq), a
        ld      a, (opt_num)
        or      a
        jp      nz, ce_num
        call    cmp_lex_key
        jr      ce_key_done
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
        jr      cmp_bytes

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
        jr      sb_lp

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
        jr      cb_lp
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
        jr      cn_lt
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
        jr      cn_lt
cn_longer:
        ld      a, (num_a)
        cp      -1
        jp      z, cn_lt
        jr      cn_gt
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
        jr      pkn_blanks
pkn_sign:
        cp      '-'
        jp      nz, pkn_plus
        ld      a, -1
        ld      (pk_sign), a
        inc     hl
        dec     de
        jr      pkn_digits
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
        jr      pkn_dlp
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
        jr      pkn_zlp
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
        jr      oc_done
oc_scr:
        ld      a, b
        call    C_CONOUT
        ld      a, b
        cp      13
        jp      nz, oc_clr
        ld      a, 1
        ld      (prev_cr), a
        jr      oc_done
oc_clr:
        xor     a
        ld      (prev_cr), a
        jr      oc_done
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
        ld      a, h
        cp      0ffh
        jp      nz, oc_done
        ld      hl, msg_outerr          ; no silent truncation
        jp      flt_error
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
        ld      a, (DIRBUF + 4)         ; FS2?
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
        jr      cfe_have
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
msg_notmp:
        db      "NO TMP", 0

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

; Input buffers live below DIRBUF, outside the
; binary: SORT's RAM table stops at SWORKEND
; (8A00) so it cannot reach them, and the merge
; sector buffers reuse the linebuf page later.
namebuf2        equ     08b00h
namebuf3        equ     08b30h
linebuf         equ     08a00h
