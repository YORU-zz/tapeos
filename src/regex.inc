; regex.inc - small regular-expression matcher, shared by
; TinyAWK (roadmap 128) and the coming sed / grep
; (roadmaps 220 / 219). Self-contained: no IOCS, no
; buffers outside its own three bytes, so any TOSD
; program can include it as-is.
;
; Supported subset (the v1 contract, documented in
; lang-tinyawk-spec.md):
;   literal characters   match themselves
;   .                    any single character
;   *                    zero or more of the previous atom
;   ^                    anchor: start of text (only
;                        special as the first character)
;   $                    anchor: end of text (only
;                        special as the last character)
;   [abc] [a-z] [^abc]   character class (ranges, and
;                        negation with a leading ^;
;                        a ] right after [ or [^ is a
;                        literal ])
;   \x                   literal x (escapes . * ^ $ [ ]
;                        \ / and anything else)
; No alternation, no + ? { }, no groups, no backrefs.
;
; Interface:
;   re_match: HL = pattern text, A = pattern terminator
;             (0 for a NUL-terminated pattern, '/' for
;             a /.../ literal in a script), DE = text
;             (NUL-terminated). The match is a SEARCH:
;             the pattern may match anywhere in the
;             text unless it starts with ^.
;             -> carry clear = match, carry set = no
;             match. On a match, re_mstart / re_mend
;             hold the matched span in the text (sed
;             substitution uses them). Destroys
;             AF/BC/DE/HL.
;
; The matcher is a plain recursive backtracker; the
; pattern and text sizes of this machine keep the
; recursion shallow (one frame per atom).

re_term:        db      0               ; pattern terminator
re_anchor:      db      0               ; 1 = ^ anchored
re_mstart:      dw      0               ; match span start
re_mend:        dw      0               ; match span end

; re_match: search DE text for HL pattern (A = terminator)
re_match:
        ld      (re_term), a
        xor     a
        ld      (re_anchor), a
        ld      a, (hl)
        cp      '^'
        jr      nz, rm_search
        ld      a, 1
        ld      (re_anchor), a
        inc     hl                      ; pattern past ^
rm_search:
        ld      (re_mstart), de
        push    hl
        push    de
        call    re_here                 ; hl = pat, de = text
        pop     de
        pop     hl
        ret     nc                      ; matched
        ld      a, (re_anchor)
        or      a
        jr      nz, rm_fail             ; anchored: one try
        ld      a, (de)
        or      a
        jr      z, rm_fail              ; end of text
        inc     de
        jr      rm_search
rm_fail:
        scf
        ret

; re_here: does the pattern at HL match at the text
; position DE (exactly here)? carry clear = yes.
re_here:
        ld      a, (hl)
        ld      b, a
        ld      a, (re_term)
        cp      b
        jr      z, rh_end               ; pattern end: match
        ld      a, b
        or      a
        jr      z, rh_end               ; NUL ends it too
        cp      '$'
        jr      nz, rh_atom
        inc     hl                      ; $ special only if
        ld      a, (hl)                 ; it is the last atom
        ld      b, a
        ld      a, (re_term)
        cp      b
        jr      z, rh_dollar
        ld      a, b
        or      a
        jr      z, rh_dollar
        dec     hl                      ; not last: literal $
        jr      rh_atom
rh_dollar:
        ld      a, (de)
        or      a
        jr      nz, rh_dno
rh_end:
        ld      (re_mend), de
        or      a                       ; carry clear
        ret
rh_dno:
        scf
        ret
rh_atom:
        ; star? look at the character after this atom
        push    hl
        push    de
        call    re_atom_len             ; hl += atom length
        ld      a, (hl)
        cp      '*'
        jr      nz, rh_plain
        ; starred atom: try zero occurrences first, then
        ; consume one character and retry the same atom.
        ; Stack on entry here: atom, text (top).
        inc     hl                      ; hl = rest of pattern
        pop     de                      ; de = text
        push    hl                      ; stack: atom, rest
        push    de                      ; stack: atom, rest, text
        call    re_here                 ; zero occurrences
        pop     de
        pop     hl                      ; hl = rest, de = text
        jr      nc, rh_star_ok
        pop     hl                      ; hl = atom
        push    de
        call    re_atom_match           ; atom vs (de)?
        pop     de
        ret     c                       ; cannot consume: fail
        inc     de                      ; consumed one
        jp      re_here                 ; retry the starred atom
