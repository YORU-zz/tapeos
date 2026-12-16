; hooklib.inc - hook-manager (HOOKSV) client library
; for TOSD programs (interface-spec section 2.15).
; HOOKSV is the module-side manager (RMM shape, spec
; 2.9) for the IOCS KEYIN / CONOUT transformation
; chains and the GETLIN single ownership: the manager
; is the only patcher of those three IOCS entries,
; registrants join a priority chain and call the
; "next" trampoline they were handed at registration
; to reach the downstream stage (the next registrant
; or the saved original entry). Registration and
; unregistration are order-free: removing a stage
; re-links the chain, so the legacy self-patch
; failure (unhooking out of LIFO order silently
; orphans the stages installed after you) cannot
; happen between manager registrants.
;
; The including program defines, before the include:
;   IOCS_BASE   IOCS table address (0xE400 / 0xC400)
; and includes src/nmlib.inc before this file.
;
; Resident body layout (name "HOOKSV", MM pool):
;   +0..2   magic "HKV", +3 version (1)
;   +4      active flag (1 = entries patched per
;           registrations, 0 = stopped)
;   +5..7   scratch
;   +8      saved original KEYIN target (2)
;   +10     saved original CONOUT target (2)
;   +12     saved original GETLIN target (2)
;   +14     GETLIN owner id (0 = none)
;   +15     GETLIN owner entry (2), +17 reserved
;   +18     KEYIN chain head slot (0FFh = empty)
;   +19     CONOUT chain head slot
;   +20     KEYIN table: 4 slots x 5 bytes
;           (id, priority, entry lo, entry hi,
;           next slot or 0FFh); id 0 = empty
;   +40     CONOUT table, same shape
;   +60     head trampolines JP x3 (KEYIN/CONOUT/
;           GETLIN): the IOCS entries point here
;           while a chain / owner exists
;   +69     KEYIN next trampolines JP x4 (per slot)
;   +81     CONOUT next trampolines JP x4
;   +96     interface entry
; The body fits four 256-byte pool blocks
;
; Interface entry (called at base + 96):
;   A = function, B = id, C = chain (0 KEYIN,
;   1 CONOUT), D = priority, HL = entry address
;   0 query    -> A = version, B = slots per chain,
;                 C = KEYIN registrants,
;                 D = CONOUT registrants,
;                 E = GETLIN owner id (0 = none)
;   1 register   B/C/D/HL as above ->
;                 HL = next trampoline address
;                 (call it to reach downstream;
;                 it stays valid across other
;                 registrations / unregistrations)
;   2 unregister B = id, C = chain
;   3 GETLIN acquire  B = id, HL = entry
;   4 GETLIN release  B = id
;   5 stop       restore the three IOCS entries to
;                the saved originals (registrations
;                and ownership are kept)
;   6 start      re-patch per registrations (also
;                the re-arm after a legacy patcher
;                clobbered an entry)
;   Errors: carry set, A = code (spec 2.7 numbering
;   shared with RMM): 2 bad argument (id 0/255,
;   chain not 0/1, address 0000/FFFF, unknown
;   function), 4 chain full, 5 duplicate id in the
;   chain, 6 no such id, 10 GETLIN owned by another
;   (D = owner id; GRAMSV arbitration shape).
;   Success: carry clear, A = 0 (query / register
;   returns excepted). Destroys AF/BC/DE/HL,
;   preserves IX/IY.
;
; Registrant entry contract: the entry is called
; exactly as the IOCS entry it stands in for
; (KEYIN: return A = code, preserve BC/DE/HL;
; CONOUT: A = character, preserve BC/DE/HL;
; GETLIN: HL = buffer, B = max length, return
; A = length, HL = buffer). Calling the next
; trampoline invokes the downstream stage under
; the same contract. A stage may transform,
; consume (not call next) or multiply calls.
; Priority: larger runs earlier (outer). Guide
; values: session layer (stdio) 200, IME 100,
; display rendering (JCON CONOUT) 50. Equal
; priorities run in slot order; use distinct
; values when order matters. A KEYIN stage that
; waits by itself must keep driving POLLVEC
; (spec 2.9 obligation); calling next into the
; nucleus KEYIN discharges it.
;
; Library routines (destroy AF/BC/DE/HL; errors
; carry set + A = code, 1 = no HOOKSV resident):
;   hook_base       -> HL = HOOKSV body base
;   hook_query      -> as function 0
;   hook_register   B/C/D/HL as function 1
;   hook_unregister B = id, C = chain
;   hook_gl_acquire B = id, HL = entry
;   hook_gl_release B = id
;   hook_stop / hook_start
;
; Fallback (manager absent, e.g. no name service /
; no MM pool on this machine): hook_fb_install
; self-patches KEYIN/CONOUT the legacy way
; (HL = KEYIN entry or 0 to leave, DE = CONOUT
; entry or 0; saved originals in hook_fb_orig_in /
; hook_fb_orig_out for the entry to call), and
; hook_fb_remove restores them ONLY while the
; entries still point at the installed entries;
; if a later patcher sits on top it refuses with
; carry + A = 11 instead of silently orphaning
; that patcher (the legacy LIFO obligation, made
; explicit). GETLIN has no fallback helper: a
; fallback GETLIN replacement must follow the
; same save / check / restore discipline itself.

