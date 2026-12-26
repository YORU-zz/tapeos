; cmd_core.inc - core shell commands D/G (common layer).
; E/M (examine/modify, byte write) moved to the external
; MON command (src/mon.z80); D + G/J are the minimal
; rescue monitor that stays built in.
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
; G [addr|name] [args...] / J ... - call a routine
; (RET returns to the shell). With no argument, calls
; the built-in demo routine. TMSH TOS specification
; (2026-12-21): a token that is not all hex digits is a
; name - a memory-pool image first, then an MM0: index
; entry (cg_name, cmd_mem.inc; X1 classic only, other
; builds report the name form as an error). An all-hex
; token stays an address, so a pool/MM0: name made only
; of hex digits (FACE) is not reachable by name, the
; same stated limitation as the I command's name form.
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
        ld      (cg_line), hl
        ld      a, (hl)
        or      a
        jp      z, cg_demo              ; no argument: demo
        ; all-hex token = address; anything else = name
        push    hl
cg_scan:
        ld      a, (hl)
        or      a
        jr      z, cg_addr
        cp      ' '
        jr      z, cg_addr
        call    hexval
        jr      c, cg_nameform
        inc     hl
        jr      cg_scan
cg_nameform:
        pop     hl
        IF      DEFINED EXTIOCS
        jp      cg_name                 ; cmd_mem.inc
        ELSE
        jp      err_exit                ; no pool / MM0: here
        ENDIF
cg_addr:
        pop     hl
        call    parse_hex
        IF      DEFINED FRONT_SEPARATE
        jp      c, cg_demo              ; reload block in between
        ELSE
        jr      c, cg_demo
        ENDIF
        ex      de, hl                  ; hl = target, de = args text
        IF      DEFINED FRONT_SEPARATE
        ; roadmap 251: 04000h/04003h here is this shell
        ; front itself (restored after every program
        ; return), not the program that ran before -
        ; launching it silently swallowed the arguments
        ; and showed a fresh prompt. 2026-12-19: the
        ; front restore overwriting the program is why
        ; a second G 4000 could not rerun it (the user
        ; asked whether something was corrupting a
        ; memory block - nothing is; the seat is shared
        ; by design). R now records the last 04000h
        ; program (LASTPROG, common.inc) and G 4000
        ; reloads it and runs it with the new arguments,
        ; so consecutive G works like it does for a
        ; program at any other address - except the
        ; image is fresh from disk, not the mutated
        ; in-memory copy. With no record (or on
        ; PC-8801, which has no record hole) the
        ; guidance stands: it must not claim no R
        ; was done, because an R to any other
        ; address clears the record on purpose
        ; (2026-12-23 guinea-pig screenshot: R FIB
        ; to 8000, then G 4000 blamed a missing R).
        ; The R success line shows the entry.
        ld      a, h
        cp      040h
        jr      nz, cg_launch
        ld      a, l
        or      a
        jr      z, cg_front
        cp      3
        jr      nz, cg_launch
cg_front:
        IF      DEFINED HAS_LASTPROG
        jp      cg_reload               ; hl = entry, de = args
        ELSE
        ld      hl, msg_go4000
        jp      prtmsg_loop
        ENDIF
cg_launch:
        ENDIF
        call    SVC_EXEC_ADDR           ; launches; the program's
        jp      shell_loop              ; RET returns here

        IF      DEFINED FRONT_SEPARATE
        IF      DEFINED HAS_LASTPROG
