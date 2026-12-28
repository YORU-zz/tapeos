; mmllib.inc - MML driver (MMLDRV) client library for
; TOSD programs (interface-spec section 2.18). MMLDRV
; is the module-side music driver on top of the PSG
; core-service layer (section 14.1, RST 08H 80H-82H):
; it interprets MML text for the three PSG tone
; channels and schedules note on/off at a nominal
; 60 Hz tick. The nucleus is not touched (kernel
; +/-0 bytes): the driver body lives in the MM pool
; under the name "MMLDRV" (RMM shape, spec 2.9),
; installed by running MMLDRV once after N I.
;
; Drive modes (function 5):
;   0 polling: the consumer calls mml_tick once per
;     1/60 s (a game loop's frame pace, e.g. after
;     its vsync wait). The stock X1 has no readable
;     V-Sync and no CTC, so the tick source is the
;     consumer's frame loop by design.
;   1 CTC: Z80 CTC channel 0 (turbo / protagonist
;     configuration, ports 1FA0h) timer interrupts
;     in IM 2 drive the tick. Claiming the mode
;     takes exclusive ownership of CTC channel 0
;     and of the IM 2 vector page while claimed;
;     the driver sets IM 2 and I but does NOT EI:
;     the consumer enables interrupts when its own
;     critical sections allow it, and the shell's
;     DI state is never changed behind its back.
;     Releasing (mode 0, or STOP in the installer)
;     resets the channel and restores the saved I
;     register with IM 1; the consumer must DI
;     before release if it had EI.
;   2 auto: CTC when detection answers, else
;     polling. Detection writes a time constant to
;     channel 0 and reads it back (two values), so
;     auto mode also claims channel 0 while probing.
;
; While any channel is playing the driver owns the
; PSG: direct PSG service calls by the consumer
; during playback are not arbitrated.
;
; MML syntax (case-insensitive, spaces ignored):
;   C D E F G A B [# + -] [length] [.]  note
;   R [length] [.]                      rest
;   X [length] [.]                      noise burst
;   O1..O8, < >                         octave
;   L<length>                           default length
;   T<32..255>                          tempo (quarter/min)
;   V<0..15>                            volume
;   &                                   tie to next note
;   [ ... ]n                            repeat the bracket
;                                       body n times in total
;                                       (n = 1..255, omitted
;                                       = 2, nesting depth 4;
;                                       state changes inside
;                                       persist across passes)
; Length is the denominator (4 = quarter); an
; explicit length after a note overrides L. A dot
; adds half. Defaults: O4 L4 T120 V12. The string
; is NUL-terminated. Play copies it into the
; driver's per-channel buffer when it fits
; (<= 255 chars), so the caller need not keep it
; alive and function 6 can read it back; longer
; strings keep the legacy pointer form and must
; stay valid while the channel plays. An invalid
; character stops the channel and records the
; error (function 4).
;
; The including program defines, before the include:
;   IOCS_BASE   IOCS table address (0xE400 / 0xC400)
; and includes src/nmlib.inc before this file.
;
; Resident body layout (name "MMLDRV", MM pool):
;   +0..2   magic "MML", +3 version (3)
;   +4      drive mode (0 polling, 1 CTC)
;   +5      playing mask (bit per channel)
;   +6      CTC presence (0 unknown, 1 yes, 2 no)
;   +7      busy guard (tick re-entry)
;   +8..9   tick counter (LE16, wraps)
;   +10     saved I register (CTC claim)
;   +11     CTC claimed flag
;   +12     last error code
;   +13..31 reserved
;   +32     interface entry
;   +64     channel state, 3 x 24 bytes:
;             +0 ptr, +2 remaining ticks,
;             +4 gate ticks, +6 octave, +7 deflen,
;             +8 volume, +9 tempo, +10 flags
;             (bit0 playing, bit1 loop, bit2 tie,
;             bit3 noise, bit4 error, bit5 buffered
;             in the driver readback buffer),
;             +11 loop start ptr, +13 tie period,
;             +15 repeat depth, +16..19 repeat
;             counts per level, +20..23 reserved
;   past the code image, still inside the named
;   pool area (13 blocks): 3 x 256-byte per-channel
;   MML readback buffers, written by play before
;   any readback (not part of the file image).
;
; Interface entry (called at base + 32):
;   A = function
;   0 query   -> A = version, B = mode,
;                C = playing mask, D = CTC presence
;   1 play    B = channel 0..2, C = flags
;                (bit0 = loop whole string),
;                HL = MML string. Starts at once
;                (first event sounds immediately).
;   2 stop    B = channel, or 0FFh = all channels
;   3 tick    advance one 1/60 s tick (polling
;                drive; harmless in CTC mode)
;   4 status  B = channel -> A = flags (as state
;                +10), HL = remaining ticks
;   5 setmode B = 0 polling / 1 CTC / 2 auto
;                -> A = resulting mode; carry set
;                when CTC was requested (1) but is
;                absent (mode stays polling)
;   6 getmml  B = channel, C = destination
;                capacity incl. NUL (0 = 256),
;                HL = destination -> A = 0,
;                HL = chars copied, DE = playback
;                offset in chars (0FFFFh in the
;                long-string pointer form). The
;                buffer is retained after stop /
;                end of tune until the next play
;                on the channel. Carry + A = 7
;                when truncated (destination
;                still NUL-terminated), 8 when no
;                MML was ever set on the channel
;   Errors: carry set, A = code: 1 no MMLDRV
;   resident (library side), 2 bad argument,
;   3 no CTC, 4 busy, 5 unknown function,
;   6 MML parse error (status flag bit4),
;   7 readback truncated, 8 no MML set on the
;   channel. Success A = 0
;   (query / status / setmode excepted). The entry
;   preserves IX/IY and destroys AF/BC/DE/HL
;   except for the documented returns. Play, stop
;   and tick are not reentrant against each other;
;   the tick guard drops a tick that arrives while
;   the driver is inside play/stop/tick.
;
; Library routines (errors carry set + A = code):
;   mml_base    -> HL = MMLDRV body base
;   mml_query   -> as function 0
;   mml_play    B = channel, C = flags, HL = MML
;   mml_stop    B = channel / 0FFh
;   mml_tick
;   mml_status  B = channel -> A/HL as function 4
;   mml_setmode B = mode -> A = resulting mode
;   mml_getmml  B = channel, C = capacity (0 = 256),
;               HL = destination -> HL/DE as fn 6

MML_IFACE_OFF   equ     32
MML_POLL        equ     0
MML_CTC         equ     1
MML_AUTO        equ     2
MML_LOOP        equ     1
MML_BUFSIZE     equ     256             ; per-channel buffer
                                        ; (255 chars + NUL)

mml_name:
        db      "MMLDRV    "            ; 10 bytes

; mml_base: -> HL = base, or carry + A = 1.
mml_base:
        ld      hl, mml_name
        xor     a                       ; kind 0: MM pool
        call    nm_find
        jr      c, mmb_none
        or      a
        ret
mmb_none:
        ld      a, 1
        scf
        ret

; mml_call: A = function; B/C/HL as defined.
mml_call:
        ld      (mml_fn), a
        ld      (mml_bc), bc
        ld      (mml_hl), hl
        call    mml_base
        jr      c, mmc_none
        ld      de, MML_IFACE_OFF
        add     hl, de
        ld      (mml_ent), hl
        ld      a, (mml_fn)
        ld      bc, (mml_bc)
        ld      hl, (mml_hl)
        push    hl
        ld      hl, (mml_ent)
        ex      (sp), hl
        ret                             ; tail-jump
mmc_none:
        ld      a, 1
        scf
        ret

mml_query:
        xor     a
        jr      mml_call
mml_play:
        ld      a, 1
        jr      mml_call
mml_stop:
        ld      a, 2
        jr      mml_call
mml_tick:
        ld      a, 3
        jr      mml_call
mml_status:
        ld      a, 4
        jr      mml_call
mml_setmode:
        ld      a, 5
        jr      mml_call
mml_getmml:
        ld      a, 6
        jr      mml_call

mml_fn:         db      0
mml_bc:         dw      0
mml_hl:         dw      0
mml_ent:        dw      0
