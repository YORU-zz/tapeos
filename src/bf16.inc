; bf16.inc - reduced-precision floating point library
; (raytrace library, ep.41 of the source novel).
;
; The novel's protagonist builds a TinyBASIC-compiler
; arithmetic library out of a float with the precision
; cut down (in effect bf16): the register pair is split
; into exponent and mantissa halves, multiplication is a
; 7-bit x 7-bit table expansion (2^14 entries of 7 bits
; plus 1 normalisation bit, about 16 KB), division uses
; a 128-byte reciprocal table and square root a 256-byte
; table.  Arguments cross the interface as 16-bit
; integers, the inside is bf16; about 10x the BASIC
; version, and at low resolution with dithering the
; precision loss does not show.  This file is that
; library, in the awkfp.inc / arglib.inc include form.
;
; Format (one value in HL):
;   H = exponent field E, bias 127.  E = 0 is zero
;       (canonical zero is HL = 0).  E = 255 never
;       occurs: overflow saturates to E = 254,
;       f = 127 (about 3.39e38) with the sign kept,
;       underflow flushes to zero.  There is no
;       infinity and no NaN.
;   L = sign bit (bit 7) plus 7 fraction bits f.
;   value = (-1)^s * (1 + f/128) * 2^(E-127)
; Inputs must be normalised (E = 0 implies L = 0);
; every routine returns normalised values.
;
; Reproduction vs seasoning, stated plainly: the novel
; says the mantissa is "7 bits including the sign".
; Taken literally that leaves 6 fraction bits, but the
; novel's own table sizes (7 x 7 multiplication,
; 128-byte reciprocal, 256-byte root) only add up with
; 7 fraction bits beside the sign, which is also what
; real bf16 stores.  This library therefore keeps the
; sign separate and 7 fraction bits (8 significant bits
; with the implicit 1): one bit more precise than the
; novel's wording, exactly the novel's table sizes.
;
; The including program provides the table areas and
; defines, before the include:
;   BF_MUL_TAB   16384 bytes, index (fa<<7)|fb,
;                entry bit7 = exponent increment,
;                bits 6-0 = product fraction
;   BF_REC_TAB   128 bytes, index f, entry bit7 =
;                exponent decrement, bits 6-0 =
;                reciprocal fraction (f = 0 -> 0)
;   BF_SQRT_TAB  256 bytes, index (parity<<7)|f,
;                entry = root fraction
; bf_init generates all three tables in place with
; integer arithmetic only; call it once before use.
;
; API (binary ops: HL = HL <op> DE -> HL):
;   bf_init     build the tables.
;               destroys AF/BC/DE/HL/IX/IY
;   bf_from_int HL = signed 16-bit integer -> HL bf16
;               (round to nearest).  destroys AF/BC
;   bf_to_int   HL bf16 -> HL signed 16-bit integer,
;               truncated toward zero, saturating to
;               32767 / -32768.  destroys AF/BC/DE
;   bf_add      destroys AF/BC/DE
;   bf_sub      destroys AF/BC/DE
;   bf_mul      table multiplication.
;               destroys AF/BC/DE
;   bf_div      reciprocal-table division.  x/0
;               saturates with the sign of x (0/0 = 0).
;               destroys AF/BC/DE
;   bf_sqrt     table square root; sqrt of a negative
;               value is 0 (no NaN in this format).
;               destroys AF/BC/DE
;   bf_cmp      HL vs DE: carry set if HL < DE, zero
;               set if equal.  destroys AF only
;   bf_neg      HL = -HL.  destroys AF only
;   bf_abs      HL = |HL|.  preserves all registers
;               and flags
; Rounding is to nearest (ties up in add/sub/from_int,
; table entries are nearest by construction), so each
; operation is within about 1 ulp; division composes
; the reciprocal and product roundings (about 2 ulp).

; ---- bf_init: generate the three tables ----
bf_init:
        ; multiplication table: for each fa the product
        ; (128+fa)*(128+fb) walks up by (128+fa) per fb,
        ; so generation is 16K additions, no multiplies.
        ld      ix, BF_MUL_TAB
        ld      b, 0                    ; fa
bfi_m_outer:
        ld      a, b
        add     a, 128
        ld      e, a                    ; ma = 128+fa
        ld      d, 0
        ld      h, a                    ; prod = ma * 128
        srl     h
        ld      l, 0
        jr      nc, bfi_m_nc
        ld      l, 080h
