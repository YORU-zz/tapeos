; ybfp.inc - YAHBI floating point package.
; ---------------------------------------------------------------
; FP5 format (5 bytes, big-endian):
;   +0  exponent: 0 = value zero; else value =
;       (-1)^s * (1 + M/2^31) * 2^(E-128)
;   +1  (sign << 7) | (M >> 24)     M = 31-bit fraction
;   +2  M >> 16, +3 M >> 8, +4 M
; FAC at `fac`, second operand at `farg`.  Binary ops compute
; FAC := FAC <op> farg and set carry on overflow.  Work areas
; use a 40-bit mantissa (32-bit fraction with the implicit 1
; restored, plus one guard byte).
; ---------------------------------------------------------------

; ---- copy helpers ----
fp_ld_fac:                      ; FAC <- (HL)
        ld      de, fac
        ld      bc, 5
        ldir
        ret
fp_ld_arg:                      ; farg <- (HL)
        ld      de, farg
        ld      bc, 5
        ldir
        ret
fp_store:                       ; (DE) <- FAC
        ld      hl, fac
        ld      bc, 5
        ldir
        ret
fp_ldarg_store:                 ; (DE) <- farg
        ld      hl, farg
        ld      bc, 5
        ldir
        ret
fp_zero:
        xor     a
        ld      (fac), a
        ret
fp_one:
        ld      hl, fp_c_one
        jr      fp_ld_fac
fp_xchg:                        ; swap FAC <-> farg
        ld      hl, fac
        ld      de, farg
        ld      b, 5
fx_l:   ld      a, (de)
        ld      c, (hl)
        ld      (hl), a
        ld      a, c
        ld      (de), a
        inc     hl
        inc     de
        djnz    fx_l
        ret
fp_neg:
        ld      a, (fac)
        or      a
        ret     z
        ld      a, (fac + 1)
        xor     080h
        ld      (fac + 1), a
        ret
fp_abs:
        ld      a, (fac + 1)
        and     07fh
        ld      (fac + 1), a
        ret
fp_sign:                        ; A = -1/0/+1
        ld      a, (fac)
        or      a
        ret     z
        ld      a, (fac + 1)
        and     080h
        ld      a, 1
        ret     z
        ld      a, -1
        ret

; ---- unpack / pack ----
unpack_fac:                     ; fsign/fexp/fman <- FAC
        ld      a, (fac)
        ld      (fexp), a
        or      a
        jr      z, uf_zero
        ld      a, (fac + 1)
        ld      (fsign), a
        and     07fh
        or      080h
        ld      (fman), a
        ld      a, (fac + 2)
        ld      (fman + 1), a
        ld      a, (fac + 3)
        ld      (fman + 2), a
        ld      a, (fac + 4)
        ld      (fman + 3), a
        xor     a
        ld      (fman + 4), a
        ret
uf_zero:
        ld      hl, fman
        ld      b, 5
        xor     a
uf_zl:  ld      (hl), a
        inc     hl
        djnz    uf_zl
        ld      (fsign), a
        ret
unpack_arg:                     ; asign/aexp/aman <- farg
        ld      a, (farg)
        ld      (aexp), a
        or      a
        jr      z, ua_zero
        ld      a, (farg + 1)
        ld      (asign), a
        and     07fh
        or      080h
        ld      (aman), a
        ld      a, (farg + 2)
        ld      (aman + 1), a
        ld      a, (farg + 3)
        ld      (aman + 2), a
        ld      a, (farg + 4)
        ld      (aman + 3), a
        xor     a
        ld      (aman + 4), a
        ret
ua_zero:
        ld      hl, aman
        ld      b, 5
        xor     a
ua_zl:  ld      (hl), a
        inc     hl
        djnz    ua_zl
        ld      (asign), a
        ret
; pack_fac: FAC <- fsign/fexp/fman (normalise + round).
; Carry set on overflow.
pack_fac:
        ld      a, (fexp)
        or      a
        jr      z, pf_zero
        ld      a, (fman)
        ld      b, a
        ld      a, (fman + 1)
        or      b
        ld      b, a
        ld      a, (fman + 2)
        or      b
        ld      b, a
        ld      a, (fman + 3)
        or      b
        ld      b, a
        ld      a, (fman + 4)
        or      b
        jr      z, pf_zero
