; ybfp2.inc - YAHBI FP: conversions, transcendentals, RND.
; Error exits jump to labels provided by the main program:
; err_div0, err_func (illegal function call), err_overflow.
; ---------------------------------------------------------------

fp_f2a:                         ; farg <- FAC
        ld      hl, fac
        ld      de, farg
        ld      bc, 5
        ldir
        ret
fp_save:                        ; (DE) <- FAC  (DE = 5-byte buf)
        ld      hl, fac
        ld      bc, 5
        ldir
        ret
fp_load:                        ; FAC <- (HL)
        jp      fp_ld_fac

; ---- 10^n ----
; fp_pow10: FAC = 10^A (A signed, -30..30)
fp_pow10:
        ld      (p10_n), a
        call    fp_one
        ld      a, (p10_n)
        or      a
        ret     z
        bit     7, a
        jr      nz, p10_neg
        ld      b, a
p10_ml: push    bc
        ld      hl, fp_c_ten
        call    fp_ld_arg
        call    fp_mul
        pop     bc
        djnz    p10_ml
        ret
p10_neg:
        neg
        ld      b, a
p10_dl: push    bc
        ld      hl, fp_c_ten
        call    fp_ld_arg
        call    fp_div
        pop     bc
        djnz    p10_dl
        ret

; ---- text -> FP ----
; fp_parse: HL -> text; reads a number (sign, digits, '.',
; E-notation).  HL left at the first unused char.
; Carry set if no digits were read.
fp_parse:
        xor     a
        ld      (num_sign), a
        ld      (num_frac), a
        ld      (num_seen), a
        ld      (num_dot), a
        ld      a, (hl)
        cp      '-'
        jr      nz, np_p1
        ld      a, 1
        ld      (num_sign), a
        inc     hl
        jr      np_main
np_p1:  cp      '+'
        jr      nz, np_main
        inc     hl
np_main:
        call    fp_zero
np_loop:
        ld      a, (hl)
        cp      '.'
        jr      z, np_dot
        sub     '0'
        jr      c, np_exp
        cp      10
        jr      nc, np_exp
        ld      (num_d), a
        ld      a, 1
        ld      (num_seen), a
        push    hl
        ld      hl, fp_c_ten
        call    fp_ld_arg
        call    fp_mul
        ld      de, ntmp
        call    fp_save
        ld      a, (num_d)
        ld      l, a
        ld      h, 0
        call    fp_from_i16
        call    fp_f2a
        ld      hl, ntmp
        call    fp_ld_fac
        call    fp_add
        pop     hl
        inc     hl
        ld      a, (num_dot)
        or      a
        jr      z, np_loop
        ld      a, (num_frac)
        inc     a
        ld      (num_frac), a
        jr      np_loop
np_dot:
        ld      a, (num_dot)
        or      a
        jr      nz, np_exp
        ld      a, 1
        ld      (num_dot), a
        inc     hl
        jr      np_loop
np_exp:
        xor     a
        ld      (num_e), a
        ld      (num_esign), a
        ld      a, (hl)
        cp      'E'
        jr      z, np_e1
        cp      'e'
        jr      nz, np_apply
np_e1:  inc     hl
        ld      a, (hl)
        cp      '-'
        jr      nz, np_e2
        ld      a, 1
        ld      (num_esign), a
        inc     hl
        jr      np_e3
np_e2:  cp      '+'
        jr      nz, np_e3
        inc     hl
np_e3:  ld      a, (hl)
        sub     '0'
        jr      c, np_apply
        cp      10
        jr      nc, np_apply
        ld      b, a
        ld      a, (num_e)
        ld      c, a
        add     a, a
        add     a, a
        add     a, c
        add     a, a                ; e*10
        add     a, b
        ld      (num_e), a
        inc     hl
        jr      np_e3
np_apply:
        ld      a, (num_seen)
        or      a
        jr      z, np_none
        ld      a, (num_e)
        ld      b, a
        ld      a, (num_esign)
        or      a
        jr      z, np_x1
        ld      a, b
        neg
        ld      b, a
