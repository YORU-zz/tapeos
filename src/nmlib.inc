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
        jr      nm_call
nm_ensure:
        ld      b, NM_ENSURE
        jr      nm_call
nm_alloc:
        ld      b, NM_ALLOC
        jr      nm_call
nm_free:
        ld      b, NM_FREE
        jr      nm_call
nm_resolve:
        ld      b, NM_RESOLVE
        jr      nm_call
nm_release:
        ld      b, NM_RELEASE
        jr      nm_call
nm_query:
        ld      b, NM_QUERY
        ; fall through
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
