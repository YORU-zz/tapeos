; imelib.inc - IME query library for TOSD programs
; (roadmap 139). Programs whose behaviour depends on
; whether the IME is loaded ask here instead of
; hardcoding a pool address: the resident body is
; resolved by its named main-memory pool area "IME"
; through nmlib.inc (roadmap 140), the same
; name-reference shape as the argument buffer service
; (roadmap 82) and the RMM client library (104).
;
; The including program defines IOCS_BASE and includes
; src/nmlib.inc before this file.
;
;   ime_query -> carry set: IME absent (never
;                installed; behave as before).
;                carry clear: HL = resident body base,
;                A = kana mode (0 off, 1 on). The
;                body header is "IME" + version at
;                +0..3, mode at +4 (spec: ime.md).
;   Destroys AF/BC/DE/HL.

ime_name:
        db      "IME       "            ; 10 bytes, padded

ime_query:
        ld      hl, ime_name
        xor     a                       ; kind 0: MM pool
        call    nm_find
        ret     c                       ; absent
        push    hl
        ld      de, 4                   ; mode offset
        add     hl, de
        ld      a, (hl)
        pop     hl
        or      a                       ; carry clear
        ret
