; cmd_core.inc - core shell commands D/E/M/G (common layer).
; ---------------------------------------------------------------
; D [addr] - dump 128 bytes (hex + ASCII)
; ---------------------------------------------------------------
cmd_dump:
        call    skip_sp
        call    parse_hex               ; de = value, carry if none
        jr      c, cd_use
        ex      de, hl
        ld      (dump_ptr), hl
        ex      de, hl
cd_use:
        ld      hl, (dump_ptr)
        ld      b, 8                    ; 8 lines x 16 bytes
cd_line:
        push    bc
        call    C_HEX16                 ; address (hl preserved)
        ld      a, ':'
        call    C_CONOUT
        ld      a, ' '
        call    C_CONOUT
        push    hl                      ; line start (for ASCII pass)
        ld      b, 16
cd_hex:
        ld      a, (hl)
        inc     hl
        push    hl
        push    bc
        call    C_HEXOUT
        ld      a, ' '
        call    C_CONOUT
        pop     bc
        pop     hl
        djnz    cd_hex
        pop     hl                      ; line start
        ld      b, 16
cd_asc:
        ld      a, (hl)
        inc     hl
        cp      020h
        jr      c, cd_dot
        cp      07fh
        jr      c, cd_ok
cd_dot:
        ld      a, '.'
cd_ok:
        push    hl
        push    bc
        call    C_CONOUT
        pop     bc
        pop     hl
        djnz    cd_asc
        call    C_CRLF
        pop     bc
        djnz    cd_line
        ld      (dump_ptr), hl
        jp      shell_loop

; ---------------------------------------------------------------
; E addr - examine/modify bytes interactively
;   per byte: shows "XXXX: XX " and reads a line:
;   empty = next, hex byte = write + next, "." = quit
; ---------------------------------------------------------------
cmd_exam:
        call    skip_sp
        call    parse_hex
        jp      c, err_exit
        ex      de, hl                  ; hl = address
ce_loop:
        push    hl
        call    C_HEX16
        ld      a, ':'
        call    C_CONOUT
        ld      a, ' '
        call    C_CONOUT
        pop     hl
        push    hl
        ld      a, (hl)
        call    C_HEXOUT
        ld      a, ' '
        call    C_CONOUT
        ld      hl, SUBBUF
        ld      b, 8
        call    C_GETLIN                ; a = length
        pop     hl                      ; hl = address
        or      a
        jr      z, ce_next              ; empty -> next byte
        push    hl
        ld      hl, SUBBUF
        ld      a, (hl)
        cp      '.'
        jr      z, ce_quit
        call    parse_hex
        jr      c, ce_bad
        pop     hl
        ld      a, e
        ld      (hl), a
        jr      ce_next2
ce_bad:
        pop     hl
        jr      ce_loop                 ; re-prompt same address
ce_quit:
        pop     hl
        jp      shell_loop
ce_next:
        inc     hl
        jr      ce_loop
ce_next2:
        inc     hl
        jr      ce_loop

; ---------------------------------------------------------------
; M addr bb [bb ...] - write bytes
; (target pointer kept in BC; parse_hex preserves BC)
; ---------------------------------------------------------------
cmd_mod:
        call    skip_sp
        call    parse_hex
        jp      c, err_exit
        ld      b, d
        ld      c, e                    ; bc = target address
cm_loop:
        call    skip_sp
        ld      a, (hl)
        or      a
        jp      z, shell_loop           ; end of line -> done
        call    parse_hex
        jp      c, err_exit
        ld      a, e
        ld      (bc), a
        inc     bc
        jr      cm_loop

; ---------------------------------------------------------------
; G [addr] [args...] / J [addr] [args...] - call a routine
; (RET returns to the shell). With no address, calls the
; built-in demo routine.
; The text after the address is the launched program's
; command-line arguments (roadmap 82): the launch service
; (SVC_EXEC_ADDR, shellsvc.inc) builds ARGBUF before the
; jump, so the program can read them with the ARGADR
; service (IOCS 32) and the arglib.inc library. The demo
; launch clears the buffer (argc = 0) so no stale arguments
; survive. The front never calls arg_build directly; the
; service owns the argument buffer.
; ---------------------------------------------------------------
cmd_go:
        call    skip_sp
        call    parse_hex
        jr      c, cg_demo
        ex      de, hl                  ; hl = target, de = args text
        IF      DEFINED FRONT_SEPARATE
        ; roadmap 251: 04000h/04003h here is this shell
        ; front itself (restored after every program
        ; return), not the program that ran before -
        ; launching it silently swallowed the arguments
        ; and showed a fresh prompt. Say so explicitly:
        ; the program must be reloaded with R first.
        ld      a, h
        cp      040h
        jr      nz, cg_launch
        ld      a, l
        or      a
        jr      z, cg_front
        cp      3
        jr      nz, cg_launch
cg_front:
        ld      hl, msg_go4000
        call    C_PRTMSG
        jp      shell_loop
cg_launch:
        ENDIF
        call    SVC_EXEC_ADDR           ; launches; the program's
        jp      shell_loop              ; RET returns here

cg_demo:
        xor     a                       ; demo: no arguments
        ld      (ARGBUF), a
        call    demo_g
        jp      shell_loop

demo_g:
        ld      hl, msg_demo
        jp      C_PRTMSG