; ---------------------------------------------------------------
; cg_reload: G 4000/4003 with the front resident. Queue
; "r <token>;<this G line>[;u <saved>][;<rest>]"
; in SEQBUF and re-enter the shell loop, so the reload
; goes through the ordinary R path - flat root load or
; the PATHRUN fallback for FS2 hierarchy disks, where
; programs live in /BIN and a flat NAMEBUF load cannot
; find them (2026-12-21: the 2026-12-19 flat reload
; never fired on root/uni disks, because R there is
; PATHRUN-mediated and cleared the record; PATHRUN now
; records the token itself on a successful 04000h
; load/exec). The record is cleared before queueing:
; a successful R re-records it, a failed R leaves the
; queued G segment to report the entry guidance once
; instead of looping. The current drive is switched
; to the recorded drive and ";u <saved>"
; restores it after the G. SEQBUF holds 48 bytes; a
; queue that does not fit falls back to the entry
; guidance instead of overflowing into ENVST.
; ---------------------------------------------------------------
cg_reload:
        ld      a, (LASTPROG)           ; 'L' of "LP"; every
        cp      'L'                     ; clear path zeroes
        jp      nz, cg_norec            ; this byte
        ld      a, (LASTPROG + 3)       ; token present?
        or      a
        jp      z, cg_norec
        cp      ' '
        jp      z, cg_norec
        ; stage the pending SEQBUF rest in SUBBUF, then
        ; build the queue in SEQBUF
        ld      hl, SEQBUF
        ld      de, SUBBUF
        ld      b, 47
        call    seq_copy
        ld      hl, SEQBUF
        ld      (hl), 'r'
        inc     hl
        ld      (hl), ' '
        inc     hl
        ex      de, hl
        ld      hl, LASTPROG + 3        ; token, <= 10 chars,
        ld      b, 10                   ; space/NUL padded
cg_tok:
        ld      a, (hl)
        cp      021h                    ; space/NUL ends it
        jr      c, cg_tokdone
        call    cg_putc                 ; preserves hl
        jr      c, cg_toolong
        inc     hl
        djnz    cg_tok
cg_tokdone:
        ld      hl, LINEBUF             ; this G line
        call    cg_semi
        jr      c, cg_toolong
        ; ";u <saved drive>" when the drive will change
        ld      a, (LASTPROG + 2)
        ld      hl, cur_drv
        cp      (hl)
        jr      z, cg_old
        ld      hl, cg_utext
        call    cg_semi
        jr      c, cg_toolong
        ld      a, (cur_drv)
        add     a, '0'
        call    cg_putc
        jr      c, cg_toolong
cg_old:
        ld      hl, SUBBUF              ; pending rest (an
        call    cg_semi                 ; empty rest just
        jr      c, cg_toolong           ; leaves a trailing
cg_go:                                  ; ';', harmless)
        ld      a, (LASTPROG + 2)
        ld      (cur_drv), a
        xor     a
        ld      (LASTPROG), a           ; R re-records on
        jp      shell_loop              ; success (above)
cg_toolong:
        ld      hl, SUBBUF              ; restore pending rest
        ld      de, SEQBUF
        ld      b, 47
        call    seq_copy
cg_norec:
        ld      hl, msg_go4000
        jp      prtmsg_loop
; cg_append: append NUL-terminated hl at de (SEQBUF
; build), de ends at the NUL. Carry set when the result
; would pass SEQBUF+47 (the 48-byte buffer, NUL last).
; cg_putc: append the single char in A likewise.
cg_append:
        ld      a, (hl)
        or      a
        ret     z                       ; carry clear
        call    cg_putc                 ; preserves hl
        ret     c
        inc     hl
        jr      cg_append
; SEQBUF is IOCS_BASE+80h on every target, so the
; 48-byte limit is the low byte 0AFh (SEQBUF+47).
cg_putc:
        ld      b, a
        ld      a, e
        cp      0afh
        jr      nc, cg_full             ; only the NUL fits
        ld      a, b
        ld      (de), a
        inc     de
        xor     a
        ld      (de), a
        ret                             ; carry clear (xor)
cg_full:
        scf
        ret
cg_utext:
        db      "u", 0
; cg_semi: append ';' then the NUL-terminated hl.
cg_semi:
        ld      a, ';'
        call    cg_putc                 ; preserves hl
        ret     c
        jp      cg_append

        ENDIF
        ENDIF

