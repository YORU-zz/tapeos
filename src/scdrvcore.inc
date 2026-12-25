; ---------------------------------------------------------------
; scdrvcore.inc - the host-independent body of the
; Scheme front-end driver (roadmap 158, plan B / B2).
; Included by the host glue overlay (SCI: sciovl4.z80)
; after its jump table.  See scdrvdef.inc for the host
; contract and the swapping design.
;
; The step loop: print the front end's prompt (the
; Scheme procedure `prompt`, a string), read one line,
; call (dispatch line) in context 1.  dispatch returns
; 0 to continue, 1 to quit.  A Scheme error is reported
; and the loop continues with the front end intact.
; Host services bound into context 1 (roadmap 149):
;   (print string)      console output, void
;   (vec-op op arg)          141 VECTAB operation;
;                            returns 0, or 1 on failure
;   (vecres sel)         sel 0 = result word,
;                            1 = low byte, 2 = high
;                            byte, 3 = failure flag
;   (text string)        append to the FRAGBUF
;                            text the vector ops read
;                            ("" clears); returns length
;   (load "NAME.SCM")  request a split-load of a
;                            definition chunk at the
;                            next step boundary
;   (aux n)              n = 0: the host id (0 = SCI,
;                            1 = TBI); other n: -1.
;                            The sixth and last bind
;                            slot (roadmap 159).
; vec-op accepts ops 0..13 (159): 11 = print the file
; list, 12 = resolve the text name to a function index
; (or 100 + a global index; carry when unknown),
; 13 = save the TBI source under the text name (SCI
; leaves op 13 a stub: its save is op 9).
; load is deferred because evaluating a chunk
; from inside dispatch would re-enter the gate; the
; driver loads it between steps and the new (or
; replacement) definitions take effect from the next
; command.  vec-op is immediate: the swap orchestrator
; (scdrvswap.inc) crosses to the host world and back
; inside the call, so the front end is written in
; direct style.
;
; Split loading: a chunk file is streamed through a
; 512-byte buffer and evaluated form by form (top-level
; parenthesised forms; a single form must fit the
; buffer).  Loading a chunk that redefines a procedure
; replaces it -- that is the Scheme-side overlay.
; ---------------------------------------------------------------

        include "scdrvdef.inc"

AUX_BASE        equ     capstk          ; SCIOVL5 image seat
AUX_SETUP       equ     AUX_BASE
AUX_CHUNK       equ     AUX_BASE + 3
AUX_TEARDOWN    equ     AUX_BASE + 6
AUX_BACK        equ     AUX_BASE + 9

; ---------------------------------------------------------------
; Entry points (called through the host glue jump table)
; ---------------------------------------------------------------
drv_init:
        ret                             ; vars are restored by
                                        ; the swap orchestrator

; drv_exec: the REPL command body (swap-stub command
; mode; SWB+32 holds the argument string, an optional
; resident chunk name).  Returns to the host REPL.
drv_exec:
        push    ix
        push    iy
        ld      hl, 0
        ld      (SWB + 21), hl          ; recompile mask
        xor     a
        ld      (SWB + 24), a           ; mask byte 2 (FMAX 24)
        inc     hl
        ld      (targv), hl             ; typed argv tag
                                        ; (vars window comes
                                        ; from the host overlay)
        ; resident chunk name: argument or the default
        ld      hl, SWB + 32
        ld      a, (hl)
        or      a
        jr      nz, de_arg
        ld      hl, name_fe0
de_arg:
        call    copy_name
de_cpd:
        ; install the trampoline and store the swap
        ; orchestrator image in the EMM swap area
        ld      hl, tramp_img
        ld      de, TRAMP_BASE
        ld      bc, 45
        ldir
        xor     a
        ld      (xdir), a               ; memory -> EMM
        ld      hl, stub_img
        ld      de, EMM_STUB_LO
        ld      a, EMM_STUB_HI
        ld      bc, 512
        call    drv_xfer
        call    aux_load
        jp      c, de_noaux
        call    AUX_SETUP
        jp      nc, de_loop
        cp      1
        jr      nz, de_stage
        ; pool not initialised: resurrect EPOOL from
        ; disk (the auxiliary image cannot do this --
        ; the EPOOL seat is its own seat), reload the
        ; auxiliary image and set up again
        call    pool_resurrect
        jp      c, de_noemm
        call    aux_load
        jp      c, de_noaux
        call    AUX_SETUP
        jp      nc, de_loop