np_x1:  ld      a, (num_frac)
        ld      c, a
        ld      a, b
        sub     c
        ld      (num_x), a
        or      a
        jr      z, np_sign
        bit     7, a
        jr      nz, np_div10
        ld      b, a
np_m10: push    bc
        push    hl
        ld      hl, fp_c_ten
        call    fp_ld_arg
        call    fp_mul
        pop     hl
        pop     bc
        djnz    np_m10
        jr      np_sign
np_div10:
        neg
        ld      b, a
np_d10: push    bc
        push    hl
        ld      hl, fp_c_ten
        call    fp_ld_arg
        call    fp_div
        pop     hl
        pop     bc
        djnz    np_d10
np_sign:
        ld      a, (num_sign)
        or      a
        ret     z
        jp      fp_neg
np_none:
        scf
        ret

; ---- FP -> text ----
; fp_tostr: FAC (destroyed) -> ASCII at DE, NUL-terminated.
; Plain notation for decimal exponents -2..6, else
; d.ddddddE+XX style.  Output goes through ts_putc using
; the (ts_out) pointer; DE is returned at the NUL.
ts_putc:
        push    hl
        ld      hl, (ts_out)
        ld      (hl), a
        inc     hl
        ld      (ts_out), hl
        pop     hl
        ret
fp_tostr:
        ld      (ts_out), de
        ld      a, (fac)
        or      a
        jp      z, ts_zero
        ld      a, (fac + 1)
        and     080h
        jr      z, ts_pos
        ld      a, '-'
        call    ts_putc
        call    fp_abs
ts_pos:
        xor     a
        ld      (ts_e), a
ts_n1:  ; while FAC >= 10: /= 10, e++
        ld      hl, fp_c_ten
        call    fp_ld_arg
        call    fp_cmp
        cp      -1
        jr      z, ts_n2
        ld      hl, fp_c_ten
        call    fp_ld_arg
        call    fp_div
        ld      a, (ts_e)
        inc     a
        ld      (ts_e), a
        jr      ts_n1
ts_n2:  ; while FAC < 1: *= 10, e--
        ld      hl, fp_c_one
        call    fp_ld_arg
        call    fp_cmp
        cp      -1
        jr      nz, ts_digits
        ld      hl, fp_c_ten
        call    fp_ld_arg
        call    fp_mul
        ld      a, (ts_e)
        dec     a
        ld      (ts_e), a
        jr      ts_n2
ts_digits:
        ld      hl, digbuf
        ld      (digptr), hl
        ld      b, 8
ts_dl:  push    bc
        ld      de, ntmp
        call    fp_save
        call    fp_trunc2
        call    fp_to_i16
        ld      a, l
        ld      (ts_d), a
        ld      hl, (digptr)
        ld      (hl), a
        inc     hl
        ld      (digptr), hl
        ld      hl, ntmp
        call    fp_ld_fac
        ld      a, (ts_d)
        ld      l, a
        ld      h, 0
        call    fp_from_i16
        call    fp_f2a
        ld      hl, ntmp
        call    fp_ld_fac
        call    fp_sub              ; fac = frac part
        ld      hl, fp_c_ten
        call    fp_ld_arg
        call    fp_mul
        pop     bc
        djnz    ts_dl
        ; round at 7 digits using digit 8
        ld      a, (digbuf + 7)
        cp      5
        jr      c, ts_fmt
        ld      hl, digbuf + 6
        ld      b, 7
ts_ru:  ld      a, (hl)
        inc     a
        cp      10
        jr      nz, ts_ru2
        ld      (hl), 0
        dec     hl
        djnz    ts_ru
        ld      a, 1
        ld      (digbuf), a
        ld      a, (ts_e)
        inc     a
        ld      (ts_e), a
        jr      ts_fmt
ts_ru2: ld      (hl), a
ts_fmt:
        ld      a, (ts_e)
        ld      b, a
        add     a, 2
        and     080h
        jp      nz, ts_sci          ; e < -2
        ld      a, b
        bit     7, a
        jr      nz, ts_small        ; e = -1 or -2
        cp      7
        jp      nc, ts_sci          ; e > 6
        ; integer part: digits[0..e]
        ld      hl, digbuf
        ld      c, b
        inc     c                   ; e+1 digits
