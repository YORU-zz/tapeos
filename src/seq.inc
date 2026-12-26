; seq.inc - TMSH ';' sequential execution helpers, shared
; by the CLI front (shell.inc) and the nucleus minimal
; monitor (frontload*.inc): after `r name` loads a program
; over the front, the next segment (typically `g 4000 ...`)
; is consumed by the monitor, so both sides need this.
; The pending rest of line lives in SEQBUF (work-page RAM,
; common.inc), surviving front restore after a program
; return. Segments run one after another; an error in one
; segment does not stop the rest.
; ---------------------------------------------------------------
; seq_take: if a rest of line is pending in SEQBUF, move it
; to LINEBUF, clear SEQBUF, and return carry set. Else
; carry clear. Clobbers AF/DE/HL.
seq_take:
        ld      hl, SEQBUF
        ld      a, (hl)
        or      a
        ret     z                       ; carry clear (or a)
        ld      de, LINEBUF
        ld      b, 47
        call    seq_copy
        xor     a
        ld      (SEQBUF), a
        scf
        ret

; seq_copy: copy the NUL-terminated string hl -> de,
; at most b chars + NUL (B23 bound: every destination
; is SEQBUF-sized, 48 bytes, so callers set b = 47;
; de ends at the NUL either way).
seq_copy:
        ld      a, (hl)
        ld      (de), a
        or      a
        ret     z
        inc     hl
        inc     de
        djnz    seq_copy
        xor     a
        ld      (de), a                 ; truncated: NUL last
        ret

; seq_split: split LINEBUF at the first ';' outside quotes
; ('"' or 27h). The segment before it stays in LINEBUF
; (NUL-terminated); the rest is copied to SEQBUF for the
; next pass, truncated to SEQBUF's 47 chars + NUL (B23:
; an 80-column shell line can be 63 chars, so the rest no
; longer always fits the 48-byte SEQBUF; truncation is
; the defined form, never an overflow into ENVST).
; No ';' = SEQBUF stays empty.
; Clobbers AF/BC/DE/HL.
seq_split:
        ld      hl, LINEBUF
        ld      c, 0                    ; open quote, 0 = none
ss_lp:
        ld      a, (hl)
        or      a
        ret     z
        cp      ';'
        jr      nz, ss_quote
        ld      a, c
        or      a
        jr      nz, ss_next             ; ';' inside quotes
        ld      (hl), a                 ; truncate segment
        inc     hl
        ld      de, SEQBUF
        ld      b, 47                   ; SEQBUF cap (B23)
        jr      seq_copy
ss_quote:
        cp      '"'
        jr      z, ss_qchk
        cp      027h
        jr      nz, ss_next
ss_qchk:
        ld      b, a
        ld      a, c
        or      a
        jr      nz, ss_qclose
        ld      c, b                    ; open quote
        jr      ss_next
ss_qclose:
        cp      b
        jr      nz, ss_next             ; other quote inside
        ld      c, 0                    ; close quote
ss_next:
        inc     hl
        jr      ss_lp