pf_nrm:
        ld      a, (fman)
        and     080h
        jr      nz, pf_rnd
        call    fman_shl
        ld      a, (fexp)
        dec     a
        ld      (fexp), a
        jr      nz, pf_nrm
        jr      pf_zero
pf_rnd:
        ld      a, (fman + 4)
        cp      080h
        jr      c, pf_pack
        ld      hl, fman + 3
        call    man_inc
        jr      nc, pf_pack
        ld      a, 080h
        ld      (fman), a
        xor     a
        ld      (fman + 1), a
        ld      (fman + 2), a
        ld      (fman + 3), a
        ld      a, (fexp)
        inc     a
        ld      (fexp), a
        jr      z, pf_ovf
pf_pack:
        ld      a, (fexp)
        ld      (fac), a
        ld      a, (fman)
        and     07fh
        ld      b, a
        ld      a, (fsign)
        and     080h
        or      b
        ld      (fac + 1), a
        ld      a, (fman + 1)
        ld      (fac + 2), a
        ld      a, (fman + 2)
        ld      (fac + 3), a
        ld      a, (fman + 3)
        ld      (fac + 4), a
        or      a
        ret
pf_zero:
        xor     a
        ld      (fac), a
        ld      (fac + 1), a
        or      a
        ret
pf_ovf:
        scf
        ret
fman_shl:                       ; fman (5B) <<= 1
        ld      hl, fman + 4
        ld      b, 5
        or      a
fsl_l:  rl      (hl)
        dec     hl
        djnz    fsl_l
        ret
fman_shr:                       ; fman (5B) >>= 1
        ld      hl, fman
        ld      b, 5
        or      a
fsr_l:  rr      (hl)
        inc     hl
        djnz    fsr_l
        ret
fman_shrc:                      ; fman (5B) >>= 1 through
        ld      hl, fman        ; carry (carry-in at top)
        ld      b, 5
fsr_cl: rr      (hl)
        inc     hl
        djnz    fsr_cl
        ret
aman_shr:                       ; aman (5B) >>= 1
        ld      hl, aman
        ld      b, 5
        or      a
asr_l:  rr      (hl)
        inc     hl
        djnz    asr_l
        ret
man_inc:                        ; ++(4 bytes ending at (HL))
        ld      b, 4            ; carry out in carry
mi_l:   inc     (hl)
        ret     nz
        dec     hl
        djnz    mi_l
        scf
        ret

; ---- compare ----
; fp_cmp: A = -1/0/+1 for FAC vs farg
fp_cmp:
        ld      a, (fac)
        or      a
        jr      nz, fc_nz1
        ld      a, (farg)
        or      a
        ret     z
        ld      a, (farg + 1)
        and     080h
        ld      a, -1
        ret     z
        ld      a, 1
        ret
fc_nz1:
        ld      a, (farg)
        or      a
        jr      nz, fc_nz2
        jp      fp_sign
fc_nz2:
        ld      a, (farg + 1)
        ld      b, a
        ld      a, (fac + 1)
        xor     b
        and     080h
        jr      z, fc_same
        jp      fp_sign
fc_same:
        ld      a, (farg)
        ld      b, a
        ld      a, (fac)
        cp      b
        jr      nz, fc_mag
        ld      hl, fac + 1
        ld      de, farg + 1
        ld      b, 4
fc_ml:  ld      a, (de)
        ld      c, a
        ld      a, (hl)
        cp      c
        jr      nz, fc_mag2
        inc     hl
        inc     de
        djnz    fc_ml
        xor     a
        ret
fc_mag2:
        jr      c, fc_less
        jr      fc_gtr
fc_mag:
        jr      c, fc_less
fc_gtr:
        ld      a, (fac + 1)
        and     080h
        ld      a, 1
        ret     z
        ld      a, -1
        ret
fc_less:
        ld      a, (fac + 1)
        and     080h
        ld      a, -1
        ret     z
        ld      a, 1
        ret

; ---- add / sub ----
fp_add:                         ; FAC = FAC + farg
        ld      a, (farg)
        or      a
        ret     z
        ld      a, (fac)
        or      a
        jr      z, fa_take
        call    unpack_fac
        call    unpack_arg
        ld      a, (aexp)
        ld      b, a
        ld      a, (fexp)
        sub     b                   ; fexp - aexp
        jr      z, fa_aligned
        jr      c, fa_shift_fac     ; fexp < aexp
        ; fexp > aexp: shift arg right by A
        cp      41
        jr      nc, fa_retfac       ; arg vanishes
        ld      c, a