de_stage:
        ; setup failed: A = stage
        dec     a
        jp      z, de_noemm
        dec     a
        jp      z, de_nocore
        dec     a
        jp      z, de_nochunk
        ld      hl, msg_bind
        call    C_PRTMSG
        jp      de_quit
        ; ---- step loop ----
de_loop:
        call    prompt_print
        ld      hl, FRAGBUF
        ld      b, 80
        call    C_GETLIN
        or      a
        jr      z, de_loop              ; empty line: no step
        ld      e, a
        ld      d, 0
        ld      hl, FRAGBUF
        add     hl, de
        ld      (hl), 0                 ; NUL-terminate
        ld      hl, FRAGBUF             ; typed argv (tag 1
                                        ; preset in the vars)
        ld      (targv + 2), hl
        ld      hl, name_dispatch
        ld      de, targv
        ld      bc, 1
        call    SCM_BASE + G_CALL_TYPED
        jr      c, de_err
        ld      a, h
        or      a
        jr      nz, de_after
        ld      a, l
        dec     a
        jr      z, de_quit              ; dispatch returned 1
        jr      de_after
de_err:
        call    err_print               ; (the base's
                                        ; print_dec is under
                                        ; the partition)
de_after:
        ld      hl, pend_flag
        ld      a, (hl)
        ld      (hl), 0
        or      a
        jr      z, de_loop
        call    aux_load
        jr      c, de_loaderr
        call    AUX_CHUNK
        jr      nc, de_loop
de_loaderr:
        ld      hl, msg_loaderr
        call    C_PRTMSG
        jr      de_loop
de_quit:
        call    aux_load
        jr      c, de_teardown
        call    AUX_TEARDOWN
de_teardown:
        ld      a, 1
        ld      (xdir), a               ; EMM -> memory
        ld      hl, PART_BASE
        ld      de, EMM_HOST_LO
        ld      a, EMM_SWAP_HI
        ld      bc, HOST_OVL_SIZE
        call    drv_xfer
        jr      de_exit
de_noemm:
        ld      hl, msg_noemm
        jr      de_msg
de_nocore:
        ld      hl, msg_nocore
        jr      de_msg
de_nochunk:
        ld      hl, msg_nochunk
        call    C_PRTMSG
        call    err_print
        jp      de_quit
de_noaux:
        ld      hl, msg_noaux
de_msg:
        call    C_PRTMSG
de_exit:
        pop     iy
        pop     ix
        call    aux_load                ; the back path lives
        jr      c, de_dead              ; in the aux image:
        jp      AUX_BACK                ; reloading the caller
                                        ; overlay would stomp
                                        ; this code in the
                                        ; overlay seat
de_dead:
        ld      sp, (saved_sp)
        ret

; err_print: "ERR n" for the gate error byte, decimal
; without leading zeros.  Lives in the overlay because
; the base's print_dec sits under the frontend
; partition while the driver runs.
err_print:
        ld      hl, msg_err
        call    C_PRTMSG
        ld      a, (SCM_BASE + G_ERRBYTE)
        ld      c, a
        ld      b, 0                    ; started flag
        ld      a, 100
        call    ep_digit
        ld      a, 10
        call    ep_digit
        ld      a, c
        add     a, '0'
        call    C_CONOUT
        jp      C_CRLF
ep_digit:
        ld      d, a
        ld      e, '0' - 1
ep_lp:
        inc     e
        ld      a, c
        sub     d
        jr      c, ep_out
        ld      c, a
        jr      ep_lp
ep_out:
        ld      a, e
        cp      '0'
        jr      nz, ep_pr
        ld      a, b
        or      a
        ret     z                       ; leading zero
        ld      a, '0'
ep_pr:
        inc     b                       ; started
        jp      C_CONOUT

; copy_name: HL = NUL-terminated name -> pend_name
; (at most 10 chars, NUL-terminated).
copy_name:
        ld      de, pend_name
        ld      b, 10
cn_lp:
        ld      a, (hl)
        ld      (de), a
        or      a
        ret     z
        inc     hl
        inc     de
        djnz    cn_lp
        xor     a
        ld      (de), a
        ret

; aux_load: (re)load the auxiliary image (SCIOVL5 /
; TBIOVL4) into capstk.  Carry = missing / read error.
aux_load:
        ld      hl, name_aux
        call    file_find
        ret     c
        ld      hl, AUX_BASE
        ld      bc, 768
        jp      file_read