; ---------------------------------------------------------------
; L [expr...] - embedded Tiny Scheme (ESCM, roadmap 87)
; Loads SCMCORE from the current drive to 09000h (once; a
; resident copy with gate version >= 2 is reused, so
; definitions persist across L sessions until (reinit) or
; a program overwrites the area) and evaluates through the
; gate's eval_print entry (+13), which prints each
; top-level value.  With argument text the text is
; evaluated once and the command returns (roadmap 82
; convention); with no arguments it is a REPL (prompt
; "scm> ", empty line returns to the shell).  The host
; conout vector in the gate header (+16) is pointed at
; IOCS CONOUT so printed values reach the screen.
; NOTE: 09000h..0c7ffh is also the main-memory pool area
; (spec 2.5) and the language hosts' Scheme seat; entering
; L overwrites whatever pool/program data lived there,
; the same price the language runtimes already pay.  The
; 9000H pool header (roadmap 105, spec 2.13) records
; that price: when the load overwrites a different
; recognised occupant (CFIO, EDIS, the TMEM pool), the
; destructive-load flag at 0901ch is set.
; ---------------------------------------------------------------
cmd_scm:
        call    skip_sp
        ld      (scm_args), hl          ; argument text (or NUL)
        call    scm_ensure
        jp      c, shell_loop           ; message already shown
        call    scm2_ensure             ; numeric tower module
        ld      hl, C_CONOUT
        ld      (09010h), hl            ; gate conout vector
        ld      hl, (scm_args)
        ld      a, (hl)
        or      a
        jr      z, scm_repl
        call    scm_eval                ; one-shot (82 form)
        jp      shell_loop
scm_repl:
        ld      hl, msg_scmprm
        call    C_PRTMSG
        ld      hl, LINEBUF
        ld      b, SCRW
        call    C_GETLIN                ; a = length
        or      a
        jp      z, shell_loop           ; empty line: done
        ld      hl, LINEBUF
        call    scm_eval
        jr      scm_repl

; scm_eval: hl = text.  Evaluate+print; on error show
; "ERR xx" (the gate error byte, hex).
scm_eval:
        call    0900dh                  ; gate_eval_print
        ret     nc
        ld      hl, msg_scmerr
        call    C_PRTMSG
        ld      a, (09003h)             ; gate error byte
        call    C_HEXOUT
        jp      C_CRLF

; scm_ensure: make a gate-v2+ SCMCORE resident at 09000h.
; Carry set (with a message shown) when unavailable.
scm_ensure:
        call    scm_check
        ret     nc                      ; resident already
        ld      hl, scm_id
        call    pool_destr              ; occupant judgement
        ld      (scm_dflag), a
        ld      hl, scm_name
        call    parse_name              ; NAMEBUF = "SCMCORE"
        call    SVC_FS_LOAD
        jr      c, scm_none
        call    scm_check
        jr      c, scm_none             ; wrong/old file
        ld      a, (scm_dflag)
        call    pool_apply              ; record destruction
        call    09004h                  ; gate_init
        or      a
        ret
scm_none:
        ld      hl, msg_noscm
        call    C_PRTMSG
        scf
        ret

; scm_check: carry clear iff SCMCORE (pool header ID
; "SCMC" or legacy "SC" magic, spec 2.13) with gate
; version >= 2 sits at 09000h.
scm_check:
        ld      hl, scm_id
        call    pool_resident
        ret     c
        ld      a, (09002h)
        cp      2
        jr      c, scm_bad
        or      a
        ret
scm_bad:
        scf
        ret

; scm2_ensure (SCMCORE v2, gate v8): load the SCMCORE2
; numeric-tower module to its seat at 0c800h and
; register it through gate_module (+77), when the
; resident core is gate v8+ and the file is on the
; current drive.  No file (or an older core) keeps the
; previous behaviour: boxed numbers / float / BigInt
; literals are E_BIG.  The file must carry 0c800h as
; its TOSD load address.  SEAT CONFLICT: 0c800h is
; also the SCI/TBI overlay seat (OVLBASE) -- the
; module and a language overlay cannot be resident at
; once.  Reloading + re-registering on every L entry
; heals an overwritten seat (gate_init clears the
; dispatch pointer, so registration must follow
; scm_ensure); when the file is absent but the seat
; still holds the module from an earlier load, the
; registration is kept, and when the seat no longer
; holds it the dispatch pointer is cleared instead of
; being followed into overlay code.  Never fails the
; L command: carry is ignored by the caller.
scm2_ensure:
        ld      a, (09002h)             ; gate version
        cp      8
        ret     c                       ; old core: no module
        ld      hl, scm2_name
        call    parse_name              ; NAMEBUF = "SCMCORE2"
        call    SVC_FS_LOAD             ; to 0c800h (file header)
        jr      c, scm2_absent
        call    scm2_check
        jr      c, scm2_clr             ; wrong file at the seat
        ld      hl, 0c800h              ; descriptor
        jp      0904dh                  ; gate_module (+77)
scm2_absent:
        call    scm2_check
        ret     nc                      ; still resident: keep
scm2_clr:
        ld      hl, 0
        ld      (09016h), hl            ; +22 num_dispatch = 0
        ret

; scm2_check: carry clear iff the SCMCORE2 descriptor
; ("S2", version 1) sits at 0c800h.
scm2_check:
        ld      hl, 0c800h
        ld      a, (hl)
        cp      'S'
        jr      nz, scm2_no
        inc     hl
        ld      a, (hl)
        cp      '2'
        jr      nz, scm2_no
        inc     hl
        ld      a, (hl)
        dec     a                       ; descriptor version 1
        jr      nz, scm2_no
        or      a
        ret
scm2_no:
        scf
        ret

scm_id:
        db      "SCMC"
scm_dflag:
        db      0
scm_name:
        db      ".SCMCORE", 0
scm2_name:
        db      ".SCMCORE2", 0

        include "src/poolhdr.inc"
msg_scmprm:
        db      "scm> ", 0
msg_scmerr:
        db      "ERR ", 0
msg_noscm:
        db      "NO SCMCORE", 13, 10, 0