bfi_m_nc:
        ld      c, 128                  ; fb count
        push    bc                      ; save fa
bfi_m_inner:
        push    hl                      ; save prod
        bit     7, h
        jr      nz, bfi_m_big           ; prod >= 32768
        ; f = ((prod+64)>>7) - 128, entry = f
        ; (f = 128 rounds up to 2.0: entry 080h)
        ld      a, l
        add     a, 64
        ld      l, a
        jr      nc, bfi_m_nc2
        inc     h
bfi_m_nc2:
        ld      a, h
        add     a, a
        bit     7, l
        jr      z, bfi_m_nc3
        inc     a
bfi_m_nc3:
        sub     128
        cp      128
        jr      nz, bfi_m_store
        ld      a, 080h
        jr      bfi_m_store
bfi_m_big:
        ; f = ((prod+128)>>8) - 128, entry = 080h|f
        ld      a, l
        add     a, 128
        ld      a, h
        adc     a, 0
        sub     128
        or      080h
bfi_m_store:
        ld      (ix+0), a
        inc     ix
        pop     hl
        add     hl, de                  ; prod += ma
        dec     c
        jr      nz, bfi_m_inner
        pop     bc
        inc     b
        ld      a, b
        cp      128
        jr      nz, bfi_m_outer
        ; reciprocal table: q = round(32768/(128+f)) by
        ; repeated subtraction, entry = 080h|(q-128).
        ld      ix, BF_REC_TAB
        ld      (ix+0), 0               ; f = 0: recip 1.0
        inc     ix
        ld      b, 1                    ; f
bfi_r_outer:
        ld      a, b
        add     a, 128
        ld      e, a
        ld      d, 0                    ; DE = divisor
        ld      hl, 32768
        push    de
        srl     d
        rr      e
        add     hl, de                  ; + divisor/2 (round)
        pop     de
        ld      c, 0                    ; quotient
bfi_r_sub:
        or      a
        sbc     hl, de
        jr      c, bfi_r_done
        inc     c
        jr      bfi_r_sub
bfi_r_done:
        ld      a, c
        sub     128
        or      080h
        ld      (ix+0), a
        inc     ix
        inc     b
        ld      a, b
        cp      128
        jr      nz, bfi_r_outer
        ; square-root table by Newton iteration with
        ; the library's own add/divide (the multiply
        ; and reciprocal tables are already built):
        ; y = (y + v/y) / 2 four times from y = 1.5,
        ; v = (1+f/128) * 2^parity; the entry is the
        ; fraction of y, which lands in [1,2).
        ld      ix, BF_SQRT_TAB
        ld      b, 0                    ; i
bfi_s_outer:
        push    bc
        ld      a, b
        and     07fh
        ld      l, a                    ; f
        ld      h, 127
        bit     7, b
        jr      z, bfi_s_v
        inc     h                       ; parity: v *= 2
bfi_s_v:
        push    hl
        pop     iy                      ; v
        ld      hl, 07f40h              ; y = 1.5
        ld      b, 4
bfi_s_iter:
        push    bc                      ; bf ops destroy BC
        ld      d, h
        ld      e, l
        push    de                      ; y
        push    iy
        pop     hl                      ; v
        call    bf_div                  ; v / y
        pop     de                      ; y
        call    bf_add                  ; y + v/y
        dec     h                       ; halve by exponent
        pop     bc
        djnz    bfi_s_iter
        ld      a, h
        cp      127
        jr      z, bfi_s_frac
        jr      c, bfi_s_zero
        ld      a, 127                  ; y rounded to 2.0
        jr      bfi_s_store
bfi_s_zero:
        xor     a
        jr      bfi_s_store
bfi_s_frac:
        ld      a, l
        and     07fh
bfi_s_store:
        ld      (ix+0), a
        inc     ix
        pop     bc
        inc     b
        jr      nz, bfi_s_outer         ; 256 entries
        ret

; ---- conversions ----
bf_from_int:
        ld      a, h
        or      l
        ret     z                       ; 0 -> 0
        ld      c, 0                    ; sign
        bit     7, h
        jr      z, bf_fi_pos
        ld      c, 080h
        xor     a
        sub     l
        ld      l, a
        ld      a, 0
        sbc     a, h
        ld      h, a                    ; HL = |v| (32768 ok)