; ---------------------------------------------------------------
; lp_record: R-command hook (cmd_media.inc), every build.
; Resolves the effective load address (the R override
; wins over the recorded one) into frd_addr so the R
; success line can show it ("FIB LOADED 8000",
; 2026-12-23: without it the user had no way to know
; the entry but the F listing, and G 4000 then blamed
; a missing R). frd_addr is the override alone when
; the resident-layer lookup misses: a module-format
; (FS2) root file still loads through the compat path,
; whose recorded address no service exposes to the
; front, so 0 there means "unknown" and the success
; line omits the address rather than guessing (a data
; file recorded at 0 reads the same way). TOSR/RREL
; images are not relocated by a load, so the load
; address is the entry (the head stub) either way.
; Separated builds with a LASTPROG hole also record
; name + drive when the effective address is 04000h,
; for a later G 4000 reload; any other load (or a
; lookup failure, which falls into the PATHRUN path)
; clears the record, so a stale program is never
; rerun by mistake (the PATHRUN fallback re-records
; on success, pathrun.z80). Preserves NAMEBUF (the
; begin/find services do) and fr_ovr.
; ---------------------------------------------------------------
lp_record:
        ld      hl, (fr_ovr)
        ld      (frd_addr), hl          ; override / unknown
        call    SVC_FS_BEGIN
        jr      c, lp_clear
        call    SVC_FS_FIND             ; hl = entry
        jr      c, lp_clear
        ld      de, 14
        add     hl, de                  ; entry + 14: load addr
        ld      e, (hl)
        inc     hl
        ld      d, (hl)                 ; de = recorded load
        ld      hl, (fr_ovr)
        ld      a, h
        or      l
        jr      z, lp_addr
        ex      de, hl                  ; de = override
lp_addr:
        ld      (frd_addr), de
        IF      DEFINED FRONT_SEPARATE
        IF      DEFINED HAS_LASTPROG
        ld      hl, 0c000h               ; de == 04000h?
        add     hl, de
        ld      a, h
        or      l
        jr      nz, lp_clear
        ld      hl, NAMEBUF
        ld      de, LASTPROG + 3
        ld      bc, 10
        ldir
        ld      a, (cur_drv)
        ld      (LASTPROG + 2), a
        ld      hl, 'L' + 'P' * 256
        ld      (LASTPROG), hl
        ENDIF
        ENDIF
        ret
lp_clear:
        IF      DEFINED FRONT_SEPARATE
        IF      DEFINED HAS_LASTPROG
        xor     a
        ld      (LASTPROG), a
        ENDIF
        ENDIF
        ret

cg_demo:
        xor     a                       ; demo: no arguments
        ld      (ARGBUF), a
        call    demo_g
        jp      shell_loop

demo_g:
        ld      hl, msg_demo
        jp      C_PRTMSG
cg_line:
        dw      0

; ---------------------------------------------------------------
; C src dst len - range copy (TMSH TOS specification,
; 2026-12-21; the date command that held C is Q now).
; Overlap-safe: a destination inside (src, src+len)
; copies backwards. Length 0 is a no-op. Silent on
; success. No protection: copying over the shell front,
; the kernel or the pool does exactly what it says.
; ---------------------------------------------------------------
cmd_copy_range:
        call    skip_sp
        call    parse_hex               ; de = src
        jp      c, err_exit
        ld      (cc_src), de
        call    skip_sp
        call    parse_hex               ; de = dst
        jp      c, err_exit
        ld      (cc_dst), de
        call    skip_sp
        call    parse_hex               ; de = len
        jp      c, err_exit
        ld      a, d
        or      e
        jp      z, shell_loop           ; len 0: no-op
        ld      (cc_len), de
        ; backward iff src < dst < src + len
        ld      hl, (cc_dst)
        ld      de, (cc_src)
        or      a
        sbc     hl, de                  ; dst - src
        jr      z, cc_fwd               ; same: forward
        jr      c, cc_fwd               ; dst < src: forward
        ld      de, (cc_len)
        or      a
        sbc     hl, de                  ; (dst-src) - len
        jr      nc, cc_fwd              ; dst >= src+len
        ; backward: hl = src+len-1, de = dst+len-1
        ld      hl, (cc_src)
        ld      de, (cc_len)
        add     hl, de
        dec     hl
        ex      de, hl
        ld      hl, (cc_dst)
        ld      bc, (cc_len)
        add     hl, bc
        dec     hl
        ex      de, hl                  ; hl = src end,
                                        ; de = dst end
        lddr
        jp      shell_loop
cc_fwd:
        ld      hl, (cc_src)
        ld      de, (cc_dst)
        ld      bc, (cc_len)
        ldir
        jp      shell_loop
cc_src: dw      0
cc_dst: dw      0
cc_len: dw      0