HOOK_IFACE_OFF  equ     96
HOOK_SLOTS      equ     4
HOOK_KEYIN      equ     0
HOOK_CONOUT     equ     1

hook_name:
        db      "HOOKSV    "            ; 10 bytes

; hook_base: -> HL = base, or carry + A = 1.
hook_base:
        ld      hl, hook_name
        xor     a                       ; kind 0: MM pool
        call    nm_find
        jr      c, hkb_none
        or      a
        ret
hkb_none:
        ld      a, 1
        scf
        ret

; hook_call: A = function; B/C/D/HL as defined.
hook_call:
        ld      (hook_fn), a
        ld      (hook_bc), bc
        ld      (hook_de), de
        ld      (hook_hl), hl
        call    hook_base
        ret     c                       ; a = 1, no HOOKSV
        ld      de, HOOK_IFACE_OFF
        add     hl, de
        ld      (hook_ent), hl
        ld      a, (hook_fn)
        ld      bc, (hook_bc)
        ld      de, (hook_de)
        ld      hl, (hook_hl)
        push    hl
        ld      hl, (hook_ent)
        ex      (sp), hl
        ret                             ; tail-jump

hook_query:
        xor     a
        jr      hook_call
hook_register:
        ld      a, 1
        jr      hook_call
hook_unregister:
        ld      a, 2
        jr      hook_call
hook_gl_acquire:
        ld      a, 3
        jr      hook_call
hook_gl_release:
        ld      a, 4
        jr      hook_call
hook_stop:
        ld      a, 5
        jr      hook_call
hook_start:
        ld      a, 6
        jr      hook_call

hook_fn:        db      0
hook_bc:        dw      0
hook_de:        dw      0
hook_hl:        dw      0
hook_ent:       dw      0

; --- fallback self-patch (manager absent) ---
HOOK_FB_KEYIN   equ     IOCS_BASE + 3 * 1
HOOK_FB_CONOUT  equ     IOCS_BASE + 3 * 2

; hook_fb_install: HL = KEYIN entry (0 = leave),
; DE = CONOUT entry (0 = leave). No-op while
; already installed. Carry clear.
hook_fb_install:
        ld      a, (hook_fb_active)
        or      a
        ret     nz
        ld      (hook_fb_in), hl
        ld      (hook_fb_out), de
        ld      a, h
        or      l
        jr      z, hfi_out
        ld      hl, (HOOK_FB_KEYIN + 1)
        ld      (hook_fb_orig_in), hl
        ld      hl, (hook_fb_in)
        ld      (HOOK_FB_KEYIN + 1), hl
hfi_out:
        ld      hl, (hook_fb_out)
        ld      a, h
        or      l
        jr      z, hfi_done
        ld      hl, (HOOK_FB_CONOUT + 1)
        ld      (hook_fb_orig_out), hl
        ld      hl, (hook_fb_out)
        ld      (HOOK_FB_CONOUT + 1), hl
hfi_done:
        ld      a, 1
        ld      (hook_fb_active), a
        or      a
        ret

; hook_fb_remove: restore, but only while each
; patched entry still points at our entry. Carry
; + A = 11 (a later patcher is on top; LIFO
; violation) leaves everything untouched.
hook_fb_remove:
        ld      a, (hook_fb_active)
        or      a
        ret     z                       ; not installed: ok
        ld      hl, (hook_fb_in)
        ld      a, h
        or      l
        jr      z, hfr_out_chk
        ld      de, (HOOK_FB_KEYIN + 1)
        or      a
        sbc     hl, de
        jr      nz, hfr_busy
hfr_out_chk:
        ld      hl, (hook_fb_out)
        ld      a, h
        or      l
        jr      z, hfr_do
        ld      de, (HOOK_FB_CONOUT + 1)
        or      a
        sbc     hl, de
        jr      nz, hfr_busy
hfr_do:
        ld      hl, (hook_fb_in)
        ld      a, h
        or      l
        jr      z, hfr_out
        ld      hl, (hook_fb_orig_in)
        ld      (HOOK_FB_KEYIN + 1), hl
hfr_out:
        ld      hl, (hook_fb_out)
        ld      a, h
        or      l
        jr      z, hfr_done
        ld      hl, (hook_fb_orig_out)
        ld      (HOOK_FB_CONOUT + 1), hl
hfr_done:
        xor     a
        ld      (hook_fb_active), a
        ret
hfr_busy:
        ld      a, 11
        scf
        ret

hook_fb_active: db      0
hook_fb_in:     dw      0
hook_fb_out:    dw      0
hook_fb_orig_in:  dw    0
hook_fb_orig_out: dw    0