; pool_resurrect: the pool is cold-initialised on the
; first EPADR call, but by the time the driver runs
; the host has borrowed the EPOOL code page (0xD000)
; for scratch.  Save the borrowed page in the swap
; area, load the EPOOL file over it, call EPADR and
; put the page back.  Carry = no EPOOL / no EMM.
pool_resurrect:
        ld      (TR_GATE_SP), sp        ; the stack lives
        ld      sp, 0cf00h              ; in the borrowed
                                        ; page: move it above
                                        ; the variable window
        xor     a
        call    pr_xfer                 ; memory -> EMM
        ld      hl, name_epool
        call    file_find
        jr      c, pr_restore
        ld      hl, EPOOL_SEAT
        ld      bc, 4096
        call    file_read
        jr      c, pr_restore
        call    C_EPADR                 ; cold-init the pool
pr_restore:
        push    af                      ; keep the carry
        ld      a, 1
        call    pr_xfer                 ; EMM -> memory
        pop     af
        ld      sp, (TR_GATE_SP)
        ret
pr_xfer:
        ld      (xdir), a
        ld      hl, EPOOL_SEAT
        ld      de, EMM_HOST_LO
        ld      a, EMM_SWAP_HI
        ld      bc, 4096
        jp      drv_xfer

; prompt_print: the front end's (prompt) string, or a
; default when it is missing or errors.
prompt_print:
        ld      hl, name_prompt
        ld      bc, 0
        ld      d, b
        ld      e, b
        call    SCM_BASE + G_CALL_TSTR
        jr      c, pp_def
        ld      hl, (SCM_BASE + G_RES_ADDR)
        ld      bc, (SCM_BASE + G_RES_LEN)
pp_lp:
        ld      a, b
        or      c
        ret     z
        ld      a, (hl)
        call    C_CONOUT                ; preserves BC/DE/HL
        inc     hl
        dec     bc
        jr      pp_lp
pp_def:
        ld      hl, msg_prompt
        jp      C_PRTMSG

; drv_conout: conout vector target (A = character).
drv_conout:
        jp      C_CONOUT                ; preserves BC/DE/HL

; ---------------------------------------------------------------
; Bound host services (see the header).  DE = argv
; (int16 words, forward order), C = argc.  Return
; HL = value with carry clear, or carry + A = E_*.
; IX/IY are the evaluator's: preserve them.
; ---------------------------------------------------------------
svc_print:
        push    ix
        push    iy
        call    argv0                   ; HL = string
        call    C_PRTMSG
        ld      hl, 0
        jr      svc_ret

svc_vecres:
        push    ix
        push    iy
        call    argv0
        ld      a, l                    ; selector
        or      a
        jr      z, svr_word
        ld      hl, vec_res - 1         ; sel 1/2/3 = low,
        ld      e, a                    ; high, failure flag
        ld      d, 0                    ; (vec_carry follows
        add     hl, de                  ; vec_res)
        ld      a, (hl)
        ld      l, a
        ld      h, 0
        jr      svc_ret
svr_word:
        ld      hl, (vec_res)
        jr      svc_ret

svc_text:
        push    ix
        push    iy
        call    argv0                   ; HL = string
        ld      a, (hl)
        or      a
        jr      nz, st_append
        ld      hl, 0                   ; "" clears the text
        ld      (text_len), hl
        xor     a
        ld      (FRAGBUF), a
        jr      st_done
st_append:
        ld      bc, (text_len)
        ex      de, hl                  ; DE = string
        ld      hl, FRAGBUF
        add     hl, bc
        ex      de, hl                  ; DE = append point
st_lp:
        ld      a, c
        cp      255
        jr      nc, st_end
        ld      a, (hl)
        or      a
        jr      z, st_end
        ld      (de), a
        inc     hl
        inc     de
        inc     bc
        jr      st_lp
st_end:
        xor     a
        ld      (de), a
        ld      (text_len), bc
        ld      h, b
        ld      l, c
st_done:
        jr      svc_ret

argv0:
        ex      de, hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ex      de, hl
        ret

svc_ret:
        pop     iy
        pop     ix
        or      a
        ret

svc_load:
        push    ix
        push    iy
        call    argv0                   ; HL = chunk name
        call    copy_name
        ld      a, 1
        ld      (pend_flag), a
        ld      hl, 0
        jr      svc_ret

; svc_aux: (aux n).  n = 0 returns the host id
; (HOST_ID from the glue: 0 = SCI, 1 = TBI) so one
; front-end chunk serves both hosts; any other n
; returns -1.  Touches neither IX nor IY, so it needs
; no save frame.
svc_aux:
        call    argv0                   ; HL = n
        ld      a, h
        or      l
        ld      hl, HOST_ID
        ret     z                       ; carry clear (or l)
        ld      hl, 0ffffh
        or      a
        ret