ts_ip:  ld      a, (hl)
        add     a, '0'
        call    ts_putc
        inc     hl
        dec     c
        jr      nz, ts_ip
        ; fraction: digits[e+1..6], count = 6-e, trimmed
        ld      a, 6
        sub     b
        jp      z, ts_done
        ld      c, a
        ld      hl, digbuf + 6
ts_tz:  ld      a, (hl)
        or      a
        jr      nz, ts_tz2
        dec     hl
        dec     c
        jr      nz, ts_tz
        jp      ts_done
ts_tz2: ; C = significant fraction digits
        ld      a, '.'
        call    ts_putc
        ld      a, b
        ld      e, a
        ld      d, 0
        ld      hl, digbuf + 1
        add     hl, de              ; digbuf + e + 1
        push    hl
        pop     ix
ts_fl:  ld      a, (ix + 0)
        add     a, '0'
        call    ts_putc
        inc     ix
        dec     c
        jr      nz, ts_fl
        jp      ts_done
ts_small:
        ; 0.00ddd form (e = -1 or -2)
        ld      a, '0'
        call    ts_putc
        ld      a, '.'
        call    ts_putc
        ld      a, b
        neg
        dec     a                   ; leading zeros
        jr      z, ts_sz
        ld      c, a
ts_sz0: ld      a, '0'
        call    ts_putc
        dec     c
        jr      nz, ts_sz0
ts_sz:  ld      hl, digbuf + 6
        ld      c, 7
ts_st:  ld      a, (hl)
        or      a
        jr      nz, ts_st2
        dec     hl
        dec     c
        jr      nz, ts_st
        jp      ts_done
ts_st2: ld      hl, digbuf
ts_sl:  ld      a, (hl)
        add     a, '0'
        call    ts_putc
        inc     hl
        dec     c
        jr      nz, ts_sl
        jp      ts_done
ts_sci:
        ld      a, (digbuf)
        add     a, '0'
        call    ts_putc
        ld      hl, digbuf + 6
        ld      c, 6
ts_ct:  ld      a, (hl)
        or      a
        jr      nz, ts_ct2
        dec     hl
        dec     c
        jr      nz, ts_ct
        jr      ts_ce
ts_ct2: ld      a, '.'
        call    ts_putc
        ld      hl, digbuf + 1
ts_cl:  ld      a, (hl)
        add     a, '0'
        call    ts_putc
        inc     hl
        dec     c
        jr      nz, ts_cl
ts_ce:  ld      a, 'E'
        call    ts_putc
        ld      a, b
        bit     7, a
        jr      z, ts_ep
        ld      a, '-'
        call    ts_putc
        ld      a, b
        neg
        jr      ts_e2
ts_ep:  ld      a, '+'
        call    ts_putc
        ld      a, b
ts_e2:  ; A = |e|: print as two digits
        ld      c, 0
ts_et:  cp      10
        jr      c, ts_eu
        sub     10
        inc     c
        jr      ts_et
ts_eu:  push    af
        ld      a, c
        add     a, '0'
        call    ts_putc
        pop     af
        add     a, '0'
        call    ts_putc
        jr      ts_done
ts_zero:
        ld      a, '0'
        call    ts_putc
ts_done:
        xor     a
        call    ts_putc
        ld      de, (ts_out)
        dec     de                  ; back to the NUL
        ret
; fp_save2: like fp_save but (ntmp) was already loaded;
; saves FAC to (ntmp) -- used by ts_dl where DE is spare.
fp_save2:
        ld      hl, fac
        ld      bc, 5
        ldir
        ret

; ---- Horner helper ----
; (hor_ptr) -> table of (hor_n) FP5 constants, x at hor_x.
; FAC = c0; then FAC = FAC * x + ci for each remaining.
fp_horner:
        ld      hl, (hor_ptr)
        call    fp_ld_fac
        ld      hl, (hor_ptr)
        ld      de, 5
        add     hl, de
        ld      (hor_ptr), hl
        ld      a, (hor_n)
        dec     a
        ret     z
        ld      (hor_i), a
