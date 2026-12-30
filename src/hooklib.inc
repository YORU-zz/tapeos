; hooklib.inc - hook-manager (HOOKSV) client library
; for TOSD programs (interface-spec section 2.15).
; HOOKSV is the module-side manager (RMM shape, spec
; 2.9) for JP resources: a resource is one specific
; JP instruction (3 bytes, C3 lo hi) at one specific
; address. The manager alone patches managed seats;
; registrants join a priority chain (or take single
; ownership) through this library and can unregister
; in any order: removing a stage re-links the chain,
; so the legacy self-patch failure (unhooking out of
; LIFO order silently orphans the stages installed
; after you) cannot happen between registrants.
;
; Pre-registered resources (version 2):
;   0 KEYIN       IOCS E403h, chain
;   1 CONOUT      IOCS E406h, chain
;   2 GETLIN      IOCS E40Fh, single ownership
;   3 POLLVEC     E353h, declared single ownership
;                 by RMM (owner 'R'); the manager
;                 never patches it, query only.
;                 POLLVEC is an address cell, not a
;                 JP seat; its query "bottom" is
;                 the cell's current value.
;   4 cursor_hook 0370ah, chain. The seat is a
;                 ledger seat in the
;                 nucleus: a JP the nucleus calls
;                 once per CONOUT character. On a
;                 nucleus without the JP seat this
;                 resource is empty instead.
;   5..7          free for function-7 registration
; Further JP seats can be registered at run time
; (function 7). Addresses below 0100h are refused:
; RST entries and interrupt vectors are not yet
; resources (they are to become resources later;
; until then their owners are spec-declared only).
;
; The including program defines, before the include:
;   IOCS_BASE   IOCS table address (0xE400 / 0xC400)
; and includes src/nmlib.inc before this file.
;
; Resident body layout (name "HOOKSV", MM pool,
; six 256-byte blocks in version 2):
;   +0..2   magic "HKV", +3 version (2)
;   +4      active flag (1 = seats patched per
;           registrations, 0 = stopped)
;   +5..7   scratch
;   +8      saved original KEYIN target (2, mirror
;           of resource 0 bottom)
;   +10     saved original CONOUT target (2)
;   +12     saved original GETLIN target (2)
;   +14     GETLIN owner id (0 = none, mirror)
;   +15     GETLIN owner entry (2), +17 reserved
;   +18     KEYIN chain head slot (0FFh = empty,
;           mirror)
;   +19     CONOUT chain head slot (mirror)
;   +20     shared stage-slot pool, slots 0..7:
;           5 bytes each (id, priority, entry lo,
;           entry hi, next byte); id 0 = empty.
;           Next byte: low 4 bits = next slot,
;           bits 4..6 = owning resource number,
;           0FFh = no next (test before masking)
;   +60     head trampolines JP x3 (resources
;           0/1/2): managed seats point here while
;           a chain / owner exists
;   +69     next trampolines JP x8 (slots 0..7)
;   +96     interface entry
;   after the interface code: the resource
;   descriptor table (8 x 8 bytes: JP address 2,
;   bottom 2, kind 1, head slot / owner id 1,
;   owner entry 2), stage slots 8..15, head
;   trampolines for resources 3..7 and next
;   trampolines for slots 8..15. Those offsets are
;   internal (label differences), not an ABI; use
;   the interface functions to inspect resources.
; Kinds: 0 empty, 1 chain, 2 single ownership,
; 3 declared single ownership (manager never
; patches the seat; owner is fixed).
;
; Interface entry (called at base + 96):
;   A = function, B = id, C = chain / resource,
;   D = priority, HL = entry / address
;   0 query    -> A = version (2), B = shared pool
;                 stage slots (16), C = KEYIN
;                 registrants, D = CONOUT
;                 registrants, E = GETLIN owner
;   1 register   B = id, C = chain (0 KEYIN,
;                 1 CONOUT), D = priority,
;                 HL = entry -> HL = next
;                 trampoline (call it to reach
;                 downstream; it stays valid across
;                 other registrations)
;   2 unregister B = id, C = chain
;   3 GETLIN acquire  B = id, HL = entry
;   4 GETLIN release  B = id
;   5 stop       restore every managed seat to its
;                bottom (registrations and
;                ownership are kept; declared
;                resources are not touched)
;   6 start      re-patch per registrations (also
;                the re-arm after a legacy patcher
;                clobbered a seat)
;   7 resource register  HL = JP seat address,
;                C = kind (1/2/3), B = owner id
;                (kind 3 only, required; ignored
;                otherwise) -> C = resource number.
;                The bottom is captured from the
;                seat operand (kind 3: bottom 0,
;                never patched). Refused (2):
;                address 0000/FFFF or below 0100h,
;                bad kind, kind 1/2 seat not a JP
;                instruction, bad declared owner;
;                duplicate address (5); descriptor
;                table full (4).
;   8 resource query  C = resource number, or
;                C = 0FFh with HL = seat address to
;                search -> A = kind, B = owner id
;                (single/declared) or stage count
;                (chain), C = resource number,
;                HL = JP address, DE = bottom
;                (declared: the cell's current
;                value). Empty / not found: carry
;                + A = 6. (D is the high byte of
;                the bottom in DE; the stage count
;                is in B.) Resources 8-12 are the
;                declared interrupt/RST vectors
;                (RST08/RST28/IRQ30/IRQ38/NMI66,
;                B43): number query only, never
;                patched, stage/acquire refused (2).
;   9 stage register / single acquire
;                C = resource, B = id,
;                D = priority, HL = entry.
;                Chain: inserted priority-descending
;                (after existing equals), returns
;                HL = next trampoline. Single:
;                takes ownership, returns HL = head
;                trampoline (reaches the bottom);
;                conflict is 10 with D = owner.
;                Declared / empty resource: 2.
;   10 stage unregister / single release
;                C = resource, B = id. Chain:
;                re-links. Single: owner only
;                (another id is 10 with D = owner,
;                no owner is 6). Declared / empty
;                resource: 2.
;   Errors: carry set, A = code (spec 2.7 numbering
;   shared with RMM): 2 bad argument (id 0/255,
;   chain not 0/1, address 0000/FFFF, unknown
;   function, declared/empty resource), 4 full
;   (stage pool / descriptor table), 5 duplicate
;   (id in the chain / resource address), 6 no such
;   id / resource, 10 owned by another (D = owner
;   id; GRAMSV arbitration shape).
;   Success: carry clear, A = 0 (query returns
;   excepted). Destroys AF/BC/DE/HL, preserves
;   IX/IY.
;
; Registrant entry contract: the entry is called
; exactly as the seat it stands in for (KEYIN:
; return A = code, preserve BC/DE/HL; CONOUT:
; A = character, preserve BC/DE/HL; GETLIN:
; HL = buffer, B = max length, return A = length,
; HL = buffer; cursor_hook: A = character,
; preserve AF/BC/DE/HL). Calling the next
; trampoline invokes the downstream stage under
; the same contract. A stage may transform,
; consume (not call next) or multiply calls.
; Priority: larger runs earlier (outer). Guide
; values: session layer (stdio) 200, IME 100,
; display rendering (JCON CONOUT) 50. Equal
; priorities run in registration order; use
; distinct values when order matters. A KEYIN
; stage that waits by itself must keep driving
; POLLVEC (spec 2.9 obligation); calling next into
; the nucleus KEYIN discharges it.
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
;   hook_res_register  HL/C/B as function 7
;   hook_res_query     C/HL as function 8
;   hook_stage         B/C/D/HL as function 9
;   hook_unstage       B/C as function 10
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
HOOK_SLOTS      equ     16              ; shared pool stages
HOOK_KEYIN      equ     0
HOOK_CONOUT     equ     1
HOOK_RES_KEYIN  equ     0
HOOK_RES_CONOUT equ     1
HOOK_RES_GETLIN equ     2
HOOK_RES_POLLVEC equ    3
HOOK_RES_CURSOR equ     4
HOOK_RES_MAX    equ     8
HOOK_KIND_EMPTY equ     0
HOOK_KIND_CHAIN equ     1
HOOK_KIND_SINGLE equ    2
HOOK_KIND_DECLARED equ  3
; cursor_hook seat: ledger seat in the
; nucleus, a JP called once per CONOUT character.
; This is the assembled (2000h-base) ledger address;
; product disks relocate the nucleus to 1C00h, so
; the runtime seat is 0400h lower (033a9h). The
; HOOKSV installer probes both and registers the
; runtime address as resource 4 - consumers should
; query resource 4 for the address, not assume this
; constant is the runtime seat.
HOOK_CURSOR_SEAT equ    037a4h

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
hook_res_register:
        ld      a, 7
        jr      hook_call
hook_res_query:
        ld      a, 8
        jr      hook_call
hook_stage:
hook_res_stage:
        ld      a, 9
        jr      hook_call
hook_unstage:
hook_res_unregister:
        ld      a, 10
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
