; ===============================================================
; dbgstub.inc - resident debug stub core for the TapeOS
; monitor (roadmap 109: debug stub separation).
;
; Deliberate deviation from the novel (see ../spec-notes.md,
; the debug-stub verification memo of 2026-11-21, and
; ../dbg-stub.md): the novel's early TapeOS had NO debug stub
; - debugging was local, serial-terminal debugging was
; considered and rejected in ep. 27, and the first
; kernel-embedded remote debugger in the story is the
; 386/ROS2 one of ep. 214. At the user's direction this
; reproduction embeds a small resident stub in the common
; monitor NOW, ahead of the novel's schedule, because a stub
; that lives outside the target program survives target
; crashes and makes post-mortem inspection possible.
;
; First target: X1 only. This file is included only when
; DBGSTUB is defined (currently only by the X1 master), so
; the MZ-80B / MZ-80K / PC-8801 monitor binaries stay
; byte-identical.
;
; Separation (roadmap 109): only the capture core stays
; resident - the page-0 vector targets (0030h breakpoint
; dbg_bp, 0038h interrupt dbg_int), register capture
; (dbg_cap_body), the vector arm/disarm, and the loader
; below. The interactive part (prompt loop, command
; interpretation D/M/R/B/G/C/Q/?, display formatting) is
; the TOSD file DBGOVL (src/dbgovl.z80), loaded from disk
; into its high work-page seat (DBG_SEAT, dbgdef.inc) when
; X is entered, and reloaded after a capture if the target
; clobbered the seat. The overlay reaches nucleus helpers
; through the service table at the end of this file
; (dbg_core_tbl, DBG_NENT entries in dbgdef.inc order);
; it copies the table into its own JP table at each entry,
; so nucleus label movement never invalidates the overlay
; binary. If DBGOVL is absent from both the current drive
; and the FD, X prints NO DBGOVL and returns to the shell
; (the reduced-operation form; the capture core alone has
; no prompt to offer).
;
; Entry: shell command X (SVC_DBG, service entry 13).
;
; Breakpoints: software patch with RST 30H (0F7h). Page 0 is
; RAM once the IPL has disconnected, and the boot code plants
; JP dbg_bp at 0030h, JP dbg_int at 0038h (IM 1) and at
; 0066h (NMI, defensive) and writes the mailbox signature
; "DBST". On a hit the original byte is restored and the
; breakpoint disarms itself (one-shot): the Z80 has no
; single-step facility and an instruction-length decoder
; would cost hundreds of bytes, so "continue" simply
; re-executes the restored instruction. A breakpoint still
; armed when its target byte is overwritten with M is the
; caller's responsibility, as in any minimal stub.
;
; Attention / post-mortem: while a target runs under G/C the
; stub arms the sub-CPU key interrupt (command 0E4h, vector
; 38h; the CPU runs the target in IM 1 with interrupts
; enabled). A key press then interrupts the target:
; Ctrl+F2 (roadmap 145; ESC before that, which collided
; with programs that use ESC themselves) captures all
; registers and enters the stub (post-mortem inspection
; of a runaway loop), any other key is forwarded
; into the keyboard ring so the target still receives it.
; The vector is disarmed whenever the stub itself has
; control, so the shell's cooperative polling - and the
; tape deck's ei window in tp_ctrl - is never disturbed
; outside a target run. Limits, honestly: a target that
; executes DI gives up Ctrl+F2-break until it EIs or hits a
; breakpoint; DI+HALT is recoverable only by reset; a target
; that reprograms the sub-CPU vector or page 0 defeats the
; stub; a runaway that overwrites the monitor itself is
; beyond any resident stub.
;
; Remote operation: the novel's ep. 46 channel (a
; bidirectional 6-bit parallel link over the printer port
; and joystick pins, built for file transfer to an MBC-55)
; has no counterpart in this emulator core: the plain X1
; model here has no printer peripheral (the 8255 at 1A00h
; is the sub-CPU / tape PPI; its port A is a write-only
; latch), the SIO exists in the core only as turbo-model
; hardware and has no host endpoint, and the CTC is turbo
; hardware as well. The feasible channel in this
; environment is the host harness's shared SYSTEM_RAM: a
; mailbox at 0EA00h. dbg-stub/tools/dbghost.c drives it
; from the host - it plays the role of the second machine
; at the other end of the ep. 46 link, with shared RAM
; standing in for the cable, and injects Ctrl+F2 through the
; keyboard matrix for a remote break, exactly as a local
; user would press it. Local console operation is always
; available and needs no host support.
;
; Stub RAM layout: see dbgdef.inc.
; ===============================================================

        include "src/dbgdef.inc"