fa_sa:  call    aman_shr
        dec     c
        jr      nz, fa_sa
        jr      fa_aligned
fa_shift_fac:
        neg
        cp      41
        jr      nc, fa_take2        ; fac vanishes
        ld      c, a
        ld      a, (aexp)
        ld      (fexp), a
fa_sf:  call    fman_shr
        dec     c
        jr      nz, fa_sf
        jr      fa_aligned
fa_retfac:
        call    pack_fac_keep       ; FAC unchanged (repack
        ret                         ; not needed: just return)
fa_take2:
fa_take:
        ld      hl, farg
        jp      fp_ld_fac
fa_aligned:
        ld      a, (fsign)
        ld      b, a
        ld      a, (asign)
        xor     b
        and     080h
        jr      nz, fa_submag
        ld      hl, fman + 4
        ld      de, aman + 4
        ld      b, 5
        or      a
fa_al:  ld      a, (de)
        adc     a, (hl)
        ld      (hl), a
        dec     hl
        dec     de
        djnz    fa_al
        jr      nc, fa_pack
        call    fman_shrc           ; carry bit enters top
        ld      a, (fexp)
        inc     a
        ld      (fexp), a
        jp      z, pf_ovf
        jr      fa_pack
fa_submag:
        call    mag_cmp
        jr      nc, fa_do_sub
        ld      a, (asign)
        ld      (fsign), a
        ld      hl, fman
        ld      de, aman
        ld      b, 5
fa_swl: ld      a, (de)
        ld      c, (hl)
        ld      (hl), a
        ld      a, c
        ld      (de), a
        inc     hl
        inc     de
        djnz    fa_swl
fa_do_sub:
        ld      hl, fman + 4
        ld      de, aman + 4
        ld      b, 5
        or      a
fa_sl:  ld      a, (de)
        ld      c, a
        ld      a, (hl)
        sbc     a, c
        ld      (hl), a
        dec     hl
        dec     de
        djnz    fa_sl
fa_pack:
        jp      pack_fac
pack_fac_keep:
        ret
fp_sub:                         ; FAC = FAC - farg
        ld      a, (farg)
        or      a
        ret     z
        ld      a, (farg + 1)
        xor     080h
        ld      (farg + 1), a
        jp      fp_add
mag_cmp:                        ; carry if fman < aman (5B)
        ld      hl, fman
        ld      de, aman
        ld      b, 5
mc_l:   ld      a, (de)
        ld      c, a
        ld      a, (hl)
        cp      c
        ret     nz
        inc     hl
        inc     de
        djnz    mc_l
        or      a
        ret

; ---- multiply ----
fp_mul:                         ; FAC = FAC * farg
        ld      a, (fac)
        or      a
        ret     z
        ld      a, (farg)
        or      a
        jr      z, fp_zero_j
        call    unpack_fac
        call    unpack_arg
        ld      a, (fsign)
        ld      b, a
        ld      a, (asign)
        xor     b
        ld      (rsign), a
        ld      a, (fexp)
        ld      b, a
        ld      a, (aexp)
        add     a, b
        jr      c, fm_carry
        sub     128
        jr      z, fp_zero_j
        jr      c, fp_zero_j
        ld      (rexp), a
        jr      fm_prod
fm_carry:
        add     a, 128
        jr      c, fm_ovf
        ld      (rexp), a
        jr      fm_prod
fm_ovf:
        scf
        ret
fp_zero_j:
        jp      fp_zero
fm_prod:
        ld      hl, prod
        ld      b, 8
        xor     a
fz_zl:  ld      (hl), a
        inc     hl
        djnz    fz_zl
        xor     a
        ld      (mb_i), a
fm_il:  xor     a
        ld      (mb_j), a
