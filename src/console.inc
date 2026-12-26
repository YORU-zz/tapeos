; console.inc - IOCS console routines (common layer):
; key ring buffer, INKEY/KEYIN, CONOUT, PRTMSG, CRLF,
; GETLIN, CLRSCR, LOCATE, HEXOUT, HEX16. Built on kb_raw
; and the machine display primitives.
; kb_pop: take one code from the ring.
;   -> a = code (carry clear), or carry set if empty.
;   destroys de, hl.
kb_pop:
        ld      a, (KBTAIL)
        ld      hl, KBHEAD
        cp      (hl)
        jr      z, kbp_empty
        ld      hl, KBBUF               ; + tail (<16): the
        add     a, l                    ; low byte cannot carry
        ld      l, a
        ld      a, (hl)
        push    af
        ld      hl, KBTAIL
        inc     (hl)
        ld      a, (hl)
        and     00fh
        ld      (hl), a
        pop     af
        or      a                       ; codes are never 0
        ret
kbp_empty:
        scf
        ret

; kb_poll: one cooperative scan, called from CONOUT for every
; output character. On a press edge the code is pushed into
; the ring (dropped if the ring is full). Preserves all
; registers.
kb_poll:
        push    af
        push    bc
        push    de
        push    hl
        call    kb_raw                  ; a = code now down (or 0)
        ld      hl, KBPREV
        ld      c, (hl)                 ; c = previous code
        ld      (hl), a                 ; prev = current
        or      a
        jr      z, kbpl_ret
        ld      b, a                    ; b = code
        ld      a, c
        or      a
        jr      nz, kbpl_ret            ; held, not an edge
        IF      DEFINED BRKFLAG
        ld      a, b
        cp      01bh                    ; ESC press edge: set the
        jr      nz, kbpl_nobrk          ; BREAK flag (roadmap 26,
        ld      a, 1                    ; addendum 4: CONOUT's
        ld      (brk_flag), a           ; polling carries it)
kbpl_nobrk:
        ENDIF
        ld      a, (KBHEAD)
        inc     a
        and     00fh
        ld      c, a                    ; next head candidate
                                        ; (c = prev code, spent)
        ld      hl, KBTAIL
        cp      (hl)
        jr      z, kbpl_ret             ; ring full: drop newest
        ld      a, (KBHEAD)
        ld      hl, KBBUF
        add     a, l
        ld      l, a
        ld      (hl), b
        ld      a, c
        ld      (KBHEAD), a
kbpl_ret:
        pop     hl
        pop     de
        pop     bc
        pop     af
        ret

; INKEY (0): non-blocking key read.
;   -> a = ASCII code, or 0 if no key is down.
;   Buffered codes (captured during output) come first.
i_inkey:
        push    de
        push    hl
        call    kb_pop
        jr      nc, ik_popd
        call    kb_raw
        ld      (KBPREV), a
ik_popd:
        pop     hl
        pop     de
        ret