fh_loop:
        ld      de, hor_tmp
        call    fp_save
        ld      hl, hor_x
        call    fp_ld_arg
        ld      hl, hor_tmp
        call    fp_ld_fac
        call    fp_mul
        ld      hl, (hor_ptr)
        call    fp_ld_arg
        call    fp_add
        ld      hl, (hor_ptr)
        ld      de, 5
        add     hl, de
        ld      (hor_ptr), hl
        ld      a, (hor_i)
        dec     a
        ld      (hor_i), a
        jr      nz, fh_loop
        ret

; ---- SQR ----
fp_sqr:
        ld      a, (fac)
        or      a
        ret     z
        ld      a, (fac + 1)
        and     080h
        jp      nz, err_func
        ld      de, ntmp
        call    fp_save             ; ntmp = x
        call    unpack_fac
        ld      a, (fexp)
        sub     128
        sra     a
        add     a, 128
        ld      (fexp), a
        ld      a, 0c0h
        ld      (fman), a
        xor     a
        ld      (fman + 1), a
        ld      (fman + 2), a
        ld      (fman + 3), a
        ld      (fman + 4), a
        ld      (fsign), a
        call    pack_fac            ; fac = guess
        ld      de, sqg
        call    fp_save
        ld      b, 6
sq_loop:
        push    bc
        ld      hl, ntmp
        call    fp_ld_fac
        ld      hl, sqg
        call    fp_ld_arg
        call    fp_div              ; x / g
        ld      hl, sqg
        call    fp_ld_arg
        call    fp_add              ; x/g + g
        ld      hl, fp_c_half
        call    fp_ld_arg
        call    fp_mul              ; average
        ld      de, sqg
        call    fp_save
        pop     bc
        djnz    sq_loop
        ld      hl, sqg
        jp      fp_ld_fac

; ---- EXP ----
fp_exp:
        ld      de, argx
        call    fp_save
        ld      hl, fp_c_ln2
        call    fp_ld_arg
        call    fp_div              ; x / ln2
        call    fp_trunc2
        call    fp_to_i16
        jp      c, err_overflow
        ; n must be in -128..127
        bit     7, h
        jr      nz, exn_neg
        ld      a, h
        or      a
        jp      nz, err_overflow
        bit     7, l
        jp      nz, err_overflow
        jr      exn_ok
exn_neg:
        ld      a, h
        cp      0ffh
        jp      nz, fp_zero         ; n <= -256: exp -> 0
        bit     7, l
        jp      z, fp_zero          ; n in -256..-129
exn_ok:
        ld      a, l
        ld      (exp_n), a
        call    fp_from_i16         ; fac = n (HL still n)
        ld      hl, fp_c_ln2
        call    fp_ld_arg
        call    fp_mul              ; n * ln2
        ld      de, ntmp
        call    fp_save
        ld      hl, argx
        call    fp_ld_fac
        ld      hl, ntmp
        call    fp_ld_arg
        call    fp_sub              ; r = x - n ln2
        ld      de, exr
        call    fp_save
        ld      hl, exr
        ld      de, hor_x
        ld      bc, 5
        ldir
        ld      hl, exp_coeffs
        ld      (hor_ptr), hl
        ld      a, 12
        ld      (hor_n), a
        call    fp_horner           ; exp(r)
        ; scale by 2^n
        call    unpack_fac
        ld      a, (exp_n)
        ld      b, a
        ld      a, (fexp)
        add     a, b
        jr      c, ex_carry
        jr      z, ex_small
        ld      (fexp), a
        jp      pack_fac
ex_carry:
        ; carry set: with a negative n this is the normal
        ; two's-complement wrap, not an overflow
        ld      a, (exp_n)
        bit     7, a
        jp      z, err_overflow     ; positive n + carry: overflow
        ld      a, (fexp)
        ld      b, a
        ld      a, (exp_n)
        add     a, b
        jr      z, ex_small
        ld      (fexp), a
        jp      pack_fac
ex_small:
        jp      fp_zero