fm_jl:  ld      a, (mb_i)
        ld      e, a
        ld      d, 0
        ld      hl, fman
        add     hl, de
        ld      a, (hl)
        ld      (mb_x), a
        ld      a, (mb_j)
        ld      e, a
        ld      d, 0
        ld      hl, aman
        add     hl, de
        ld      a, (hl)
        ld      (mb_y), a
        ld      a, (mb_i)
        ld      b, a
        ld      a, (mb_j)
        add     a, b
        ld      (mb_p), a
        call    mulbb_acc
        ld      a, (mb_j)
        inc     a
        ld      (mb_j), a
        cp      4
        jr      nz, fm_jl
        ld      a, (mb_i)
        inc     a
        ld      (mb_i), a
        cp      4
        jr      nz, fm_il
        ld      hl, prod
        ld      de, fman
        ld      bc, 5
        ldir
        ld      a, (rexp)
        ld      (fexp), a
        ld      a, (rsign)
        ld      (fsign), a
        ld      a, (prod)
        cp      080h
        jr      nc, fm_adj
        call    fman_shl            ; m < 2: fman = m * 2^39
        jr      fm_pk
fm_adj: ld      a, (fexp)           ; m >= 2: fman already
        inc     a                   ; (m/2) * 2^39, bump exp
        jr      z, fm_ovf
        ld      (fexp), a
fm_pk:  jp      pack_fac
; mulbb_acc: prod += (mb_x * mb_y) << ((6 - mb_p) * 8)
mulbb_acc:
        ld      a, (mb_x)
        ld      c, a
        ld      a, (mb_y)
        ld      e, c
        ld      d, 0                ; DE = x
        ld      hl, 0
        ld      b, 8
mb_ml:  add     hl, hl
        add     a, a
        jr      nc, mb_mn
        add     hl, de
mb_mn:  djnz    mb_ml
        ; HL = x*y; low byte -> prod[p+1], high -> prod[p]
        ld      a, (mb_p)
        ld      e, a
        ld      d, 0
        ld      ix, prod
        add     ix, de
        ld      a, (ix + 1)
        add     a, l
        ld      (ix + 1), a
        jr      nc, mb_h
        inc     (ix + 0)
        jr      nz, mb_h
        push    ix
        pop     hl
mb_ca1: dec     hl
        inc     (hl)
        jr      z, mb_ca1
mb_h:   ld      a, (ix + 0)
        add     a, h
        ld      (ix + 0), a
        ret     nc
        push    ix
        pop     hl
mb_ca2: dec     hl
        inc     (hl)
        jr      z, mb_ca2
        ret

; ---- divide ----
fp_div:                         ; FAC = FAC / farg
        ld      a, (farg)
        or      a
        jp      z, err_div0
        ld      a, (fac)
        or      a
        ret     z
        call    unpack_fac
        call    unpack_arg
        ld      a, (fsign)
        ld      b, a
        ld      a, (asign)
        xor     b
        ld      (rsign), a
        ld      a, (aexp)
        ld      b, a
        ld      a, (fexp)
        sub     b
        jr      c, fd_neg
        add     a, 128
        jr      c, fd_ovf
        ld      (rexp), a
        jr      fd_go
fd_neg:
        add     a, 128
        jr      c, fd_ok
        jp      fp_zero
fd_ok:  ld      (rexp), a
        jr      fd_go
fd_ovf:
        scf
        ret
fd_go:
        xor     a
        ld      (fd_phase), a
        ld      a, (rexp)
        ld      (fexp), a
        ; if fman < aman (32-bit), halve the divisor
        ; instead (shifting fman left would lose its top
        ; bit) and compensate the exponent.
        call    mag_cmp32
        jr      nc, fd_div
        call    aman_shr
        ld      a, (fexp)
        dec     a
        ld      (fexp), a
        ; fall through
fd_div:
        ; remainder rman = 0, fman[0..3]; divisor = aman.
        ; 40 rounds: rman = (rman<<1) | next bit of the
        ; dividend stream: the dividend's bits are fman
        ; followed by zeros.  We hold the remaining
        ; dividend in fman and shift it left each round,
        ; the bit leaving fman enters rman.
        ld      hl, rman
        ld      b, 5
        xor     a
fd_zr:  ld      (hl), a
        inc     hl
        djnz    fd_zr
        ld      hl, qman
        ld      b, 5
fd_zq:  ld      (hl), a
        inc     hl
        djnz    fd_zq
        ld      a, 40
        ld      (mb_i), a
fd_loop:
        ; shift fman left, carry-out -> carry flag
        ld      hl, fman + 4
        ld      b, 5
        or      a
