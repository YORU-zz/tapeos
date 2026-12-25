; serial_x1.inc - X1 serial IOCS bodies, RTGET, BEEP v1, BREAK,
; the C (date) shell command and the reserved seats.
; (roadmap 26, debugger improvement / ep.56 job)
;
; This file exists because the K command and the long help
; text were demoted out of the X1 shell (see debugger-ep56.md):
; the room they freed is spent here.
;
;   IOCS 21 BEEP   - real body v1: PSG channel A, fixed note
;   IOCS 22 RTGET  - real body: sub-CPU calendar (0xED/0xEF)
;   IOCS 23 BREAK  - real body: flag set by kb_poll (see
;                    console.inc), read-and-clear here
;   IOCS 28 SIN    - NEW entry: blocking serial receive
;   IOCS 29 SOUT   - NEW entry: serial transmit
;   IOCS 30 SPOLL  - NEW entry: serial receive poll
;
; The serial bodies sit on the RS-232C board (roadmap 27):
; i8251 at I/O 0x0C00 (data) / 0x0C01 (control/status),
; 9600 bps x16 nominal. The register-level driver mirrors
; rs232c/src/usart.inc; the chip is initialised lazily on
; first use (ser_ready), with the same mode/command words.
;
; Kernel-core diet (2026-12-22): in the separated nucleus
; build the SIN/SOUT/SPOLL and BEEP bodies live in the
; .SEROVL demand-loaded overlay (src/serovl.z80, seat
; 0xEFA0, the .SYSOVL pattern); this file keeps only the
; IOCS stubs below. Overlay absent from both drives =
; defined failure (SIN/SPOLL A = 0 + carry, SOUT/BEEP
; A preserved + carry, silent). RTGET stays resident
; (FS-module timestamp callers run with the FSMVEN
; veneer on the stack; a demand load would overwrite
; it), BREAK stays (CONOUT polling path) and
; cursor_hook stays (HOOKSV ledger seat). The legacy
; single-image build (tapeos_4800.z80, no NUCLEUS)
; keeps the inline bodies unchanged.

        IF      DEFINED NUCLEUS
; IOCS 28 SIN stub: .SEROVL entry 0. Success A = byte
; (mirrored into HL = byte here, the Tiny Scheme (call)
; contract); overlay absent A = 0 + carry. BC/DE
; preserved (the trampoline restores them).
i_sin:
        push    bc
        push    hl
        ld      c, 0c0h                 ; entry 0 + A0/HL flags
        ld      hl, serovl_name
        jp      ovl_tramp

; IOCS 29 SOUT stub: .SEROVL entry 1. A = byte in/out;
; overlay absent A preserved + carry. BC/DE/HL preserved.
i_sout:
        push    bc
        push    hl
        ld      c, 1
        ld      hl, serovl_name
        jp      ovl_tramp

; IOCS 30 SPOLL stub: .SEROVL entry 2. A = 1/0, carry
; clear; overlay absent A = 0 + carry. BC/DE/HL preserved.
i_spoll:
        push    bc
        push    hl
        ld      c, 082h                 ; entry 2 + A0 flag
        ld      hl, serovl_name
        jp      ovl_tramp
serovl_name:
        db      ".SEROVL   "
PSG_LATCH       equ     01c00h          ; PSG register latch
PSG_DATA        equ     01b00h          ; PSG data write/read
        ELSE
SER_DATA        equ     00c00h          ; i8251 data
SER_CTL         equ     00c01h          ; i8251 control/status
PSG_LATCH       equ     01c00h          ; PSG register latch
PSG_DATA        equ     01b00h          ; PSG data write/read