; ---- LOG (natural) ----
fp_log:
        ld      a, (fac)
        or      a
        jp      z, err_func
        ld      a, (fac + 1)
        and     080h
        jp      nz, err_func
        call    unpack_fac
        ld      a, (fexp)
        sub     128
        ld      (log_e), a
        xor     a
        ld      (fsign), a
        ld      a, 128
        ld      (fexp), a
        call    pack_fac            ; fac = m in [1,2)
        ld      hl, fp_c_sqrt2
        call    fp_ld_arg
        call    fp_cmp
        cp      1
        jr      nz, lg_z            ; m <= sqrt2
        ; m /= 2, e++
        call    unpack_fac
        ld      a, 127
        ld      (fexp), a
        call    pack_fac
        ld      a, (log_e)
        inc     a
        ld      (log_e), a
lg_z:   ; z = (m-1)/(m+1)
        ld      de, ntmp
        call    fp_save             ; ntmp = m
        ld      hl, fp_c_one
        call    fp_ld_arg
        call    fp_sub              ; m - 1
        ld      de, ntmp2
        call    fp_save
        ld      hl, ntmp
        call    fp_ld_fac
        ld      hl, fp_c_one
        call    fp_ld_arg
        call    fp_add              ; m + 1
        call    fp_f2a
        ld      hl, ntmp2
        call    fp_ld_fac
        call    fp_div              ; z
        ld      de, loz
        call    fp_save
        call    fp_f2a
        call    fp_mul              ; z^2 (fac=z, arg=z)
        ld      de, hor_x
        call    fp_save
        ld      hl, log_coeffs
        ld      (hor_ptr), hl
        ld      a, 5
        ld      (hor_n), a
        call    fp_horner
        ld      hl, loz
        call    fp_ld_arg
        call    fp_mul              ; ln(m)
        ld      a, (log_e)
        or      a
        ret     z
        ld      de, ntmp
        call    fp_save
        ld      a, (log_e)
        ld      l, a
        rla
        sbc     a, a
        ld      h, a                ; sign-extend e to HL
        call    fp_from_i16
        ld      hl, fp_c_ln2
        call    fp_ld_arg
        call    fp_mul              ; e * ln2
        call    fp_f2a
        ld      hl, ntmp
        call    fp_ld_fac
        jp      fp_add

; ---- argument reduction for SIN/COS ----
; fp_reduce: fac = x -> r in [-pi, pi]
fp_reduce:
        ld      de, argx
        call    fp_save
        ld      hl, fp_c_2pi
        call    fp_ld_arg
        call    fp_div
        call    fp_trunc2
        call    fp_to_i16
        jr      c, rd_zero
        call    fp_from_i16
        ld      hl, fp_c_2pi
        call    fp_ld_arg
        call    fp_mul
        ld      de, ntmp
        call    fp_save
        ld      hl, argx
        call    fp_ld_fac
        ld      hl, ntmp
        call    fp_ld_arg
        call    fp_sub              ; r in (-2pi, 2pi)
        ld      de, ntmp
        call    fp_save             ; ntmp = r
        ; if r > pi: r -= 2pi
        ld      hl, fp_c_pi
        call    fp_ld_arg
        call    fp_cmp
        cp      1
        jr      nz, rd_chk2
        ld      hl, ntmp
        call    fp_ld_fac
        ld      hl, fp_c_2pi
        call    fp_ld_arg
        jp      fp_sub
rd_chk2:
        ; if r < -pi: r += 2pi
        ld      hl, fp_c_pi
        call    fp_ld_fac
        call    fp_neg
        call    fp_f2a              ; farg = -pi
        ld      hl, ntmp
        call    fp_ld_fac
        call    fp_cmp
        cp      -1
        jr      nz, rd_keep
        ld      hl, fp_c_2pi
        call    fp_ld_arg
        jp      fp_add
rd_keep:
        ld      hl, ntmp
        jp      fp_ld_fac
rd_zero:
        jp      fp_zero

; ---- SIN ----
fp_sin:
        call    fp_reduce
        ; fold to [-pi/2, pi/2]
        ld      de, ntmp
        call    fp_save
        ld      hl, fp_c_pi2
        call    fp_ld_arg
        ld      hl, ntmp
        call    fp_ld_fac
        call    fp_cmp              ; r vs pi/2
        cp      1
        jr      nz, sn_c2
        ; r = pi - r
        ld      hl, fp_c_pi
        call    fp_ld_fac
        ld      hl, ntmp
        call    fp_ld_arg
        call    fp_sub
        jr      sn_poly