; ---------------------------------------------------------------
; dbg_main: shell X entry (SVC_DBG). Load DBGOVL into its
; seat and jump to its fresh entry with HL = the core
; service table. Never returns on success (the overlay's Q
; leaves through the table's shell-return entry); on load
; failure it prints NO DBGOVL and returns to the shell the
; same way.
; ---------------------------------------------------------------
dbg_main:
        ld      sp, DBG_STACK
        call    dbg_load_ovl
        jr      c, dbg_noovl
        ld      hl, dbg_core_tbl
        jp      DBG_SEAT + 4            ; overlay fresh entry
dbg_noovl:
        ld      hl, dbg_msg_noovl
        call    C_PRTMSG
        IF      DEFINED FRONT_SEPARATE
        jp      kern_return             ; restore the front, re-enter
        ELSE
        jp      shell_loop
        ENDIF
dbg_msg_noovl:
        db      "NO DBGOVL", 13, 10, 0
dbg_ovl_name:
        db      "DBGOVL    "            ; NAMEBUF form (10, padded)

; ---------------------------------------------------------------
; dbg_load_ovl: load DBGOVL to DBG_SEAT from the current
; drive, falling back to the FD (drive 0) when the current
; drive is the RAMDISK - the shell disk is the FD in the
; normal arrangement, and X should work whichever drive
; the user selected. The user's drive selection is
; restored. Carry set on failure.
; ---------------------------------------------------------------
dbg_load_ovl:
        ld      a, (cur_drv)
        ld      (DBG_VEC), a            ; saved selection (the
                                        ; loader runs before the
                                        ; overlay, so the vector
                                        ; scratch is free)
        call    dbg_try_load
        ret     nc
        ld      a, (DBG_VEC)
        or      a
        scf
        ret     z                       ; already the FD: give up
        xor     a
        ld      (cur_drv), a
        call    dbg_try_load
        push    af
        ld      a, (DBG_VEC)
        ld      (cur_drv), a            ; restore the selection
        pop     af
        ret

; dbg_try_load: one load attempt from (cur_drv). The entry
; is checked (recorded load address = DBG_SEAT, size fits
; the seat) before anything is read, so a wrong or oversize
; DBGOVL file cannot wrap past 0FFFFh into page 0. The
; loaded magic is verified last.
dbg_try_load:
        ld      hl, dbg_ovl_name        ; NAMEBUF = "DBGOVL"
        ld      de, NAMEBUF             ; (parse_name is front-only
        ld      bc, 10                  ; since the roadmap-110
        ldir                            ; nucleus shrink)
        call    fs_begin
        ret     c
        call    find_entry
        ret     c
        ld      de, 12
        add     hl, de                  ; hl = entry + 12 (size)
        ld      e, (hl)
        inc     hl
        ld      d, (hl)                 ; de = size
        inc     hl                      ; hl = entry + 14 (load)
        push    hl
        ld      hl, DBG_SEAT_CAP
        or      a
        sbc     hl, de                  ; carry if size > cap
        pop     hl
        ret     c
        ld      a, (hl)
        cp      DBG_SEAT & 0ffh
        jr      nz, dtl_bad
        inc     hl
        ld      a, (hl)
        cp      DBG_SEAT >> 8
        jr      nz, dtl_bad
        call    fr_load_byname          ; NAMEBUF still set
        ret     c
        ; fall through to the magic check
dbg_ovl_ok:
        ld      hl, DBG_SEAT
        ld      a, (hl)
        cp      'D'
        jr      nz, dtl_bad
        inc     hl
        ld      a, (hl)
        cp      'B'
        jr      nz, dtl_bad
        inc     hl
        ld      a, (hl)
        cp      'O'
        jr      nz, dtl_bad
        inc     hl
        ld      a, (hl)
        cp      'V'
        jr      nz, dtl_bad
        or      a                       ; carry clear: seat valid
        ret
dtl_bad:
        scf
        ret

; ---------------------------------------------------------------
; dbg_setvec: program the sub-CPU key-interrupt vector
; (command 0E4h + one data byte; 0 disarms). Any staged
; sub-CPU transaction is drained first (kb_raw), because the
; core drops command bytes while a transaction is staged -
; the race the M4 keyboard design note in kb_x1.inc records.
; Destroys a, b.
; ---------------------------------------------------------------
dbg_setvec:
        ld      (DBG_VEC), a
        call    kb_raw                  ; drain (result discarded)
        ld      bc, PPIB
        ld      e, 0
dsv_w1: in      a, (c)
        and     040h
        jr      z, dsv_s1
        dec     e
        jr      nz, dsv_w1
dsv_s1: ld      bc, SUBCPU
        ld      a, 0E4h
        out     (c), a
        ld      bc, PPIB
        ld      e, 0
dsv_w2: in      a, (c)
        and     040h
        jr      z, dsv_s2
        dec     e
        jr      nz, dsv_w2
dsv_s2: ld      bc, SUBCPU
        ld      a, (DBG_VEC)
        out     (c), a
        ret
dbg_disarm:
        xor     a
        jr      dbg_setvec

; ---------------------------------------------------------------
; dbg_drain: discard keyboard input that arrived while a
; target ran. Keys the interrupt handler forwarded into the
; ring belong to the run, not to the next stub command -
; the G command's own Return, still held when the target
; started, can be forwarded the same way and would
; otherwise execute as a phantom empty command at the
; prompt (and wipe the stop report out of MB_OUT). The
; edge filter is re-synced to the key currently down.
; ---------------------------------------------------------------
dbg_drain:
        ld      a, (KBTAIL)
        ld      (KBHEAD), a             ; ring empty
        call    kb_raw
        ld      (KBPREV), a             ; sync BOTH edge filters:
        ld      (DBG_PREV), a           ; a key still held (the
        ret                             ; X line's own CR) must not
                                        ; re-fire as a phantom CR

; ---------------------------------------------------------------
; dbg_rd_txn: read the interrupt-staged sub-CPU transaction.
; The core stages both bytes before raising the interrupt,
; so no waits are needed (ppib bit 5 only sets once the
; transaction has been fully read). First byte = function /
; shift flags, inverted (bit7 function key, bit6 key down,
; bit0 ctrl; 0 = active) -> e; second = ASCII code -> a.
; Ctrl+F2 (roadmap 145) arrives as code 0 with the function
; and ctrl bits active: the sub-CPU ctrl table maps every
; F key to code 0, so Ctrl+F1..F5 are indistinguishable on
; this channel and any of them breaks; F2 is the nominal
; trigger. ESC now forwards to the target like any key.
; ---------------------------------------------------------------
dbg_rd_txn:
        push    bc
        ld      bc, SUBCPU
        in      a, (c)
        ld      e, a                    ; flags (inverted)
        in      a, (c)
        pop     bc
        ret

; ---------------------------------------------------------------
; dbg_int: key interrupt (IM 1 vector 38h, also NMI 66h).
; Entered with the target's PC on its own stack.
;
; Core note (xmil z80c): accepting an interrupt sets the
; core's DI latch, and RETI alone does NOT clear it - only
; EI does (ievent_progress() stays blocked while the latch
; is set, so a bare RETI would deaden every later key
; interrupt). Every exit from this handler therefore runs
; EI immediately before RETI, which is also the canonical
; handler exit on real Z80 hardware. Interrupts are only
; delivered between the core's execute chunks, never
; mid-instruction.
; ---------------------------------------------------------------
dbg_int:
        ld      (DBG_SPRAW), sp
        ld      sp, DBG_STACK
        push    af
        push    bc
        push    de
        push    hl
        call    dbg_rd_txn
        ld      (DBG_KEY), a
        ld      a, (DBG_RUNF)
        or      a
        jr      z, di_fwd
        ld      a, (DBG_KEY)
        or      a                       ; Ctrl+F2: code 0 ...
        jr      nz, di_fwd
        ld      a, e
        and     081h                    ; ... function+ctrl down?
        jr      z, di_stop
di_fwd:
        ; Not a break: forward the key into the ring buffer
        ; (the push logic of kb_poll in console.inc), so a
        ; target polling KEYIN/INKEY still receives it.
        ld      a, (DBG_KEY)
        or      a
        jr      z, di_ret
        ld      (KBPREV), a
        ld      a, (KBHEAD)
        inc     a
        and     00fh
        ld      c, a                    ; c = next head candidate
        ld      a, (KBTAIL)
        cp      c
        jr      z, di_ret               ; ring full: drop
        ld      a, (KBHEAD)
        ld      hl, KBBUF
        ld      e, a
        ld      d, 0
        add     hl, de
        ld      a, (DBG_KEY)
        ld      (hl), a
        ld      a, c
        ld      (KBHEAD), a
di_ret:
        pop     hl
        pop     de
        pop     bc
        pop     af
        ld      sp, (DBG_SPRAW)
        ei                              ; see the note at dbg_int:
        reti                            ; this core re-enables via EI
di_stop:
        ld      a, 'I'
        ld      (DBG_RSN), a
        pop     hl
        pop     de
        pop     bc
        pop     af
        jr      dbg_cap_body

; ---------------------------------------------------------------
; dbg_bp: breakpoint hit (RST 30H vector). The stack holds
; the address AFTER the patched byte; dbg_cap_body adjusts.
; dbg_retcatch: a fresh G target RETurned here.
; ---------------------------------------------------------------
dbg_bp:
        ld      (DBG_SPRAW), sp
        ld      sp, DBG_STACK
        push    af                      ; reason store must not
        ld      a, 'B'                  ; clobber the target's A
        ld      (DBG_RSN), a
        pop     af
        jr      dbg_cap_body
dbg_retcatch:
        ld      (DBG_SPRAW), sp
        ld      sp, DBG_STACK
        push    af
        ld      a, 'R'
        ld      (DBG_RSN), a
        pop     af
        jr      dbg_cap_body

; ---------------------------------------------------------------
; dbg_cap_body: capture every register into the save area.
; Entered with SP = stub stack and (DBG_SPRAW) = the target
; SP, pointing at the pushed PC (breakpoint / interrupt) or
; just past the target's balanced stack (return catcher).
; ---------------------------------------------------------------
dbg_cap_body:
        push    af
        push    bc
        push    de
        push    hl
        push    ix
        push    iy
        ex      af, af'
        push    af                      ; shadow AF
        exx
        push    bc                      ; shadow BC
        push    de                      ; shadow DE
        push    hl                      ; shadow HL
        exx
        ex      af, af'
        call    dbg_disarm              ; vector off while stub runs
        ; stub stack, top down: SHL SDE SBC SAF IY IX HL DE BC AF
        pop     hl
        ld      (DBG_SV+22), hl         ; HL'
        pop     de
        ld      (DBG_SV+20), de         ; DE'
        pop     bc
        ld      (DBG_SV+18), bc         ; BC'
        pop     af
        push    af
        pop     hl
        ld      (DBG_SV+16), hl         ; AF'
        pop     iy
        ld      (DBG_SV+0), iy
        pop     ix
        ld      (DBG_SV+2), ix
        pop     hl
        ld      (DBG_SV+4), hl
        pop     de
        ld      (DBG_SV+6), de
        pop     bc
        ld      (DBG_SV+8), bc
        pop     af
        push    af
        pop     hl
        ld      (DBG_SV+10), hl         ; AF
        ld      hl, (DBG_SPRAW)
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      (DBG_SV+12), de         ; PC
        ld      hl, (DBG_SPRAW)
        inc     hl
        inc     hl
        ld      (DBG_SV+14), hl         ; SP before the push
        ld      a, i
        ld      (DBG_SV+24), a          ; I
        push    af
        pop     hl
        ld      a, l
        ld      (DBG_SV+25), a          ; flags of LD A,I: bit2=IFF2
        ; reason-specific fixups
        ld      a, (DBG_RSN)
        cp      'I'
        jr      z, dcap_int
        cp      'B'
        jr      z, dcap_bp
        cp      'R'
        jr      z, dcap_ret
        jr      dcap_done
dcap_int:
        ; The core sets its DI latch when it accepts the
        ; interrupt, so the LD A,I above always read
        ; "disabled"; but delivery itself proves the target
        ; ran with interrupts enabled. Record IFF2 = 1 so a
        ; later C resumes interruptible. (On real hardware
        ; LD A,I returns the true IFF2, and this fixup
        ; agrees with it.)
        ld      a, (DBG_SV+25)
        or      004h
        ld      (DBG_SV+25), a
        jr      dcap_done
dcap_bp:
        ld      hl, (DBG_SV+12)
        dec     hl                      ; PC = the patched byte
        ld      (DBG_SV+12), hl
        call    db_restore              ; unpatch + disarm (one-shot)
        jr      dcap_done
dcap_ret:
        ld      hl, (DBG_SPRAW)
        ld      (DBG_SV+14), hl         ; SP was already balanced
        ld      hl, dbg_retcatch
        ld      (DBG_SV+12), hl         ; PC = the catcher itself
dcap_done:
        xor     a
        ld      (DBG_RUNF), a
        ; Hand over to the overlay's stopped entry. If the
        ; target clobbered the seat, reload DBGOVL first;
        ; the reload uses the FS layer (DIRBUF / IDXBUF /
        ; NAMEBUF are rewritten), which only happens in
        ; that already-damaged case. If the reload fails
        ; there is no prompt to return to: report and leave
        ; to the shell, like a failed X entry.
        call    dbg_ovl_ok
        jr      nc, dcap_ovl
        call    dbg_load_ovl
        jp      c, dbg_noovl
dcap_ovl:
        ld      hl, dbg_core_tbl
        jp      DBG_SEAT + 7            ; overlay stopped entry

; db_restore: unpatch the breakpoint if one is armed.
; Resident because the capture path (dcap_bp) needs it
; before the overlay is known to be intact; the overlay
; reaches it through the service table.
db_restore:
        ld      a, (DBG_BPS)
        or      a
        ret     z
        ld      hl, (DBG_BPA)
        ld      a, (DBG_BPB)
        ld      (hl), a
        xor     a
        ld      (DBG_BPS), a
        ret

; ---------------------------------------------------------------
; dbg_core_tbl: service table for the DBGOVL overlay, in
; dbgdef.inc DBG_NENT order. The overlay copies it into
; its own JP table at each entry (fresh and stopped), so
; a clobbered JP table is also repaired by the reload /
; re-copy path.
; ---------------------------------------------------------------
dbg_core_tbl:
        dw      kb_pop                  ; 0
        dw      kb_raw                  ; 1
        dw      upcase                  ; 2
        dw      skip_sp                 ; 3
        dw      parse_hex               ; 4
        dw      dbg_setvec              ; 5
        dw      dbg_disarm              ; 6
        dw      dbg_drain               ; 7
        dw      db_restore              ; 8
        IF      DEFINED FRONT_SEPARATE
        dw      front_evict             ; 9
        dw      kern_return             ; 10
        ELSE
        dw      dbg_ret_dummy           ; 9: no front to evict
        dw      shell_loop              ; 10
        ENDIF
        dw      dbg_retcatch            ; 11
        IF      NOT DEFINED FRONT_SEPARATE
dbg_ret_dummy:
        ret
        ENDIF
