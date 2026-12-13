; rmmlib.inc - resident-module (RMM) client library for
; TOSD programs (roadmap 104, interface-spec section
; 2.9). A resident module is a small relocatable body
; installed into a named main-memory pool area (the
; roadmap-140 ENSURE protocol); the RMM dispatcher,
; itself resident the same way under the name "RMM",
; calls every registered module once per KEYIN wait
; poll. This library resolves the dispatcher by name
; (nmlib.inc) and calls its interface entry; no pool
; address is ever hardcoded here.
;
; The including program defines, before the include:
;   IOCS_BASE   IOCS table address (0xE400 / 0xC400)
; and includes src/nmlib.inc before this file.
;
; Resident body layout (RMM and the sample modules):
;   +0..2   magic ("RMM" / "BLK" / "KEY")
;   +3      body version (1)
;   +4..    state / scratch (module-defined)
; RMM body: +8..39 registration table (8 entries x
; 4 bytes: id, address lo, address hi, flags; id 0 =
; empty), +40 dispatcher entry (the POLLVEC target),
; +144 interface entry. The body fits one 256-byte
; pool block, so the ENSUREd area is linear.
;
; Interface entry (called at base + 144):
;   A = function, B = id, C = flags, HL = address
;   0 query      -> A = version, B = capacity (8),
;                   C = registered count
;   1 register   B = id (1..254), HL = module entry,
;                   C = flags (bit 0 = execution
;                   permitted; other bits must be 0)
;   2 set flags  B = id, C = flags
;   3 unregister B = id
;   4 stop       POLLVEC = 0 (registrations kept)
;   5 start      POLLVEC = dispatcher
;   Errors: carry set, A = code (spec 2.7 numbering):
;   2 bad argument (id 0/255, address 0000/FFFF, flag
;   bits outside bit 0, unknown function), 4 table
;   full, 5 duplicate id, 6 no such id. Success:
;   carry clear, A = 0 (query excepted). The entry
;   destroys AF/BC/DE/HL and preserves IX/IY.
;
; Module entry contract (what the dispatcher calls):
;   A = key code currently down (0 = none). Preserve
;   all registers, return quickly, never call KEYIN /
;   GETLIN (the poll would nest), never consume the
;   key code (v1). The stack is the KEYIN caller's.
;
; Library routines (all destroy AF/BC/DE/HL; errors
; carry set + A = code, 1 = no RMM resident):
;   rmm_base       -> HL = RMM body base
;   rmm_query      -> A/B/C as function 0
;   rmm_register   B = id, C = flags, HL = entry
;   rmm_setflags   B = id, C = flags
;   rmm_unregister B = id
;   rmm_stop / rmm_start

RMM_IFACE_OFF   equ     144             ; interface entry offset
RMM_DISP_OFF    equ     40              ; dispatcher entry offset
RMM_TAB_OFF     equ     8               ; registration table offset
RMM_MAXMOD      equ     8               ; table entries

rmm_name:
        db      "RMM       "            ; 10 bytes, space padded

; rmm_base: -> HL = base, or carry + A = 1 (no RMM).
rmm_base:
        ld      hl, rmm_name
        xor     a                       ; kind 0: MM pool
        call    nm_find
        jr      c, rmb_none
        or      a
        ret
rmb_none:
        ld      a, 1
        scf
        ret

; rmm_call: A = function; B/C/HL as the function
; defines. Resolves the base per call (registration is
; initialisation-time work, not a hot path).
rmm_call:
        ld      (rmm_fn), a
        ld      (rmm_id), bc            ; b = id, c = flags
        ld      (rmm_addr), hl
        call    rmm_base
        ret     c                       ; a = 1, no RMM
        ld      de, RMM_IFACE_OFF
        add     hl, de
        ld      (rmm_ent), hl
        ld      a, (rmm_fn)
        ld      bc, (rmm_id)
        ld      hl, (rmm_addr)
        ; tail-jump to the interface entry
        push    hl
        ld      hl, (rmm_ent)
        ex      (sp), hl
        ret

rmm_query:
        xor     a
        jr      rmm_call
rmm_register:
        ld      a, 1
        jr      rmm_call
rmm_setflags:
        ld      a, 2
        jr      rmm_call
rmm_unregister:
        ld      a, 3
        jr      rmm_call
rmm_stop:
        ld      a, 4
        jr      rmm_call
rmm_start:
        ld      a, 5
        jr      rmm_call

rmm_fn:         db      0
rmm_id:         dw      0               ; id (lo) / flags (hi)
rmm_addr:       dw      0
rmm_ent:        dw      0