rh_star_ok:
        pop     bc                      ; drop atom pointer
        or      a                       ; carry clear
        ret
rh_plain:
        pop     de
        pop     hl                      ; hl = atom, de = text
        push    hl
        push    de
        call    re_atom_match
        pop     de
        pop     hl
        ret     c                       ; atom mismatch
        push    de
        call    re_atom_len             ; hl = rest
        pop     de
        inc     de
        jp      re_here

; re_atom_len: HL = atom -> HL = just past the atom.
; Destroys AF/BC.
re_atom_len:
        ld      a, (hl)
        cp      '\'
        jr      z, ral_two
        cp      '['
        jr      nz, ral_one
        inc     hl
        ld      a, (hl)
        cp      '^'
        jr      nz, ral_cls
        inc     hl
ral_cls:
        ld      a, (hl)
        cp      ']'
        jr      nz, ral_clp
        inc     hl                      ; leading ] is literal
ral_clp:
        ld      a, (hl)
        or      a
        ret     z
        ld      b, a
        ld      a, (re_term)
        cp      b
        ret     z
        inc     hl
        ld      a, b
        cp      ']'
        jr      nz, ral_clp
        ret
ral_two:
        inc     hl
ral_one:
        inc     hl
        ret

; re_atom_match: does the atom at HL match the single
; character at DE? carry clear = yes. HL/DE preserved.
; A NUL text character never matches an atom.
re_atom_match:
        ld      a, (de)
        or      a
        jr      z, ram_no
        ld      b, a                    ; b = text char
        ld      a, (hl)
        cp      '.'
        ret     z                       ; any char (carry clr
                                        ; from cp? cp sets
                                        ; carry if a < b; force)
        cp      '\'
        jr      z, ram_esc
        cp      '['
        jr      z, ram_cls
        cp      b
        ret     z
ram_no:
        scf
        ret
ram_esc:
        inc     hl
        ld      a, (hl)
        dec     hl
        cp      b
        ret     z
        scf
        ret
ram_cls:
        push    hl
        push    de
        inc     hl
        xor     a
        ld      (re_neg), a
        ld      a, (hl)
        cp      '^'
        jr      nz, ram_c1
        ld      a, 1
        ld      (re_neg), a
        inc     hl
ram_c1:
        xor     a
        ld      (re_hit), a
        ld      a, (hl)
        cp      ']'
        jr      nz, ram_clp
        ; leading ] literal
        ld      a, b
        cp      ']'
        jr      nz, ram_cnx
        ld      a, 1
        ld      (re_hit), a
ram_cnx:
        inc     hl
ram_clp:
        ld      a, (hl)
        or      a
        jr      z, ram_cdone
        ld      c, a
        ld      a, (re_term)
        cp      c
        jr      z, ram_cdone
        ld      a, c
        cp      ']'
        jr      z, ram_cdone
        inc     hl
        ld      a, (hl)
        cp      '-'
        jr      nz, ram_single
        inc     hl
        ld      a, (hl)
        cp      ']'
        jr      z, ram_dash             ; trailing - literal
        or      a
        jr      z, ram_dash
        ; range c..a
        ld      e, a                    ; e = range end
        ld      a, b
        cp      c
        jr      c, ram_rnx              ; below range
        ld      a, e
        cp      b
        jr      c, ram_rnx              ; above range
        ld      a, 1
        ld      (re_hit), a
ram_rnx:
        inc     hl
        jr      ram_clp
ram_dash:
        ; c and '-' both literal; hl at ']' or NUL
        ld      a, b
        cp      c
        jr      z, ram_hit1
        cp      '-'
        jr      nz, ram_clp
ram_hit1:
        ld      a, 1
        ld      (re_hit), a
        jr      ram_clp
ram_single:
        ld      a, b
        cp      c
        jr      nz, ram_clp
        ld      a, 1
        ld      (re_hit), a
        jr      ram_clp
ram_cdone:
        pop     de
        pop     hl
        ld      a, (re_hit)
        ld      b, a
        ld      a, (re_neg)
        xor     b
        ret     nz                      ; hit xor neg: match
        scf
        ret

re_neg:         db      0
re_hit:         db      0