; KEYIN (1): blocking key read, one code per physical press.
; Buffered codes are returned first; otherwise waits for the
; previous key to be released, then for the next press (like
; the IPL's IPLKEY). Every accepted code goes to KEYLOG.
;   -> a = ASCII code
i_keyin:
        push    bc
        push    de
        push    hl
        call    kb_pop
        jr      nc, ki_have
; Wait for a NEW press: poll the raw state and accept any code
; that differs from the last seen one (KBPREV). The old release-
; wait swallowed a key that was already down when KEYIN was
; entered - with scripted/fast typing whole characters of long
; lines vanished (found by EDAS line input in M6). A held key
; still yields exactly one code: while the code equals KBPREV
; the wait continues, and a release (0) re-arms the edge.
ki_wait:
        call    kb_raw                  ; a = code now down (or 0)
        IF      DEFINED HAS_POLLHOOK
        call    poll_hook               ; roadmap 104: resident
        ENDIF                           ; modules get a turn per poll
        ld      hl, KBPREV
        ld      c, (hl)                 ; c = last seen code
        ld      (hl), a                 ; last seen = current
        or      a
        jr      z, ki_wait              ; nothing down: keep waiting
        cp      c
        jr      z, ki_wait              ; same key held: keep waiting
ki_have:
        ld      c, a                    ; c = key code
        ld      hl, KEYLOGN
        ld      a, (hl)
        cp      64
        jr      nc, ki_done
        inc     (hl)                    ; count++
        ld      hl, KEYLOG              ; + count (<64): no carry
        add     a, l
        ld      l, a
        ld      (hl), c
ki_done:
        ld      a, c
        pop     hl
        pop     de
        pop     bc
        ret

        IF      DEFINED HAS_POLLHOOK
; poll_hook: the resident-module polling hook (roadmap
; 104, spec 2.9). Called once per KEYIN wait poll with
; a = the key code currently down (0 = none). The hook
; address lives in the documented work-page seat POLLVEC;
; 0 means inactive and the wait behaves exactly as it did
; before the hook existed (the reduced-operation form:
; no RMM resident, no behaviour change). The hook must
; preserve all registers and return quickly; it may not
; call KEYIN / GETLIN (the poll would nest) and it may
; not consume the key code (v1: the KEYIN edge test on
; KBPREV must not be disturbed). A layer that replaces
; the KEYIN entry itself (roadmap 103 stdio) must call
; this seat while it waits, or resident modules stop
; being driven under it.
poll_hook:
        push    hl
        push    af
        ld      hl, (POLLVEC)
        ld      a, h
        or      l
        jr      z, plh_none
        pop     af                      ; a = key code again
        ex      (sp), hl                ; hl restored, hook
        ret                             ; address on the stack:
                                        ; tail-jump to the hook,
                                        ; its RET returns to
                                        ; KEYIN's wait loop
plh_none:
        pop     af
        pop     hl
        ret
        ENDIF

; CONOUT (2): output one character at the cursor.
;   a = char. CR (0dh) homes x, LF (0ah) advances a line
;   (scrolling at the bottom), BS (08h) moves the cursor left,
;   other control codes and codes >= 07fh are ignored.
i_conout:
        push    bc
        push    de
        push    hl
        IF      DEFINED HAS_CURSOR_SEAT
        call    cursor_hook             ; wish 23 seat (roadmap 26):
        ENDIF                           ; a = char, must preserve all
        call    kb_poll                 ; M4: scan keys while printing
        cp      00dh
        jr      z, co_cr
        cp      00ah
        jr      z, co_lf
        cp      008h
        jr      z, co_bs
        cp      020h
        jr      c, co_out
        cp      07fh
        jr      nc, co_out
        push    af
        call    cur_offset
        pop     af
        call    wr_cell
        ld      a, (cur_x)
        inc     a
        ld      hl, scr_w               ; wrap at the current
        cp      (hl)                    ; width (40/80, 232)
        jr      c, co_setx
        xor     a
        ld      (cur_x), a
        jr      co_lf
co_cr:
        xor     a
        jr      co_setx
co_bs:
        ld      hl, cur_x
        ld      a, (hl)
        or      a
        jr      z, co_out
        dec     (hl)
        jr      co_out
co_setx:
        ld      (cur_x), a
        jr      co_out
co_lf:
        ld      a, (cur_y)
        inc     a
        ld      hl, scr_h               ; rows follow the font
        cp      (hl)                    ; cell height (13.6)
        jr      c, co_sety
        call    scroll_up
        ld      a, (scr_h)
        dec     a
co_sety:
        ld      (cur_y), a
co_out:
        pop     hl
        pop     de
        pop     bc
        ret

; PRTMSG (3): print a 0-terminated string.
;   hl = string (ends past the terminator)
i_prtmsg:
        ld      a, (hl)
        or      a
        ret     z
        inc     hl
        call    C_CONOUT
        jr      i_prtmsg

; CRLF (4): print CR + LF
i_crlf:
        push    af
        ld      a, 00dh
        call    C_CONOUT
        ld      a, 00ah
        call    C_CONOUT
        pop     af
        ret

; GETLIN (5): line input with echo. Roadmap 175: when the
; GTLEDIT engine is resident, full in-line editing is
; available - cursor left/right, insert, DEL/^D delete-at,
; HOME/^E line ends, ^U kill-to-end; the editing state
; (base/pos/len) lives in the engine image header (see
; gtledit.z80). Without the engine this is exactly the
; classic append + backspace input (pos never leaves the
; line end). At the line end 7fh acts as backspace, as
; does 08h. Up / down (1eh / 1fh) recall command-line
; history and Enter commits the line to it, both through
; the engine's dispatch to the pool-seat .HISTMOD module
; when that is resident; without it they are ignored (see
; gtledit.z80 / histmod.z80).
;
; Engine location (2026-12-23 kernel separation): GETLIN
; no longer assumes the fixed seat GTLED_SEAT. Loaders
; (init, the shell's gl_boot, USE) publish the engine base
; in the GTLED_PTR cell and GETLIN reaches the header and
; the entry (+10) through it; the 'G' magic at the base
; is still the gate. With no engine published the pointer
; aims at gtled_dummy below, a kernel-owned header whose
; magic is 0, so the classic path keeps its state there
; and every state access below is one indirect form. A
; manually loaded seat image (R .GTLEDIT / R GTLEDIT /
; T GTLEDIT) is adopted at the next GETLIN when no engine
; is published, preserving the explicit-load behaviour;
; USE -u clears the seat magic and the pointer, so a
; detached engine is not re-adopted. The seat is now a
; placement default of the loaders, not an ABI: moving
; the engine is a loader change plus reassembling the
; (still position-dependent) image for its new base.
;   hl = buffer, b = max chars -> a = length, buffer
;   0-terminated, hl = buffer on return.
i_getlin:
        push    bc
        push    de
        push    hl
        ld      hl, (GTLED_PTR)         ; published engine?
        ld      a, h
        or      l
        jr      z, gl_adopt             ; none: maybe manual
        push    hl
        ld      de, gtled_dummy
        or      a
        sbc     hl, de
        pop     hl
        jr      nz, gl_haveptr          ; a real engine base
gl_adopt:
        ld      a, (GTLED_SEAT)         ; manually loaded
        cp      'G'                     ; seat image?
        ld      hl, gtled_dummy
        jr      nz, gl_setptr
        ld      hl, GTLED_SEAT          ; adopt it
gl_setptr:
        ld      (GTLED_PTR), hl
gl_haveptr:
        push    hl
        pop     ix                      ; ix = header base
        pop     hl                      ; buffer
        push    hl
        ld      (ix + 4), l             ; header state: base
        ld      (ix + 5), h
        xor     a
        ld      (ix + 6), a             ; pos = 0
        ld      (ix + 7), a             ; len = 0
        ld      a, (GTLED_INHIBIT)      ; a program that
        or      a                       ; overwrote the EPOOL
        jr      z, gl_loop              ; seat (SCC/SCI) sets
        xor     a                       ; this: history off
        ld      (ix + 3), a             ; until the shell
                                        ; prompt clears it
gl_loop:
        IF      DEFINED HAS_POLLHOOK
        ld      de, (cur_x)             ; e = x, d = y (the
        ld      hl, GTLIN_ACT           ; pair is consecutive)
        ld      (hl), 1                 ; roadmap 104: tell the
        inc     hl                      ; polling modules that
        ld      (hl), e                 ; GETLIN is waiting and
        inc     hl                      ; where the cursor cell
        ld      (hl), d                 ; is (ACT/X/Y consecutive,
                                        ; spec 2.9)
        ENDIF
        call    C_KEYIN
        IF      DEFINED HAS_POLLHOOK
        push    af
        xor     a
        ld      (GTLIN_ACT), a
        pop     af
        ENDIF
        ld      ix, (GTLED_PTR)         ; KEYIN may clobber ix
        cp      00dh
        jr      z, gl_enter
        cp      008h
        jr      z, gl_bsdel
        cp      07fh
        jr      z, gl_bsdel
        cp      020h
        jr      c, gl_edit              ; control codes: engine
        cp      07fh
        jr      nc, gl_loop             ; ignore >= 07fh
        ; printable: mid-line goes to the engine, at the end
        ; the character is appended (classic path)
        ld      c, a                    ; c = char
        ld      a, (ix + 6)             ; pos
        cp      (ix + 7)                ; pos == len?
        ld      a, c
        jr      nz, gl_edit             ; pos != len: engine
        ld      a, (ix + 7)             ; len
        cp      b
        jr      nc, gl_loop             ; buffer full: drop char
        ld      l, (ix + 4)             ; base
        ld      h, (ix + 5)
        ld      e, a
        ld      d, 0
        add     hl, de                  ; hl = base + len
        ld      (hl), c                 ; store the char
        inc     (ix + 6)                ; pos++
        inc     (ix + 7)                ; len++
        ld      a, c
        call    C_CONOUT                ; echo
        jr      gl_loop
gl_bsdel:
        ld      c, a                    ; c = key (08h or 7fh)
        ld      a, (ix + 6)             ; pos
        cp      (ix + 7)                ; pos == len?
        jr      z, gl_bsend             ; at the end: both = BS
        ld      a, c
        jr      gl_edit                 ; mid-line: engine
gl_bsend:
        ld      a, (ix + 7)             ; len
        or      a
        jr      z, gl_loop
        dec     a
        ld      (ix + 6), a             ; pos = len - 1
        ld      (ix + 7), a             ; len--
        ld      hl, gl_bsseq
        call    C_PRTMSG                ; BS, space, BS
        jr      gl_loop
gl_edit:
        ld      c, a                    ; save the key code (the
                                        ; engine clobbers c)
        ld      a, (ix)                 ; magic gate
        cp      'G'
        jr      nz, gl_loop             ; no engine: ignore
        ld      a, c                    ; a = code, b = max
        ld      de, gl_loop             ; return into the loop
        jr      gl_dispatch
gl_bsseq:
        db      008h, ' ', 008h, 0
; gtled_dummy: kernel-owned header for the no-engine form.
; Magic 0 keeps the gate shut; base/pos/len (+4/+6/+7) are
; the classic path's state. Published in GTLED_PTR by
; GETLIN itself when no loader has published an engine.
gtled_dummy:
        ds      10
gl_enter:
        ld      l, (ix + 4)             ; base
        ld      h, (ix + 5)
        ld      a, (ix + 7)             ; len
        ld      e, a
        ld      d, 0
        add     hl, de                  ; hl = base + len
        ld      (hl), d                 ; terminate
        ld      a, (ix)                 ; engine resident?
        cp      'G'
        jr      nz, gl_ent2
        ld      a, 00dh                 ; history commit code:
                                        ; the engine forwards it
                                        ; to .HISTMOD when that
                                        ; is resident (gtledit.z80)
        ld      de, gl_ent2
; gl_dispatch: a = code, de = return address; tail-jump
; to the engine entry (header +10).  Shared by the edit
; dispatch and the Enter history commit.
gl_dispatch:
        push    de
        ld      hl, (GTLED_PTR)
        ld      de, 10
        add     hl, de                  ; engine entry (+10)
        jp      (hl)
gl_ent2:
        call    C_CRLF
        ld      ix, (GTLED_PTR)         ; engine/CRLF may
                                        ; have clobbered ix
        ld      a, (ix + 7)             ; a = length
        pop     hl
        pop     de
        pop     bc
        ret

; CLRSCR (6): clear the text screen, cursor to (0,0)
i_clrscr:
        push    bc
        push    de
        push    hl
        ld      hl, 0
        push    hl
        ld      de, 2048
        call    clr_range
        pop     hl                      ; cursor home (cur_y
        ld      (cur_x), hl             ; is cur_x + 1)
        pop     hl
        pop     de
        pop     bc
        ret

; LOCATE (7): set the cursor. h = x (0..width-1; values
; past the current width clamp to the last column,
; roadmap 232), l = y (0..rows-1; past the current row
; count clamps to the last row, spec 13.6)
i_locate:
        ld      a, (scr_w)
        dec     a
        cp      h
        jr      c, il_x                 ; clamp: A = width-1
        ld      a, h
il_x:
        ld      (cur_x), a
        ld      a, (scr_h)
        dec     a
        cp      l
        jr      c, il_y                 ; clamp: A = rows-1
        ld      a, l
il_y:
        ld      (cur_y), a
        ret

; CURGET (36): get the cursor position, the LOCATE
; counterpart (2026-12-25).  -> H = x, L = y (the
; LOCATE input shape), carry clear.  Programs must
; use this service, not read the shared cur_x cell
; directly; the cell is kernel-internal state.
i_curget:
        ld      hl, (cur_x)             ; l = x, h = y (the
        ld      a, l                    ; pair is consecutive);
        ld      l, h                    ; swap into LOCATE form
        ld      h, a
        or      a
        ret

; HEXOUT (8): print a as two hex digits
i_hexout:
        push    af
        rrca
        rrca
        rrca
        rrca
        call    hex_digit
        pop     af
        ; fall into hex_digit (tail call, roadmap 110 shrink)
hex_digit:
        and     00fh
        cp      00ah
        jr      nc, hd_alpha
        add     a, '0'
        jr      hd_out
hd_alpha:
        add     a, 'A' - 10
hd_out:
        jp      C_CONOUT

; HEX16 (9): print hl as four hex digits (hl preserved)
i_hex16:
        ld      a, h                    ; HL kept (HEXOUT keeps
        call    C_HEXOUT                ; it); A is not part of
        ld      a, l                    ; the HEX16 contract
        jp      C_HEXOUT