fd_fl:  rl      (hl)
        dec     hl
        djnz    fd_fl
        ; shift rman left through carry; the carry-out
        ; is bit 40 of the true remainder (rman can reach
        ; 2*divisor-1, a 41-bit value)
        ld      hl, rman + 4
        ld      b, 5
fd_rl:  rl      (hl)
        dec     hl
        djnz    fd_rl
        push    af                  ; save bit40 flag
        ; shift qman left
        ld      hl, qman + 4
        ld      b, 5
        or      a
fd_ql:  rl      (hl)
        dec     hl
        djnz    fd_ql
        pop     af
        jr      c, fd_dosub         ; bit40 set: rem >= div
        ; if rman >= aman (as 40-bit with aman[4]=0): sub
        call    rman_cmp
        jr      c, fd_nosub
fd_dosub:
        ld      hl, rman + 4
        ld      de, aman + 4
        ld      b, 5
        or      a
fd_sl:  ld      a, (de)
        ld      c, a
        ld      a, (hl)
        sbc     a, c
        ld      (hl), a
        dec     hl
        dec     de
        djnz    fd_sl
        ld      a, (qman + 4)
        or      1
        ld      (qman + 4), a
fd_nosub:
        ld      a, (mb_i)
        dec     a
        ld      (mb_i), a
        jr      nz, fd_loop
        ld      a, (fd_phase)
        or      a
        jr      nz, fd_fin
        ; phase 0 done: integer bit (1) computed, remainder
        ; in rman, dividend stream exhausted (fman = 0).
        ; Phase 1: 40 more rounds streaming zeros collect
        ; the fraction bits; then set the leading 1.
        ld      a, 1
        ld      (fd_phase), a
        ld      hl, qman
        ld      b, 5
        xor     a
fd_zq2: ld      (hl), a
        inc     hl
        djnz    fd_zq2
        ld      a, 40
        ld      (mb_i), a
        jr      fd_loop
fd_fin: ld      hl, qman            ; fraction bits sit one
        ld      b, 5                ; position too high: shift
        or      a                   ; the 5-byte field right 1
fd_sr:  rr      (hl)
        inc     hl
        djnz    fd_sr
        ld      a, (qman)
        or      080h                ; leading 1 at bit 39
        ld      (qman), a
        ld      hl, qman
        ld      de, fman
        ld      bc, 5
        ldir
        ld      a, (rsign)
        ld      (fsign), a
        jp      pack_fac
fd_phase: db 0
rman_cmp:                       ; carry if rman < aman (5B)
        ld      hl, rman
        ld      de, aman
        ld      b, 5
rc_l:   ld      a, (de)
        ld      c, a
        ld      a, (hl)
        cp      c
        ret     nz
        inc     hl
        inc     de
        djnz    rc_l
        or      a
        ret
mag_cmp32:                      ; carry if fman[0..3] < aman[0..3]
        ld      hl, fman
        ld      de, aman
        ld      b, 4
mc3_l:  ld      a, (de)
        ld      c, a
        ld      a, (hl)
        cp      c
        ret     nz
        inc     hl
        inc     de
        djnz    mc3_l
        or      a
        ret

; ---- integer conversions ----
; fp_from_i16: FAC = (HL) signed
fp_from_i16:
        ld      a, h
        or      l
        jp      z, fp_zero
        ld      (fsign), a          ; bit7 of H = sign byte
        bit     7, h
        jr      z, fi_pos
        ld      a, l
        cpl
        ld      l, a
        ld      a, h
        cpl
        ld      h, a
        inc     hl