sn_c2:  ld      hl, fp_c_pi2
        call    fp_ld_fac
        call    fp_neg
        call    fp_f2a
        ld      hl, ntmp
        call    fp_ld_fac
        call    fp_cmp              ; r vs -pi/2
        cp      -1
        jr      nz, sn_rest
        ; r = -pi - r
        ld      hl, fp_c_pi
        call    fp_ld_fac
        call    fp_neg
        ld      hl, ntmp
        call    fp_ld_arg
        call    fp_sub
        jr      sn_poly
sn_rest:
        ld      hl, ntmp
        call    fp_ld_fac
sn_poly:
        ld      de, ntmp
        call    fp_save             ; ntmp = r
        call    fp_f2a
        call    fp_mul              ; u = r^2
        ld      de, hor_x
        call    fp_save
        ld      hl, sin_coeffs
        ld      (hor_ptr), hl
        ld      a, 6
        ld      (hor_n), a
        call    fp_horner
        ld      hl, ntmp
        call    fp_ld_arg
        jp      fp_mul              ; * r

; ---- COS ----
fp_cos:
        call    fp_reduce
        xor     a
        ld      (cos_neg), a
        ld      a, (fac + 1)
        and     080h
        jr      z, cs_pos
        call    fp_abs
cs_pos: ; if r > pi/2: r = pi - r, negate
        ld      de, ntmp
        call    fp_save
        ld      hl, fp_c_pi2
        call    fp_ld_arg
        ld      hl, ntmp
        call    fp_ld_fac
        call    fp_cmp
        cp      1
        jr      nz, cs_poly0
        ld      hl, fp_c_pi
        call    fp_ld_fac
        ld      hl, ntmp
        call    fp_ld_arg
        call    fp_sub
        ld      a, 1
        ld      (cos_neg), a
        jr      cs_poly
cs_poly0:
        ld      hl, ntmp
        call    fp_ld_fac
cs_poly:
        ld      de, ntmp
        call    fp_save
        call    fp_f2a
        call    fp_mul              ; u = r^2
        ld      de, hor_x
        call    fp_save
        ld      hl, cos_coeffs
        ld      (hor_ptr), hl
        ld      a, 6
        ld      (hor_n), a
        call    fp_horner
        ld      a, (cos_neg)
        or      a
        ret     z
        jp      fp_neg

; ---- TAN ----
fp_tan:
        ld      de, pwb
        call    fp_save             ; pwb = x
        call    fp_sin
        ld      de, ntmp
        call    fp_save             ; ntmp = sin(x)
        ld      hl, pwb
        call    fp_ld_fac
        call    fp_cos
        call    fp_f2a              ; farg = cos(x)
        ld      hl, ntmp
        call    fp_ld_fac
        jp      fp_div              ; div0 -> err_div0

; ---- ATN ----
fp_atn:
        xor     a
        ld      (atn_rec), a
        ld      (atn_sign), a
        ld      a, (fac + 1)
        and     080h
        jr      z, at_pos
        ld      a, 1
        ld      (atn_sign), a
        call    fp_abs
at_pos:
        ld      hl, fp_c_one
        call    fp_ld_arg
        call    fp_cmp              ; |x| vs 1
        cp      1
        jr      nz, at_red
        ; x = 1/x
        ld      a, 1
        ld      (atn_rec), a
        call    fp_f2a
        ld      hl, fp_c_one
        call    fp_ld_fac
        call    fp_div
at_red: ; two half-angle steps: x = x/(1+sqrt(1+x^2))
        ld      b, 2
