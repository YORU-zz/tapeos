; hubsig.inc - Hu-BASIC disk signature interface for the
; format-detection layer (roadmap 55). The detection
; layer (fmtprog.inc) asks this unit whether the inserted
; FD is a Hu-BASIC disk (S-OS disks included). The actual
; signature bytes are the property of the Hu-BASIC format
; work (roadmap 56): that job REPLACES the table below
; with the real signature(s) once its survey fixes them.
;
; Interface contract (fixed by roadmap 55, spec 3.8):
;   hub_check: SECBUF holds FD record 0, SECBUF2 holds
;   FD record 1 (the detection layer loads both).
;   Returns A =
;     0: no signature is registered (branch undecided;
;        the detection layer reports the disk as
;        "undecided" when nothing else matches either)
;     1: a registered signature matched (Hu-BASIC)
;     2: signatures are registered but none matched
;   A signature entry is: an offset (1 byte, from the
;   start of record 0; bit 7 set = the bytes live in
;   record 1 instead), a length (1 byte, 1..14), then
;   the signature bytes. The table ends with an entry
;   whose length byte is 0.
;
; This file ships with an EMPTY table: hub_check can
; only answer 0. Roadmap 56 fills the table; no other
; code changes are needed.

hub_check:
        ld      hl, hub_sigtab
        inc     hl
        ld      a, (hl)                 ; first entry length
        dec     hl
        or      a
        jr      z, hub_none_reg
hub_lp:
        ld      (hub_ent), hl           ; entry start
        ld      a, (hl)                 ; offset byte
        ld      (hub_off), a
        inc     hl
        ld      a, (hl)                 ; length byte
        or      a
        jr      z, hub_nomatch          ; end of table
        ld      (hub_len), a
        inc     hl                      ; hl = signature bytes
        push    hl
        ld      a, (hub_off)
        and     80h
        ld      hl, SECBUF
        jr      z, hub_base
        ld      hl, SECBUF2
hub_base:
        ld      a, (hub_off)
        and     7fh
        ld      e, a
        ld      d, 0
        add     hl, de                  ; hl = disk bytes
        pop     de                      ; de = signature bytes
        ld      a, (hub_len)
        ld      b, a
hub_cmp:
        ld      a, (de)
        cp      (hl)
        jr      nz, hub_next
        inc     hl
        inc     de
        djnz    hub_cmp
        ld      a, 1                    ; matched
        ret
hub_next:
        ld      hl, (hub_ent)
        ld      de, 2
        add     hl, de
        ld      a, (hub_len)
        ld      e, a
        ld      d, 0
        add     hl, de                  ; hl = next entry
        jr      hub_lp
hub_nomatch:
        ld      a, 2
        ret
hub_none_reg:
        xor     a
        ret

hub_off:        db      0
hub_len:        db      0
hub_ent:        dw      0

; The signature table. Roadmap 56 registers the Hu-BASIC
; signature here. Entry format: offset, length, bytes.
hub_sigtab:
        db      0, 0                    ; empty: end of table