bf_fi_pos:
        ld      b, 142                  ; E for 2^15
bf_fi_norm:
        bit     7, h
        jr      nz, bf_fi_round
        add     hl, hl
        dec     b
        jr      bf_fi_norm
bf_fi_round:
        ld      a, l                    ; HL is Q1.15
        add     a, 080h                 ; round to nearest
        ld      l, a
        jr      nc, bf_fi_extract
        inc     h
        jr      nz, bf_fi_extract
        inc     b                       ; rounded up to 2.0
        ld      a, c
        ld      l, a
        ld      h, b
        ret
bf_fi_extract:
        ld      a, h
        and     07fh
        or      c
        ld      l, a
        ld      h, b
        ret

bf_to_int:
        ld      a, h
        or      a
        jp      z, bf_zero_ret
        ld      c, 0                    ; negative flag
        bit     7, l
        jr      z, bf_ti_pos
        ld      c, 1
bf_ti_pos:
        ld      a, l
        and     07fh
        or      080h
        ld      e, a                    ; m = 128+f
        ld      a, h
        sub     127                     ; p = E-127
        jp      m, bf_zero_ret          ; |v| < 1 -> 0
        cp      7
        jr      c, bf_ti_shr            ; p < 7
        sub     7                       ; s = p-7
        cp      9
        jr      nc, bf_ti_sat           ; |v| >= 65536
        ld      b, a
        ld      h, 0
        ld      l, e
        ld      a, b
        or      a
        jr      z, bf_ti_sign
bf_ti_shl:
        add     hl, hl
        djnz    bf_ti_shl
        jr      bf_ti_sign
bf_ti_shr:
        ld      b, a
        ld      a, 7
        sub     b
        ld      b, a                    ; shift 7-p (1..7)
        ld      a, e
bf_ti_shr_lp:
        srl     a
        djnz    bf_ti_shr_lp
        ld      l, a
        ld      h, 0
bf_ti_sign:
        ld      a, c
        or      a
        jr      nz, bf_ti_neg
        bit     7, h
        ret     z                       ; <= 32767
        ld      hl, 32767               ; saturate
        ret
bf_ti_neg:
        bit     7, h
        jr      z, bf_ti_negate
        ld      a, l
        or      a
        jr      nz, bf_ti_satneg        ; magnitude > 32768
        ret                             ; exactly -32768
bf_ti_sat:
        ld      a, c
        or      a
        jr      nz, bf_ti_satneg
        ld      hl, 32767
        ret
bf_ti_satneg:
        ld      hl, 08000h
        ret
bf_ti_negate:
        xor     a
        sub     l
        ld      l, a
        ld      a, 0
        sbc     a, h
        ld      h, a
        ret

bf_zero_ret:
        ld      hl, 0
        ret

; ---- add / subtract ----
bf_sub:
        ld      a, d
        or      a
        jr      z, bf_add               ; b = 0
        ld      a, e
        xor     080h
        ld      e, a
        ; fall through
bf_add:
        ld      a, h
        or      a
        jp      z, bf_add_a0            ; return DE
        ld      a, d
        or      a
        ret     z                       ; return HL
        ; ensure |HL| >= |DE|
        ld      a, h
        cp      d
        jr      c, bf_add_swap
        jr      nz, bf_add_noswap
        ld      a, l
        and     07fh
        ld      c, a
        ld      a, e
        and     07fh
        cp      c
        jr      c, bf_add_noswap
        jr      z, bf_add_noswap
bf_add_swap:
        ex      de, hl
bf_add_noswap:
        ld      a, h
        sub     d                       ; exponent diff
        cp      10
        ret     nc                      ; negligible: HL
        ld      b, a                    ; shift count
        push    hl                      ; exponent in H
        ld      a, l
        and     080h
        push    af                      ; result sign
        ld      a, l
        xor     e
        push    af                      ; bit7: signs differ
        ld      a, l                    ; Ma = (128+fa) << 6
        and     07fh
        or      080h
        ld      h, 0
        ld      l, a
        add     hl, hl
        add     hl, hl
        add     hl, hl
        add     hl, hl
        add     hl, hl
        add     hl, hl
        ld      a, e                    ; Mb = (128+fb) << 6
        and     07fh
        or      080h
        ld      d, 0
        ld      e, a
        ex      de, hl                  ; HL = Mb, DE = Ma
        add     hl, hl
        add     hl, hl
        add     hl, hl
        add     hl, hl
        add     hl, hl
        add     hl, hl                  ; Mb <<= 6
        ld      a, b
        or      a
        jr      z, bf_add_sh_done