at_rl:  push    bc
        ld      de, ntmp2
        call    fp_save             ; ntmp2 = x
        call    fp_f2a
        call    fp_mul              ; x^2
        ld      hl, fp_c_one
        call    fp_ld_arg
        call    fp_add
        call    fp_sqr              ; sqrt(1+x^2)
        ld      hl, fp_c_one
        call    fp_ld_arg
        call    fp_add              ; 1 + sqrt
        call    fp_f2a
        ld      hl, ntmp2
        call    fp_ld_fac
        call    fp_div
        pop     bc
        djnz    at_rl
        ; series
        ld      de, ntmp
        call    fp_save
        call    fp_f2a
        call    fp_mul              ; u = x^2
        ld      de, hor_x
        call    fp_save
        ld      hl, atn_coeffs
        ld      (hor_ptr), hl
        ld      a, 6
        ld      (hor_n), a
        call    fp_horner
        ld      hl, ntmp
        call    fp_ld_arg
        call    fp_mul              ; atn(z)
        ld      hl, fp_c_4
        call    fp_ld_arg
        call    fp_mul              ; * 4
        ld      a, (atn_rec)
        or      a
        jr      z, at_sign
        ; result = pi/2 - result
        ld      de, ntmp
        call    fp_save
        ld      hl, fp_c_pi2
        call    fp_ld_fac
        ld      hl, ntmp
        call    fp_ld_arg
        call    fp_sub
at_sign:
        ld      a, (atn_sign)
        or      a
        ret     z
        jp      fp_neg

; ---- POW: FAC = FAC ^ farg ----
fp_pow:
        ld      hl, farg
        ld      de, pwe
        ld      bc, 5
        ldir
        ld      hl, fac
        ld      de, pwb
        ld      bc, 5
        ldir
        xor     a
        ld      (pow_neg), a
        ld      a, (pwb)
        or      a
        jr      nz, pw_nz
        ; base 0
        ld      hl, pwe
        call    fp_ld_fac
        call    fp_sign
        or      a
        jp      z, fp_one           ; 0^0 = 1
        cp      1
        jp      z, fp_zero          ; 0^positive = 0
        jp      err_overflow
pw_nz:  ld      a, (pwb + 1)
        and     080h
        jr      z, pw_pos
        ; negative base: exponent must be integral
        ld      hl, pwe
        call    fp_ld_fac
        call    fp_trunc2
        ld      hl, pwe
        call    fp_ld_arg
        call    fp_cmp
        or      a
        jp      nz, err_func
        ld      hl, pwe
        call    fp_ld_fac
        call    fp_to_i16
        jp      c, err_func
        ld      a, l
        and     1
        ld      (pow_neg), a
        ld      hl, pwb
        call    fp_ld_fac
        call    fp_abs
        ld      de, pwb
        call    fp_save
pw_pos: ld      hl, pwb
        call    fp_ld_fac
        call    fp_log
        ld      hl, pwe
        call    fp_ld_arg
        call    fp_mul
        call    fp_exp
        ld      a, (pow_neg)
        or      a
        ret     z
        jp      fp_neg

; ---- RND ----
fp_rnd:
        ld      hl, rnd_state
        ld      de, fman
        ld      bc, 4
        ldir
        ld      hl, lcg_const
        ld      de, aman
        ld      bc, 4
        ldir
        ld      hl, prod
        ld      b, 8
        xor     a
fr_zl:  ld      (hl), a
        inc     hl
        djnz    fr_zl
        xor     a
        ld      (mb_i), a
fr_il:  xor     a
        ld      (mb_j), a
fr_jl:  ld      a, (mb_i)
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
        jr      nz, fr_jl
        ld      a, (mb_i)
        inc     a
        ld      (mb_i), a
        cp      4
        jr      nz, fr_il
        ; state = prod[4..7] + 12345
        ld      hl, prod + 7
        ld      a, (hl)
        add     a, 039h
        ld      (hl), a
        dec     hl
        ld      a, (hl)
        adc     a, 030h
        ld      (hl), a
        dec     hl
        ld      a, (hl)
        adc     a, 0
        ld      (hl), a
        dec     hl
        ld      a, (hl)
        adc     a, 0
        ld      (hl), a
        ld      hl, prod + 4
        ld      de, rnd_state
        ld      bc, 4
        ldir
        ; FAC = (state >> 1) / 2^31
        ld      hl, rnd_state
        ld      de, fman
        ld      bc, 4
        ldir
        ld      hl, fman
        ld      b, 4
        or      a