; svc_vec: cross to the host world through the swap
; orchestrator.  Returns HL = 0 (ok) or 1 (the VECTAB
; operation failed; see vec-result).
svc_vec:
        ld      a, (in_chunk)
        or      a
        jr      nz, sv_bad              ; no vec-op mid-load
        ex      de, hl
        ld      a, (hl)                 ; op
        cp      14
        jr      nc, sv_bad
        ld      (vec_op), a
        inc     hl
        inc     hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      (vec_arg), de
        ld      (saved_ix), ix
        ld      (saved_iy), iy
        ld      (TR_GATE_SP), sp
        ld      hl, stub_img
        ld      de, capstk
        ld      bc, 512
        ldir
        jp      capstk                  ; phase 1; phase 2
                                        ; returns to our caller
sv_bad:
        ld      hl, 1
        or      a
        ret

; ---------------------------------------------------------------
; File layer (driver-side; the host base is swapped out
; while the front end runs, but the nucleus is resident,
; so the directory walk copy that used to live here is
; absorbed into the nucleus FS_BEGIN / FS_FIND
; services: ver.0 / FS0 / FS1 ver.1 volumes resolve
; alike, names resolve exact-then-folded, and the
; drive search picks the RAMDISK up before the FD
; (media search order RAMDISK > FD, spec 8-18; RD0,
; then RD1, then FD0). SCMCORE, the definition chunks
; and the caller overlay reload therefore work with
; the language disk swapped out when the set was
; copied to the RAMDISK, and a RAMDISK copy shadows
; the FD one by design. The shell's current drive is
; restored either way. Registration through SHLSVC
; keeps an old core a defined failure.
; ---------------------------------------------------------------
; file_find: HL = NUL-terminated name (<= 10 chars).
; Sets find_rec / find_size / find_drv.  Carry = not
; found.
file_find:
        ld      de, name_buf
        ld      b, 10
ff_cp:
        ld      a, (hl)
        or      a
        jr      z, ff_pad
        ld      (de), a
        inc     hl
        inc     de
        djnz    ff_cp
        jr      ff_reg
ff_pad:
        ld      a, ' '
        ld      (de), a
        inc     de
        djnz    ff_pad
ff_reg:
        ld      hl, name_buf
        ld      de, 0e358h              ; NAMEBUF
        ld      bc, 10
        ldir
        ld      hl, DRV_DIRBUF          ; service table scratch
        ld      a, 4                    ; need table v4
        ld      b, 19                   ; entry capacity
        call    0e463h                  ; SHLSVC
        ret     c                       ; core too old
        ld      hl, (DRV_DIRBUF + 3 + 3 * 2 + 1)
        ld      (ff_begin_fn), hl       ; SVC_FS_BEGIN
        ld      hl, (DRV_DIRBUF + 3 + 3 * 7 + 1)
        ld      (ff_find_fn), hl        ; SVC_FS_FIND
        ld      a, (0e904h)             ; shell cur_drv
        push    af                      ; saved
        xor     a
        ld      (ff_try), a             ; drive try index
ff_try_lp:
        ld      a, (ff_try)
        ld      e, a
        ld      d, 0
        ld      hl, ff_drvs
        add     hl, de
        ld      a, (hl)
        ld      (find_drv), a
        ld      (0e904h), a             ; cur_drv = try drive
        ld      hl, name_buf            ; NAMEBUF may have been
        ld      de, 0e358h              ; rewritten by a failed
        ld      bc, 10                  ; begin on another drive
        ldir
        ld      hl, (ff_begin_fn)
        call    ff_jp                   ; SVC_FS_BEGIN
        jr      c, ff_next
        ld      hl, (ff_find_fn)
        call    ff_jp                   ; SVC_FS_FIND
        jr      nc, ff_found
ff_next:
        ld      a, (ff_try)
        inc     a
        ld      (ff_try), a
        cp      3
        jr      c, ff_try_lp
        pop     af                      ; saved cur_drv
        ld      (0e904h), a
        scf
        ret
ff_found:
        ld      de, 10
        add     hl, de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      (find_rec), de
        inc     hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      (find_size), de
        pop     af                      ; saved cur_drv
        ld      (0e904h), a
        or      a
        ret
ff_jp:
        jp      (hl)
ff_drvs:
        db      1, 2, 0                 ; RD0, RD1, FD0

; file_read: HL = dest, BC = capacity.  Reads the
; file_find result.  Carry = too large or read error.
file_read:
        push    hl
        ld      hl, (find_size)
        or      a
        sbc     hl, bc
        pop     hl
        jr      c, fr_go
        jr      z, fr_go
        scf
        ret
fr_go:
        ld      de, (find_rec)
        ld      bc, (find_size)
fr_lp:
        ld      a, b
        or      a
        jr      nz, fr_rec
        ld      a, c
        or      a
        ret     z                       ; done
        push    hl
        ld      hl, DRV_DIRBUF
        call    fr_dread
        pop     hl
        ret     c
        ex      de, hl
        ld      hl, DRV_DIRBUF
        ldir                            ; BC = tail bytes
        or      a
        ret
fr_rec:
        call    fr_dread                ; DE = record, HL = dest
        ret     c
        inc     de
        inc     h                       ; dest += 256
        dec     b
        jr      fr_lp

; fr_dread: one record from the drive file_find found
; the file on (RREAD selects the RAMDISK unit from
; cur_drv, so point it at find_drv for the call and
; put the shell's back). Preserves BC / DE / HL.
fr_dread:
        push    bc
        push    hl
        push    de
        ld      a, (find_drv)
        or      a
        jr      z, fr_fd
        ld      a, (0e904h)
        push    af                      ; saved cur_drv
        ld      a, (find_drv)
        ld      (0e904h), a
        call    0e448h                  ; RREAD
        pop     bc                      ; B = saved cur_drv
        push    af
        ld      a, b
        ld      (0e904h), a
        pop     af
        jr      fr_out
fr_fd:
        call    C_DREAD
fr_out:
        pop     de
        pop     hl
        pop     bc
        ret

; drv_xfer: HL = memory, DE = EMM low, A = EMM high,
; BC = size, (xdir) = 0 mem->EMM,
; 1 EMM->mem.  Same shape as the orchestrator's.
drv_xfer:
        di                              ; EMM latch is
        ld      (x_mem), hl             ; ours alone
        push    bc                      ; size
        ld      bc, EMM_PORT_L
        out     (c), e                  ; EMM address L/M/H
        inc     c
        out     (c), d
        inc     c
        out     (c), a
        inc     c                       ; data port
        pop     de                      ; DE = size
        ld      hl, (x_mem)
        ld      a, (xdir)
        or      a
        jr      nz, dx_rd
dx_wr:
        ld      a, (hl)
        out     (c), a
        inc     hl
        dec     de
        ld      a, d
        or      e
        jr      nz, dx_wr
        ei
        ret
dx_rd:
        in      a, (c)
        ld      (hl), a
        inc     hl
        dec     de
        ld      a, d
        or      e
        jr      nz, dx_rd
        ei
        ret

; ---------------------------------------------------------------
; Data
; ---------------------------------------------------------------
name_fe0:
IF DEFINED SCDRV_TBI
        db      "FE1.SCM", 0
ELSE
        db      "FE0.SCM", 0
ENDIF
name_epool:     db      ".EPOOL", 0
name_scmcore:   db      ".SCMCORE", 0
name_dispatch:  db      "dispatch", 0
name_prompt:    db      "prompt", 0
msg_prompt:     db      "SCM> ", 0
msg_err:        db      "ERR ", 0
msg_loaderr:    db      "LD NG", 13, 10, 0
msg_noemm:      db      "EMM NG", 13, 10, 0
msg_nocore:     db      "CORE NG", 13, 10, 0
msg_nochunk:    db      "CHK NG", 13, 10, 0
msg_noaux:      db      "AUX NG", 13, 10, 0
msg_bind:       db      "SETUP NG", 13, 10, 0
name_aux:
IF DEFINED SCDRV_TBI
        db      ".TBIOVL4", 0
ELSE
        db      ".SCIOVL5", 0
ENDIF

bind_tab:
        dw      nm_print, svc_print
        db      011h, 2              ; sig: 1 string arg
                                        ; -> void
        dw      nm_vec, svc_vec
        db      002h, 0              ; 2 int args -> int
        dw      nm_vecres, svc_vecres
        db      001h, 0              ; 1 int arg -> int
        dw      nm_text, svc_text
        db      011h, 0              ; 1 string arg -> int
        dw      nm_load, svc_load
        db      011h, 0
        dw      nm_aux, svc_aux
        db      001h, 0              ; 1 int arg -> int
        dw      0
nm_print:       db      "print", 0
nm_vec:         db      "vec-op", 0
nm_vecres:      db      "vecres", 0
nm_text:        db      "text", 0
nm_load:        db      "load", 0
nm_aux:         db      "aux", 0