; ---------------------------------------------------------------
; B addr len pat [pat...] - byte-pattern range fill
; (TMSH TOS specification, 2026-12-21). The pattern
; (1..8 hex bytes, low byte of each token) repeats over
; addr..addr+len-1: a code barrier of e.g. C3 xx xx
; (JP debugger) or F7 (RST 30H) against a runaway jump.
; The whole pattern is parsed before any byte is
; written, so a bad token fills nothing. Length 0 is a
; no-op (a pattern is still required). Silent.
; ---------------------------------------------------------------
cmd_fill:
        call    skip_sp
        call    parse_hex               ; de = addr
        jp      c, err_exit
        ld      (cc_dst), de
        call    skip_sp
        call    parse_hex               ; de = len
        jp      c, err_exit
        ld      (cc_len), de
        ld      de, cb_pat
        ld      b, 0                    ; pattern count
cb_parse:
        push    bc
        push    de
        call    skip_sp
        ld      a, (hl)
        or      a
        jr      z, cb_parsed
        call    parse_hex               ; de = pattern byte
        jr      c, cb_bad
        ld      a, e
        pop     de
        pop     bc
        ld      c, a                    ; c = pattern byte
        ld      a, b
        cp      8
        jp      nc, err_exit            ; pattern too long
        ld      a, c
        ld      (de), a
        inc     de
        inc     b
        jr      cb_parse
cb_bad:
        pop     de
        pop     bc
        jp      err_exit
cb_parsed:
        pop     de
        pop     bc
        ld      a, b
        or      a
        jp      z, err_exit             ; no pattern
        ld      (cb_n), a
        ld      hl, (cc_len)
        ld      a, h
        or      l
        jp      z, shell_loop           ; len 0: no-op
        ld      de, (cc_dst)
        xor     a
        ld      (cb_i), a
cb_fill:
        ld      a, (cb_i)
        ld      hl, cb_pat
        ld      c, a
        ld      b, 0
        add     hl, bc
        ld      a, (hl)
        ld      (de), a
        inc     de
        ld      a, (cb_i)
        inc     a
        ld      hl, cb_n
        cp      (hl)
        jr      c, cb_iok
        xor     a
cb_iok:
        ld      (cb_i), a
        ld      hl, (cc_len)
        dec     hl
        ld      (cc_len), hl
        ld      a, h
        or      l
        jr      nz, cb_fill
        jp      shell_loop
cb_pat: ds      8
cb_n:   db      0
cb_i:   db      0