fr_sh:  rr      (hl)
        inc     hl
        djnz    fr_sh
        xor     a
        ld      (fman + 4), a
        ld      (fsign), a
        ld      a, 128
        ld      (fexp), a
        jp      pack_fac
fp_randomize:                   ; seed from HL
        ld      a, h
        ld      (rnd_state), a
        ld      a, l
        ld      (rnd_state + 1), a
        ld      a, 09eh
        ld      (rnd_state + 2), a
        ld      a, 037h
        ld      (rnd_state + 3), a
        ret
lcg_const: db 041h, 0c6h, 04eh, 06dh   ; 1103515245

; ---- constants ----
fp_c_zero: db 0, 0, 0, 0, 0
fp_c_one: db 080h, 0, 0, 0, 0
fp_c_half: db 07fh, 0, 0, 0, 0
fp_c_ten: db 083h, 020h, 0, 0, 0
fp_c_two: db 081h, 0, 0, 0, 0
fp_c_4: db 082h, 0, 0, 0, 0
fp_c_pi: db 081h, 049h, 00fh, 0dah, 0a2h
fp_c_pi2: db 080h, 049h, 00fh, 0dah, 0a2h
fp_c_2pi: db 082h, 049h, 00fh, 0dah, 0a2h
fp_c_ln2: db 07fh, 031h, 072h, 017h, 0f8h
fp_c_sqrt2: db 080h, 035h, 004h, 0f3h, 034h
exp_coeffs:                     ; 1/11! .. 1/2!, 1, 1
        db 066h, 057h, 032h, 02bh, 040h
        db 06ah, 013h, 0f2h, 07dh, 0bch
        db 06dh, 038h, 0efh, 01dh, 02bh
        db 070h, 050h, 00dh, 000h, 0d0h
        db 073h, 050h, 00dh, 000h, 0d0h
        db 076h, 036h, 00bh, 060h, 0b6h
        db 079h, 008h, 088h, 088h, 089h
        db 07bh, 02ah, 0aah, 0aah, 0abh
        db 07dh, 02ah, 0aah, 0aah, 0abh
        db 07fh, 000h, 000h, 000h, 000h
        db 080h, 000h, 000h, 000h, 000h
        db 080h, 000h, 000h, 000h, 000h
log_coeffs:                     ; 2/9, 2/7, 2/5, 2/3, 2
        db 07dh, 063h, 08eh, 038h, 0e4h
        db 07eh, 012h, 049h, 024h, 092h
        db 07eh, 04ch, 0cch, 0cch, 0cdh
        db 07fh, 02ah, 0aah, 0aah, 0abh
        db 081h, 000h, 000h, 000h, 000h
sin_coeffs:                     ; -1/11!, 1/9!, -1/7!, 1/5!,
                                ; -1/3!, 1
        db 066h, 0d7h, 032h, 02bh, 040h
        db 06dh, 038h, 0efh, 01dh, 02bh
        db 073h, 0d0h, 00dh, 000h, 0d0h
        db 079h, 008h, 088h, 088h, 089h
        db 07dh, 0aah, 0aah, 0aah, 0abh
        db 080h, 000h, 000h, 000h, 000h
cos_coeffs:                     ; -1/10!, 1/8!, -1/6!, 1/4!,
                                ; -1/2!, 1
        db 06ah, 093h, 0f2h, 07dh, 0bch
        db 070h, 050h, 00dh, 000h, 0d0h
        db 076h, 0b6h, 00bh, 060h, 0b6h
        db 07bh, 02ah, 0aah, 0aah, 0abh
        db 07fh, 080h, 000h, 000h, 000h
        db 080h, 000h, 000h, 000h, 000h
atn_coeffs:                     ; -1/11, 1/9, -1/7, 1/5,
                                ; -1/3, 1
        db 07ch, 0bah, 02eh, 08bh, 0a3h
        db 07ch, 063h, 08eh, 038h, 0e4h
        db 07dh, 092h, 049h, 024h, 092h
        db 07dh, 04ch, 0cch, 0cch, 0cdh
        db 07eh, 0aah, 0aah, 0aah, 0abh
        db 080h, 000h, 000h, 000h, 000h
