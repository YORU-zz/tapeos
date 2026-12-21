; nmlib.inc - name-reference library for TOSD programs
; (roadmap 140). Programs resolve named pool areas
; through the NMADR service (IOCS 35) and these routines;
; no pool address, page number or ledger layout is ever
; hardcoded here (interface-spec section 2.8).
;
; The including program defines, before the include:
;   IOCS_BASE   IOCS table address (0xE400 / 0xC400)
;
; The initialisation protocol (spec 2.8): at start-up,
; nm_ensure the shared area by name; the first program
; to run allocates it (A = 0, initialise the contents),
; later programs find it (A = 1, join). Save the
; returned address / id and size in the program's own
; work area and use the saved values afterwards -
; resolution happens once, at initialisation.
;
; Routines (name = 10 bytes, space padded; kind 0 =
; main-memory pool, 1 = EMM pool; size in 256-byte
; blocks). All destroy AF / BC / DE / HL except for the
; documented returns. Errors: carry + A = code (spec
; 2.7; 1 = no name service on this build - degrade
; explicitly, do not fall back to a hard-coded address):
;   nm_find    HL = name, A = kind
;              -> HL = address / id, DE = size (blocks)
;   nm_ensure  HL = name, A = kind, DE = size (blocks)
;              -> HL / DE as nm_find, A = 0 created /
;                 1 already existed
;   nm_alloc   as nm_ensure, duplicate name = error 5
;   nm_free    HL = name, A = kind
;   nm_query   -> A = table version, HL = kind mask
;                 (bit 0 MM initialised, bit 1 EMM)
;   nm_resolve HL = name, A = kind 2 (dd-mmap MM0:
;                 ledger, resident / overlay entries
;                 only) -> HL = resident base, DE =
;                 size (blocks), B = generation, A =
;                 entry kind; the entry refcount is
;                 incremented (resolution + acquisition
;                 are one act, judgement 8)
;   nm_release as nm_resolve, refcount decremented;
;                 every nm_resolve is paired with one

        IF      NOT DEFINED C_NMADR
C_NMADR         equ     IOCS_BASE + 3 * 35
        ENDIF

NM_FIND         equ     0
NM_ENSURE       equ     1
NM_ALLOC        equ     2
NM_FREE         equ     3
NM_QUERY        equ     4
NM_RESOLVE      equ     5
NM_RELEASE      equ     6
NM_KIND_DD      equ     2

nm_find:
        ld      b, NM_FIND
        jp      nm_call
nm_ensure:
        ld      b, NM_ENSURE
        jp      nm_call_grow
nm_alloc:
        ld      b, NM_ALLOC
        jp      nm_call_grow
nm_free:
        ld      b, NM_FREE
        jp      nm_call
nm_resolve:
        ld      b, NM_RESOLVE
        jp      nm_call
nm_release:
        ld      b, NM_RELEASE
        jp      nm_call
nm_query:
        ld      b, NM_QUERY
        jp      nm_call
; nm_call_grow: ENSURE / ALLOC with pool auto-grow
; (TMSH TOS specification, 2026-12-21). Kind 0 only,
; X1 only: when the service reports 8 (pool absent,
; size 0) or 3 (pool full), grow the main-memory pool
; to fit (poolgrow.inc - it lives here, not in the
; EPOOL driver seat, which has 108 bytes spare) and
; retry once. A grow refusal (live occupant guards,
; MM0: conflict, size over 62 blocks) returns the
; original service error. Other kinds / machines go
; straight to nm_call, behaviour unchanged.
nm_call_grow:
        IF      IOCS_BASE = 0e400h
        ld      (nm_g_name), hl
        ld      (nm_g_kind), a
        ld      (nm_g_size), de
        ld      a, b
        ld      (nm_g_entry), a
        ld      a, (nm_g_kind)
        or      a
        jr      nz, nm_g_plain          ; kind 1/2: no grow
        call    nm_g_docall
        ret     nc                      ; created / existed
        cp      8
        jr      z, nm_g_grow
        cp      3
        jr      nz, nm_g_fail           ; other error stands
nm_g_grow:
        ld      (nm_g_err), a
        ld      de, (nm_g_size)
        ld      a, d
        or      a
        jr      nz, nm_g_orig           ; > 255 blocks
        ld      a, e
        call    pg_ensure
        jr      c, nm_g_orig            ; cannot grow
        call    nm_g_docall             ; retry once
        ret
nm_g_orig:
        ld      a, (nm_g_err)
nm_g_fail:
        scf
        ret
nm_g_plain:
        ld      hl, (nm_g_name)
        ld      de, (nm_g_size)
        ld      a, (nm_g_entry)
        ld      b, a
        ld      a, (nm_g_kind)
        jp      nm_call
nm_g_docall:
        ld      hl, (nm_g_name)
        ld      de, (nm_g_size)
        ld      a, (nm_g_entry)
        ld      b, a
        ld      a, (nm_g_kind)
        jp      nm_call
nm_g_name:  dw  0
nm_g_size:  dw  0
nm_g_kind:  db  0
nm_g_entry: db  0
nm_g_err:   db  0
        IF      NOT DEFINED MEMDIR
MEMBASE         equ     09000h
MEMDIR          equ     MEMBASE
MEMFAT          equ     MEMBASE + 256
        ENDIF
        IF      NOT DEFINED C_MINIT
C_MINIT         equ     IOCS_BASE + 3 * 17
        ENDIF
        include "src/poolgrow.inc"
        ELSE
        jp      nm_call
        ENDIF
; nm_call: B = entry index; HL / A / DE as the entry
; defines. The table address is fetched per call (the
; NMADR stub is a few instructions; caching it in the
; program is allowed but unnecessary at init time).
nm_call:
        push    hl
        push    de
        push    af
        push    bc
        call    C_NMADR                 ; hl = table
        jr      c, nmc_absent
        pop     bc                      ; b = entry index
        ld      a, b
        add     a, a
        ld      e, a
        ld      d, 0
        add     hl, de
        inc     hl
        inc     hl                      ; skip version/count
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ex      de, hl                  ; hl = entry address
        pop     af                      ; a = kind
        pop     de                      ; de = size
        ex      (sp), hl                ; hl = name,
                                        ; (sp) = entry
        ret                             ; jump to the entry;
                                        ; its RET returns to
                                        ; the original caller
nmc_absent:
        pop     bc
        pop     af
        pop     de
        pop     hl
        ld      a, 1                    ; no name service
        scf
        ret