fi_pos:
        ; HL = magnitude (1..32768).  Normalise into fman:
        ; want mantissa in [1,2): value = HL = m * 2^e with
        ; m in [1,2): e = position of top bit.
        ld      a, 128 + 15
        ld      (fexp), a
        ; fman = HL << 16 initially (HL in top 16 bits of
        ; the 32-bit fraction field, i.e. value =
        ; HL / 2^16 * 2^... adjust by shifting.
        ld      a, h
        ld      (fman), a
        ld      a, l
        ld      (fman + 1), a
        xor     a
        ld      (fman + 2), a
        ld      (fman + 3), a
        ld      (fman + 4), a
        ; value = (fman / 2^39) * 2^(fexp-128+?)... we set
        ; fman so that HL occupies bits 39..24: fman/2^39 =
        ; HL/2^15... let pack normalise: fman as [1,2)
        ; fraction F satisfies value = F * 2^(fexp-128).
        ; F = HL / 2^k where k = top bit index.  With HL in
        ; bits 39..24, F = HL / 2^15 gives F in [1,2) iff
        ; HL in [2^15, 2^16) - only for HL=32768.  General:
        ; pack_fac shifts left until top bit set, each
        ; shift decrements fexp: starting F0 = HL/2^15 with
        ; fexp-128 = 15 -> value = HL/2^15 * 2^15 = HL.
        ; After s left shifts F = HL/2^(15-s), fexp-128 =
        ; 15-s: value = HL.  Correct for all HL.
        jp      pack_fac
; fp_to_i16: HL = trunc(FAC) toward zero; carry if the
; truncated value is outside -32768..32767.
fp_to_i16:
        ld      a, (fac)
        or      a
        jr      z, ti_zero
        call    unpack_fac
        ld      a, (fexp)
        sub     128                 ; true exponent e
        jr      c, ti_zero          ; |x| < 1
        cp      16
        jr      nc, ti_big          ; |x| >= 65536
        ; Integer part I = frac32 >> (31 - e).  fman40 =
        ; frac32 << 8, so I = fman40 >> (39 - e), landing
        ; in the low 16 bits (fman+3, fman+4).
        ld      b, a                ; e
        ld      a, 39
        sub     b
        ld      c, a                ; shift count 24..39
ti_sh:  call    fman_shr
        dec     c
        jr      nz, ti_sh
ti_take:
        ld      a, (fman + 3)
        ld      h, a
        ld      a, (fman + 4)
        ld      l, a
        ; range check for signed 16-bit
        ld      a, (fsign)
        and     080h
        jr      nz, ti_neg
        ld      a, h
        cp      080h
        jr      nc, ti_big          ; > 32767 (incl 32768)
        or      a
        ret
ti_neg:
        ld      a, h
        cp      081h
        jr      nc, ti_big
        cp      080h
        jr      nz, ti_negok
        ld      a, l
        or      a
        jr      nz, ti_big          ; < -32768
ti_negok:
        ld      a, l
        cpl
        ld      l, a
        ld      a, h
        cpl
        ld      h, a
        inc     hl
        or      a
        ret
ti_zero:
        ld      hl, 0
        or      a
        ret
ti_big:
        scf
        ret
trunc_cnt: db 0
; fp_fint: FAC = floor(FAC) (BASIC INT)
fp_fint:
        ld      a, (fac)
        or      a
        ret     z
        ld      a, (fac + 1)
        and     080h
        push    af                  ; sign (Z set if +)
        call    fp_trunc2
        pop     af
        ret     z                   ; positive: trunc = floor
        ; negative: if truncation lost bits, subtract 1
        ld      a, (trunc_lost)
        or      a
        ret     z
        ld      hl, fp_c_one
        call    fp_ld_arg
        jp      fp_sub              ; FAC = trunc - 1
; fp_trunc: FAC = trunc(FAC) toward zero
fp_trunc:
        jp      fp_trunc2
; fp_trunc2: trunc toward zero, sets (trunc_lost) = 1 if
; any fraction bit was dropped.
fp_trunc2:
        xor     a
        ld      (trunc_lost), a
        ld      a, (fac)
        or      a
        ret     z
        call    unpack_fac
        ld      a, (fexp)
        sub     128
        jr      c, ft2_zero         ; |x| < 1
        cp      39
        ret     nc                  ; already integral
        ld      b, a
        ld      a, 39
        sub     b
        ld      (trunc_cnt), a
        ld      c, a
        ; shift right k times; the carry out of each
        ; fman_shr is a dropped bit.
ft2_s1: call    fman_shr
        jr      nc, ft2_s1n
        ld      a, 1
        ld      (trunc_lost), a
ft2_s1n:
        dec     c
        jr      nz, ft2_s1
        ld      a, (trunc_cnt)
        ld      c, a
ft2_s2: call    fman_shl
        dec     c
        jr      nz, ft2_s2
        jp      pack_fac
ft2_zero:
        ; |x| < 1: trunc = 0, lost = 1 (x nonzero)
        ld      a, 1
        ld      (trunc_lost), a
        jp      pf_zero