; ---------------------------------------------------------------
; ser_init: one-time i8251 initialisation (mode reset, then
; mode 4eh = x16, 8 data bits, no parity, 1 stop; command
; 37h = TxEN + DTR + RxE + RTS). No registers clobbered
; except af / bc.
; ---------------------------------------------------------------
; The sequence is unrolled, not a counted loop:
; B is the port high byte for out (c), so a djnz
; counter in B would walk the port away from
; 0x0C01 and the chip would never initialise
; (found 2026-12-25 by the /DEV/SE PTY check:
; TxEN/RxE stayed off, SOUT silently dropped).
ser_init:
        ld      a, (ser_ready)
        or      a
        ret     nz
        push    bc
        ld      bc, SER_CTL
        xor     a                       ; dummy writes x3
        out     (c), a
        out     (c), a
        out     (c), a
        ld      a, 040h                 ; internal reset
        out     (c), a
        ld      a, 04eh                 ; mode: x16, 8N1
        out     (c), a
        ld      a, 037h                 ; TxEN|DTR|RxE|RTS
        out     (c), a
        pop     bc
        ld      a, 1
        ld      (ser_ready), a
        ret

; ---------------------------------------------------------------
; IOCS 28 SIN: block until one byte arrives.
;   -> a = byte, l = byte, carry clear. bc / de preserved,
;   h clobbered (l is the documented return mirror, so that
;   the Tiny Scheme (call) primitive can pick the byte up).
; ---------------------------------------------------------------
i_sin:
        push    bc
        call    ser_init
        ld      bc, SER_CTL
isin_w:
        in      a, (c)
        and     002h                    ; RxRDY
        jr      z, isin_w
        ld      bc, SER_DATA
        in      a, (c)
        ld      l, a
        ld      h, 0                    ; HL = the byte, so the
        pop     bc                      ; (call) primitive and
        or      a                       ; other HL readers see a
        ret                             ; clean value; carry clear

; ---------------------------------------------------------------
; IOCS 29 SOUT: transmit one byte.
;   a = byte in, a = byte out. bc / de / hl preserved.
; ---------------------------------------------------------------
i_sout:
        push    bc
        push    hl
        ld      l, a
        call    ser_init
        ld      bc, SER_CTL
isout_w:
        in      a, (c)
        and     001h                    ; TxRDY
        jr      z, isout_w
        ld      bc, SER_DATA
        ld      a, l
        out     (c), a
        pop     hl
        pop     bc
        ret

; ---------------------------------------------------------------
; IOCS 30 SPOLL: is a received byte waiting?
;   -> a = 1 if a byte is ready, 0 if not; carry clear.
;   bc / de / hl preserved.
; ---------------------------------------------------------------
i_spoll:
        push    bc
        call    ser_init
        ld      bc, SER_CTL
        in      a, (c)
        and     002h                    ; RxRDY
        jr      z, ispo_dn              ; a = 0, not ready
        ld      a, 1
ispo_dn:
        pop     bc
        or      a                       ; carry clear
        ret

        ENDIF

; ---------------------------------------------------------------
; IOCS 22 RTGET: read the sub-CPU calendar into the 6-byte
; buffer at hl: +0 year (two digits), +1 month 1..12,
; +2 day 1..31, +3 hour 0..23, +4 minute, +5 second, all
; binary. Carry set if the calendar answers nonsense.
; (The buffer contract was fixed by Tiny Scheme's (date) /
; (time), roadmap 32; this is the body they waited for.)
; Wire order of the sub-CPU replies (datcnt counts down):
; 0xED gives year, (month<<4)|weekday, day; 0xEF gives
; hour, minute, second - all BCD except the month nibble.
; ---------------------------------------------------------------
i_rtget:
        push    bc
        push    de
        push    hl
        ld      (rt_ptr), hl
        ld      hl, rt_buf
        ld      e, 0edh                 ; date get
        call    rt_xfer
        ld      hl, rt_buf + 3
        ld      e, 0efh                 ; time get
        call    rt_xfer
        ld      hl, (rt_ptr)
        ld      de, rt_buf
        ld      b, 6
rt_fld:
        ld      a, (de)
        inc     de
        ld      c, a
        ld      a, b
        cp      5
        ld      a, c
        jr      z, rt_month             ; field 1: month nibble
        call    bcd2bin
        jr      rt_store