; ---------------------------------------------------------------
; L [expr...] - embedded Tiny Scheme (ESCM, roadmap 87)
; Loads SCMCORE by media search (RAMDISK before FD,
; spec 8-18: RD0, then RD1, then FD0; the current
; drive is restored) to 09000h (once; a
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
        call    scmovl_ensure           ; cold overlay fetch (v9)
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
        ld      b, 63                   ; B23: cap follows
        ld      a, (scr_w)              ; columns, capped
        cp      b                       ; at 63 (LINEBUF)
        jr      nc, scm_cap
        ld      b, a
scm_cap:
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
        ; pool-seat guard (cmd_media.inc): loading SCMCORE
        ; to 09000h under live HOOKSV/JCON/IME/RMM seats
        ; would destroy their bodies and the prompt with
        ; them; refuse explicitly instead
        call    hook_pool_live
        jr      nc, scm_load
        ld      hl, msg_hooklive
        call    C_PRTMSG
        scf
        ret
scm_load:
        ld      hl, scm_id
        call    pool_destr              ; occupant judgement
        ld      (scm_dflag), a
        ld      hl, scm_name
        call    scm_try_load            ; media search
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
; resident core is gate v8+ and the file is found by
; the media search.  No file (or an older core) keeps the
; previous behaviour: boxed numbers / float / BigInt
; literals are E_BIG.  Since B22 the registered
; module is the full tower (BigInt + Single FP5)
; dispatcher; the body modules .SCMNTA/B/C ride the
; fetch callback (scmovl_ensure, registered right
; after this in cmd_scm), and a missing body file
; fails tower operations defined with E_TAPE.  The
; file must carry 0c800h as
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
        call    scm_try_load            ; to 0c800h (file header)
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
; ("S2", version 1 or 2) sits at 0c800h.  Version 2
; (B22) is the resident dispatcher of the paged full
; tower; its body modules .SCMNTA/B/C are fetched
; into the 0efa0h seat on demand (scmovl_fetch ids
; 2/3/4), so they must be copied with .SCMCORE2.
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
        dec     a                       ; descriptor version 1..2
        cp      2
        jr      nc, scm2_no
        or      a
        ret
scm2_no:
        scf
        ret

; scmovl_ensure (gate v9, 2026-12-25): register the
; overlay fetch callback so an evicted 0xEFA0 seat
; module reloads by the media search: id 1 is the
; .SCMCOLD reader/printer/cold primitives, ids 2/3/4
; are the B22 numeric-tower modules .SCMNTA/B/C.  Older cores (gate < 9) are left alone;
; a missing .SCMCOLD only means the fetch fails
; defined (E_TAPE) if the seat is evicted.
scmovl_ensure:
        ld      a, (09002h)             ; gate version
        cp      9
        ret     c
        ld      hl, scmovl_desc
        jp      09050h                  ; gate_overlay (+80)
scmovl_fetch:                           ; A=id, HL=seat
        push    ix
        push    iy
        ld      hl, scmovl_name         ; id 1: .SCMCOLD
        dec     a
        jr      z, scmf_go
        ld      hl, scmnta_name         ; id 2: .SCMNTA
        dec     a
        jr      z, scmf_go
        ld      hl, scmntb_name         ; id 3: .SCMNTB
        dec     a
        jr      z, scmf_go
        ld      hl, scmntc_name         ; id 4: .SCMNTC
        dec     a
        jr      z, scmf_go
        pop     iy                      ; unknown id: defined
        pop     ix                      ; failure
        scf
        ret
scmf_go:
        ; Stage through 0x7000h, never load straight to
        ; the seat: on an FS2 volume the load service
        ; executes in the FSMVEN veneer, which lives in
        ; the same 0xEFA0h seat, so a seat-addressed
        ; load overwrites its own loader and hangs
        ; (found by the B22 xmil check, 2026-12-26; the
        ; same hazard applied to the .SCMCOLD fetch).
        ; 0x7000h-0x8FFFh is idle program area while L
        ; runs (front ends below it, SCMCORE at 0x9000h).
        push    hl                      ; file name
        ld      hl, 07000h
        ld      (stl_ovr), hl           ; per-try override
        pop     hl
        call    scm_try_load            ; staged at 0x7000h
        jr      c, scmf_fail
        ld      bc, 4192                ; whole seat; the
                                        ; tail past the file
                                        ; is never entered
        ld      hl, 07000h
        ld      de, 0efa0h
        ldir
        ld      hl, 0
        ld      (stl_ovr), hl
        or      a
        jr      scmf_out
scmf_fail:
        ld      hl, 0
        ld      (fr_ovr), hl            ; drop stale override
        ld      (stl_ovr), hl
        scf
scmf_out:
        pop     iy
        pop     ix
        ret

; scm_try_load: HL = NUL-terminated file name. Load it
; to its recorded address by media search (RD0, RD1,
; FD0), restoring cur_drv either way. Carry = not
; found on any drive. The RAMDISK copy shadows the FD
; copy by design (spec 8-18), so L keeps working with
; the language disk swapped out once the set was
; copied to the RAMDISK.
scm_try_load:
        ld      (stl_name), hl
        ld      a, (cur_drv)
        push    af                      ; saved cur_drv
        xor     a
        ld      (stl_try), a
stl_lp:
        ld      a, (stl_try)
        ld      e, a
        ld      d, 0
        ld      hl, stl_drvs
        add     hl, de
        ld      a, (hl)
        ld      (cur_drv), a
        ld      hl, (stl_name)
        call    parse_name              ; NAMEBUF = name
        ld      hl, (stl_ovr)           ; a failed try on
        ld      (fr_ovr), hl            ; an earlier drive
                                        ; may consume it
        call    SVC_FS_LOAD
        jr      nc, stl_done
        ld      a, (stl_try)
        inc     a
        ld      (stl_try), a
        cp      3
        jr      c, stl_lp
        scf
stl_done:
        pop     bc                      ; B = saved cur_drv
        push    af
        ld      a, b
        ld      (cur_drv), a
        pop     af
        ret
stl_name: dw    0
stl_ovr: dw     0                       ; load override
                                        ; (0 = recorded)
stl_try: db     0
stl_drvs: db    1, 2, 0                 ; RD0, RD1, FD0
scmovl_desc:
        db      "SO", 1
        dw      scmovl_fetch
scmovl_name:
        db      ".SCMCOLD", 0
scmnta_name:
        db      ".SCMNTA", 0
scmntb_name:
        db      ".SCMNTB", 0
scmntc_name:
        db      ".SCMNTC", 0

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
