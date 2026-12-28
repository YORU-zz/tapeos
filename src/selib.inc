; selib.inc - sound-effect driver (SEDRV) client
; library for TOSD programs (interface-spec section
; 2.19). SEDRV is the module-side effect driver,
; separate from the MML music driver (section 2.18):
; three effect voices, one per PSG channel, driven
; by consumer polling ticks from the game loop, on
; top of the PSG core-service layer (section 14.1,
; RST 08H 80H-82H). The nucleus is not touched
; (kernel +/-0 bytes): the driver body lives in the
; MM pool under the name "SEDRV" (RMM shape, spec
; 2.9), installed by running SEDRV once after N I.
;
; Voice allocation (B34 multi-voice): a play request
; takes a free voice in base, base+1, base+2 order
; (mod 3; base default 2, function 6 sets it), so
; the first effect lands on the base channel exactly
; as the one-voice driver did, and further effects
; fill the remaining channels. When all three voices
; sound, the oldest voice is stolen: the
; multi-voice form of the novel's last-wins rule.
; There is no queue and no busy error. Play returns
; the allocated channel in B. A bad request (range-
; outside preset / parameter block) is refused and
; leaves every sounding voice untouched.
;
; Arbitration with BGM (MMLDRV), the design point:
; the PSG service layer only executes requests in
; sequence, so the two drivers never corrupt each
; other's register writes; what needs a rule is
; channel ownership. Each SE voice steals its
; channel: every SE tick re-asserts the channel's
; period / noise period, mixer bits and volume, so
; a BGM note event on a stolen channel is
; overwritten again at the next SE tick (at most a
; sub-tick blip). When an effect ends SEDRV mutes
; only its channel; BGM parts on other channels are
; never touched, and a BGM part on a stolen channel
; returns by itself at its next note event (a note
; still sustaining across the effect stays muted
; until then, because the PSG service has no
; register read-back to save/restore from). With
; one effect at a time the recommended composition
; is the novel's 2-channel BGM plus the SE channel
; (ep.21); three simultaneous effects steal the
; whole PSG and BGM returns channel by channel as
; effects end. The mixer register is computed over
; all voices as "tone on where no noise voice
; sounds, noise on for noise voices" (the same
; convention MMLDRV's mixer recompute uses); a BGM
; noise part on a channel without an SE noise voice
; would gain its tone bit until its next event - a
; documented limitation, avoided by keeping BGM
; noise on the base SE channel or off. Several
; noise voices share the one noise-period register:
; the voice asserted last in a tick (highest
; channel) wins the period for that tick.
;
; Ticks are consumer polling (nominal 60 Hz, the
; game loop's frame pace). SE tick may be called
; while MMLDRV runs in CTC interrupt mode: the MML
; handler can interleave between SE register
; writes, which is harmless for the reason above.
; SEDRV itself claims no interrupt.
;
; Effects are either presets (function 1) or a
; parameter block (function 2, copied at play):
;   +0 period LE16 (tone period 1..4095, or noise
;      period 0..31 when flags bit0 set)
;   +2 sweep LE16 signed (added to the period each
;      tick; clamped to the period range)
;   +4 length LE16 ticks (>= 1)
;   +6 start volume 0..15
;   +7 flags (bit0 = noise; other bits must be 0)
; Volume decays linearly: vol = start * remaining
; / length, recomputed each tick.
;
; Presets (function 1, B = id):
;   0 SHOOT   tone 200, sweep +30, 8 ticks, vol 12
;   1 EXPLODE noise 8, sweep +1, 30 ticks, vol 15
;   2 PICKUP  tone 300, sweep -20, 10 ticks, vol 12
;   3 HIT     noise 4, sweep 0, 6 ticks, vol 14
;   4 JUMP    tone 500, sweep -40, 12 ticks, vol 11
;   5 BEEP    tone 239, sweep 0, 6 ticks, vol 12
;
; The including program defines, before the include:
;   IOCS_BASE   IOCS table address (0xE400 / 0xC400)
; and includes src/nmlib.inc before this file.
;
; Resident body layout (name "SEDRV", MM pool,
; 5 blocks):
;   +0..2   magic "SED", +3 version (2)
;   +4      base channel (0..2, default 2)
;   +5      playing mask (bit per channel)
;   +6      most recent voice channel (0FFh none)
;   +7      play sequence counter
;   +18..19 tick counter (LE16, wraps)
;   +20..31 scratch
;   +32     interface entry
;   +64     voice state, 3 x 16 bytes (voice i on
;           PSG channel i): +0 playing, +1 flags
;           (bit0 noise), +2 current volume,
;           +3 preset id, +4 remaining ticks,
;           +6 period, +8 sweep, +10 length
;           ticks, +12 start volume, +13 play
;           sequence, +14..15 reserved
;
; Interface entry (called at base + 32):
;   A = function
;   0 query   -> A = version, B = base channel,
;                C = playing mask, D = most recent
;                preset id (0FFh none/parameter)
;   1 play    B = preset id 0..5 -> B = channel
;   2 playp   HL = parameter block -> B = channel
;   3 stop    stop every voice, mute their channels
;   4 tick    advance one 1/60 s tick (polling)
;   5 status  -> A = flags (bit0 any playing,
;                bit1 any noise), B = volume,
;                C = preset id, HL = remaining
;                (volume/preset/remaining of the
;                most recent voice)
;   6 setchan B = base channel 0..2 (stops all)
;   7 stopvoice   B = channel: stop that voice
;   8 statusvoice B = channel -> A/B/C/HL as
;                function 5 for that voice
;   Errors: carry set, A = code: 1 no SEDRV
;   resident (library side), 2 bad argument,
;   5 unknown function. Success A = 0 (query /
;   status excepted; play returns B = channel).
;   The entry preserves IX/IY and destroys
;   AF/BC/DE/HL except for the documented returns.
;
; Library routines (errors carry set + A = code;
; with no SEDRV resident every call is the defined
; failure carry + A = 1, so a game degrades to
; silence by ignoring carry):
;   se_base     -> HL = SEDRV body base
;   se_query    -> as function 0
;   se_play     B = preset id -> B = channel
;   se_playp    HL = parameter block -> B = channel
;   se_stop     stop every voice
;   se_tick
;   se_status   -> A/B/C/HL as function 5
;   se_setchan  B = base channel
;   se_stopvoice   B = channel
;   se_statusvoice B = channel -> A/B/C/HL

SE_IFACE_OFF    equ     32
SE_SHOOT        equ     0
SE_EXPLODE      equ     1
SE_PICKUP       equ     2
SE_HIT          equ     3
SE_JUMP         equ     4
SE_BEEP         equ     5
SE_NOISE        equ     1

se_name:
        db      "SEDRV     "            ; 10 bytes

; se_base: -> HL = base, or carry + A = 1.
se_base:
        ld      hl, se_name
        xor     a                       ; kind 0: MM pool
        call    nm_find
        jr      c, seb_none
        or      a
        ret
seb_none:
        ld      a, 1
        scf
        ret

; se_call: A = function; B/HL as defined.
se_call:
        ld      (se_fn), a
        ld      (se_bc), bc
        ld      (se_hl), hl
        call    se_base
        jr      c, sec_none
        ld      de, SE_IFACE_OFF
        add     hl, de
        ld      (se_ent), hl
        ld      a, (se_fn)
        ld      bc, (se_bc)
        ld      hl, (se_hl)
        push    hl
        ld      hl, (se_ent)
        ex      (sp), hl
        ret                             ; tail-jump
sec_none:
        ld      a, 1
        scf
        ret

se_query:
        xor     a
        jr      se_call
se_play:
        ld      a, 1
        jr      se_call
se_playp:
        ld      a, 2
        jr      se_call
se_stop:
        ld      a, 3
        jr      se_call
se_tick:
        ld      a, 4
        jr      se_call
se_status:
        ld      a, 5
        jr      se_call
se_setchan:
        ld      a, 6
        jr      se_call
se_stopvoice:
        ld      a, 7
        jr      se_call
se_statusvoice:
        ld      a, 8
        jr      se_call

se_fn:          db      0
se_bc:          dw      0
se_hl:          dw      0
se_ent:         dw      0