rt_month:
        and     0f0h
        rrca
        rrca
        rrca
        rrca
rt_store:
        ld      (hl), a
        inc     hl
        djnz    rt_fld
        ld      hl, (rt_ptr)
        inc     hl
        ld      a, (hl)                 ; month range check
        cp      1
        jr      c, rt_bad
        cp      13
        jr      nc, rt_bad
        or      a                       ; carry clear
        jr      rt_out
rt_bad:
        scf
rt_out:
        pop     hl
        pop     de
        pop     bc
        ret

; rt_xfer: sub-CPU transaction, e = command, hl = dest for
; the 3 reply bytes (wire order). Mirrors kb_raw's waits:
; PPIB bit6 = write busy, bit5 = no data pending.
rt_xfer:
        push    bc
        call    tp_waitwr
        ld      bc, SUBCPU
        ld      a, e
        out     (c), a
        call    tp_waitwr
        ld      b, 3
rtx_lp:
        push    bc
        ld      bc, PPIB
rtx_w2:
        in      a, (c)
        and     020h
        jr      nz, rtx_w2
        ld      bc, SUBCPU
        in      a, (c)
        ld      (hl), a
        inc     hl
        pop     bc
        djnz    rtx_lp
        pop     bc
        ret

; bcd2bin: a = packed BCD -> a = binary. bc preserved.
bcd2bin:
        push    bc
        ld      b, a
        and     00fh
        ld      c, a                    ; low digit
        ld      a, b
        and     0f0h
        rrca
        rrca                            ; a = high digit * 4
        ld      b, a
        rrca
        rrca                            ; a = high digit
        add     a, b                    ; * 5
        add     a, a                    ; * 10
        add     a, c
        pop     bc
        ret

; ---------------------------------------------------------------
; IOCS 21 BEEP: .SEROVL entry 3 in the nucleus build
; (body in src/serovl.z80); overlay absent = silent,
; A preserved + carry. All registers preserved except
; af. The single-image build keeps the inline body.
; ---------------------------------------------------------------
        IF      DEFINED NUCLEUS
i_beep:
        push    bc
        push    hl
        ld      c, 3
        ld      hl, serovl_name
        jp      ovl_tramp
cursor_ret:                             ; shared bare RET: the
        ret                             ; cursor_hook JP bottom
        ELSE
; ---------------------------------------------------------------
; IOCS 21 BEEP v1: one fixed note on PSG channel A
; (about 880 Hz, about 0.15 s), then mute. The full sound
; driver is wish 17's later work; this body only proves the
; seat. PSG: latch = 0x1C00, data = 0x1B00. Register values
; stay readable after the call (period in regs 0/1, volume
; reg 8 back to 0), which is how the test program verifies
; the body ran. All registers preserved except af.
; ---------------------------------------------------------------
i_beep:
        push    bc
        push    de
        push    hl
        ld      hl, beep_seq            ; reg/value pairs:
        ld      b, 4                    ; period 142 (~880 Hz),
beep_lp:                                ; tone A only, vol 15
        ld      a, (hl)
        inc     hl
        ld      e, (hl)
        inc     hl
        call    psg_w
        djnz    beep_lp
        ld      hl, 9000                ; ~0.15 s at 4 MHz
beep_w:
        dec     hl
        ld      a, h
        or      l
        jr      nz, beep_w
        ld      a, 8                    ; mute
        ld      e, 0
        call    psg_w
        pop     hl
        pop     de
        pop     bc
cursor_ret:                             ; shared bare RET: the
        ret                             ; cursor_hook JP bottom

        ENDIF

        IF      NOT DEFINED NUCLEUS
beep_seq:
        db      0, 08eh, 1, 0, 7, 03eh, 8, 00fh
        ENDIF