bf_add_sh:
        srl     h
        rr      l
        djnz    bf_add_sh
bf_add_sh_done:
        pop     af
        bit     7, a
        jr      nz, bf_add_subm
        add     hl, de                  ; M = Ma + Mb
        jr      bf_add_norm
bf_add_subm:
        ex      de, hl                  ; HL = Ma, DE = Mb
        or      a
        sbc     hl, de                  ; M = Ma - Mb >= 0
bf_add_norm:
        pop     af
        ld      c, a                    ; result sign
        pop     de                      ; D = exponent
        ld      a, h
        or      l
        jp      z, bf_zero_ret          ; exact cancel
bf_add_nup:                             ; M >= 16384: halve
        ld      a, h
        cp      040h
        jr      c, bf_add_ndn
        srl     h
        rr      l
        inc     d
        jr      bf_add_nup
bf_add_ndn:                             ; M < 8192: double
        ld      a, h
        cp      020h
        jr      nc, bf_add_round
        ld      a, d
        or      a
        jp      z, bf_zero_ret          ; underflow flush
        add     hl, hl
        dec     d
        jr      bf_add_ndn
bf_add_round:
        ld      a, l
        and     03fh
        ld      b, a                    ; remainder
        srl     h
        rr      l
        srl     h
        rr      l
        srl     h
        rr      l
        srl     h
        rr      l
        srl     h
        rr      l
        srl     h
        rr      l                       ; HL = M >> 6
        ld      a, l
        sub     128
        ld      e, a                    ; f
        ld      a, b
        cp      32
        jr      c, bf_add_fin
        inc     e                       ; round up (half up)
        ld      a, e
        cp      128
        jr      nz, bf_add_fin
        ld      e, 0
        inc     d
bf_add_fin:
        ld      a, d
        or      a
        jp      z, bf_zero_ret          ; underflow flush
        cp      255
        jr      z, bf_add_sat
        ld      h, d
        ld      a, c
        or      e
        ld      l, a
        ret
bf_add_sat:
        ld      a, c
        or      07fh
        ld      l, a
        ld      h, 254
        ret
bf_add_a0:
        ex      de, hl
        ret

; ---- multiply / divide (shared table core) ----
; bf_mul_core: sign pushed on the stack (in A), BC =
; exponent before normalisation, L = fa (sign bit
; ignored), E = fb.  Pops the sign.
bf_mul:
        ld      a, h
        or      a
        jp      z, bf_zero_ret
        ld      a, d
        or      a
        jp      z, bf_zero_ret
        ld      a, l
        xor     e
        and     080h
        push    af                      ; result sign
        ld      a, h                    ; BC = Ea + Eb - 127
        ld      c, a
        ld      b, 0
        ld      a, d
        add     a, c
        ld      c, a
        jr      nc, bf_mul_nc
        inc     b
bf_mul_nc:
        ld      a, c
        sub     127
        ld      c, a
        jr      nc, bf_mul_core
        dec     b
        jr      bf_mul_core