; psg_w: a = register, e = value. Returns A = E
; (register number is NOT preserved); BC preserved.
psg_w:
        push    bc
        ld      bc, PSG_LATCH
        out     (c), a
        ld      bc, PSG_DATA
        ld      a, e
        out     (c), a
        pop     bc
        ret

; ---------------------------------------------------------------
; IOCS 23 BREAK: report the break flag.
;   -> a = 1 if ESC was pressed during CONOUT output since
;   the last BREAK call, else 0; the flag is cleared either
;   way. Carry clear. The flag itself is set by kb_poll
;   (console.inc, X1 builds only) when it sees the ESC press
;   edge while a program prints - no interrupt conversion,
;   the CONOUT polling path carries it (brief addendum 4).
;   The key is NOT consumed: INKEY still sees it.
; ---------------------------------------------------------------
i_break:
        push    hl
        ld      hl, brk_flag
        ld      a, (hl)
        ld      (hl), 0
        pop     hl
        or      a                       ; carry clear
        ret

; Roadmap 163-S2: cmd_date / dec2 / msg_cent / date_buf moved
; to cmd_date.inc (a front file); serial_x1.inc keeps only the
; machine layer (RTGET seat, BREAK flag, cursor seat).

; ---------------------------------------------------------------
; Reserved seats (space held in the shell body, addresses
; are part of the build, contents are placeholders).
;
; Cursor seat (wish 23): CONOUT calls cursor_hook once per
; character (X1 builds). The hook contract: preserve all
; registers, return quickly; a = the character about to be
; printed. The seat behind it is where the cursor drawing
; implementation will live.
;
; Roadmap 173's provisional blinking-cursor unit lived
; in this seat until roadmap 104: the blink is now the
; BLINK resident module on the polling hook (spec 2.9),
; driven from KEYIN's wait loop through POLLVEC, and
; GETLIN brackets its wait with the GTLIN_ACT / GTLIN_X /
; GTLIN_Y notification cells instead of calling the unit
; directly. The seat keeps only the cursor_hook entry.
;
; HOOKSV v2 (spec 2.15): the entry is a JP instruction,
; i.e. a JP resource the hook manager can chain stages
; onto (resource 4). Its bottom is the shared bare RET
; at cursor_ret, so the unmanaged behaviour is exactly
; the old bare-RET seat. The address is a ledger seat
; (tools/address-ledger.json, cursor-hook); HOOKSV
; pre-registers it from that contract address, so a
; move updates the ledger, this comment's seat and
; src/hooksv.z80 in the same change. RHFMT's origin is
; the byte after this JP (ledger size 3).
; ---------------------------------------------------------------
cursor_hook:
        jp      cursor_ret

; ---------------------------------------------------------------
; Resident Scheme seat (wishes 22/24) was here: 128 bytes of
; zeros reserved for the entry stub of a shell-resident
; Tiny Scheme core (roadmap 61, init/eval/call gate).
; Removed in roadmap 163-S1: the X1 shell body had 4 bytes
; of headroom left, and the service-table interface needs
; about 120 bytes. The seat held no code (it was zeros)
; and nothing referenced it. When roadmap 61 lands, its
; gate registers through the shell service table (spec 11)
; instead of a fixed seat - the fixed reservation predates
; the service-layer design and is superseded by it.
; ---------------------------------------------------------------

; ---------------------------------------------------------------
; Work area (inside the shell body, like the other X1 vars)
; ---------------------------------------------------------------
        IF      DEFINED NUCLEUS
brk_flag        equ     0e2e8h         ; 232 shrink hole cells
                                        ; (GTLEDIT seat tail,
rt_ptr          equ     0e2f2h         ; boot-cleared) and the
rt_buf          equ     0e362h         ; NAMEBUF tail hole (6B)
        ELSE
ser_ready:
        db      0
brk_flag:
        db      0
rt_ptr:
        dw      0
rt_buf:
        ds      6
        ENDIF
; (date_buf moved to cmd_date.inc in roadmap 163-S2.)