bf_div:
        ld      a, d
        or      a
        jr      z, bf_div_zero
        ld      a, h
        or      a
        jp      z, bf_zero_ret
        ld      a, l
        xor     e
        and     080h
        push    af                      ; result sign
        push    hl                      ; save a
        ld      a, e
        and     07fh
        ld      l, a
        ld      h, 0
        push    de                      ; save b exponent
        ld      de, BF_REC_TAB
        add     hl, de
        ld      a, (hl)                 ; reciprocal entry
        pop     de
        ld      e, a                    ; entry (adj|f')
        pop     hl                      ; a back (L = sign|fa)
        ld      a, h                    ; BC = Ea - Eb + 127
        sub     d
        ld      c, a
        ld      b, 0
        jr      nc, bf_div_nc
        dec     b
bf_div_nc:
        ld      a, c
        add     a, 127
        ld      c, a
        jr      nc, bf_div_nc2
        inc     b
bf_div_nc2:
        bit     7, e
        jr      z, bf_div_noadj
        dec     bc                      ; reciprocal halving
bf_div_noadj:
        ld      a, e
        and     07fh
        ld      e, a                    ; fb = f'
        ; fall through to bf_mul_core
bf_mul_core:
        ld      a, l                    ; index = (fa<<7)|fb
        and     07fh
        ld      h, a
        srl     h                       ; H = fa >> 1
        rrca                            ; bit7 = fa bit0
        and     080h
        ld      l, a
        ld      a, e
        and     07fh
        or      l
        ld      l, a
        ld      de, BF_MUL_TAB
        add     hl, de
        ld      a, (hl)                 ; table entry
        bit     7, a
        jr      z, bf_mc_noinc
        inc     bc                      ; normalisation carry
bf_mc_noinc:
        and     07fh
        ld      e, a                    ; f
        ld      a, b
        or      a
        jr      z, bf_mc_b0
        jp      p, bf_mc_sat            ; exponent >= 256
        jr      bf_mc_zero              ; exponent < 0
bf_mc_b0:
        ld      a, c
        or      a
        jr      z, bf_mc_zero           ; exponent 0: flush
        cp      255
        jr      z, bf_mc_sat
        ld      h, c
        pop     af                      ; sign
        or      e
        ld      l, a
        ret
bf_mc_sat:
        pop     af
        or      07fh
        ld      l, a
        ld      h, 254
        ret
bf_mc_zero:
        pop     af
        ld      hl, 0
        ret
bf_div_zero:
        ld      a, h
        or      a
        jp      z, bf_zero_ret           ; 0/0 = 0
        ld      a, l
        and     080h
        or      07fh
        ld      l, a
        ld      h, 254                  ; saturate
        ret

; ---- square root ----
bf_sqrt:
        ld      a, h
        or      a
        jp      z, bf_zero_ret
        bit     7, l
        jp      nz, bf_zero_ret         ; negative -> 0
        ld      a, h
        sub     127                     ; p = E-127
        ld      c, a
        sra     a                       ; floor(p/2)
        add     a, 127
        ld      b, a                    ; result exponent
        ld      a, c
        and     001h                    ; parity of p
        rrca                            ; to bit 7
        ld      c, a
        ld      a, l
        and     07fh
        or      c                       ; table index
        ld      l, a
        ld      h, 0
        push    bc
        ld      de, BF_SQRT_TAB
        add     hl, de
        ld      a, (hl)                 ; root fraction
        pop     bc
        ld      l, a
        ld      h, b
        ret

; ---- compare / sign ----
bf_cmp:
        push    bc
        ld      a, h
        or      d
        jr      z, bf_cmp_eq            ; both zero
        ld      a, l
        xor     e
        jp      p, bf_cmp_same
        bit     7, l                    ; signs differ
        jr      nz, bf_cmp_lt
        jr      bf_cmp_gt
bf_cmp_same:
        ld      a, h
        cp      d
        jr      nz, bf_cmp_mag
        ld      a, l
        and     07fh
        ld      b, a
        ld      a, e
        and     07fh
        cp      b                        ; fb vs fa
        jr      z, bf_cmp_eq
        jr      c, bf_cmp_mag_gt        ; fb < fa
        jr      bf_cmp_mag_lt
bf_cmp_mag:
        jr      c, bf_cmp_mag_lt        ; Ea < Eb
bf_cmp_mag_gt:                          ; |HL| > |DE|
        bit     7, l
        jr      nz, bf_cmp_lt
        jr      bf_cmp_gt
bf_cmp_mag_lt:                          ; |HL| < |DE|
        bit     7, l
        jr      nz, bf_cmp_gt
bf_cmp_lt:
        pop     bc
        xor     a
        inc     a                       ; Z clear
        scf                             ; carry: HL < DE
        ret
bf_cmp_gt:
        pop     bc
        xor     a
        inc     a                       ; Z and carry clear
        ret
bf_cmp_eq:
        pop     bc
        xor     a                       ; Z set, carry clear
        ret

bf_neg:
        ld      a, h
        or      a
        ret     z                       ; zero stays zero
        ld      a, l
        xor     080h
        ld      l, a
        ret

bf_abs:
        res     7, l
        ret
