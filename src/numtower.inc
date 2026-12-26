; numtower.inc - SCMCORE v2 numeric tower (2026-12-16 spec:
; ourobo-ros/scmcore-v2-impl-spec-20261216.md).
; ---------------------------------------------------------------
; Included by the packaging.  Since B22 (2026-12-26)
; every packaging carries the full build (Single FP5
; core-resident): TSCM splits it into the nt-a/b/c
; overlay modules, TSLOAD includes it in-image, and the
; embedded SCMCORE pages it through .SCMNTA/B/C behind
; the resident .SCMCORE2 dispatcher (tools/mkscmnt).
; NUM_NO_SINGLE / NUM_INT32_ONLY below are retained
; build options only; no current packaging defines
; either.  This file
; defines no type/error constants; the packaging provides:
;   types   T_SYM T_STR T_CLO T_PRIM T_SEG T_BYTE T_WORD
;           T_LONG T_SINGLE T_CHAR T_BIGINT T_BCD T_DOUBLE
;           (values 1..13 in that order)
;   errors  E_TYPE E_ARITY E_READ E_HEAP E_BIG E_DIV0
;   labels  obj_new intern make_string err_throw con_putc
;           con_puts car_hl cdr_hl val_type fix_decode
;           fix_from_int pa_arg1 pa_end need_fix str_alloc
; Contracts assumed (tscore.inc as of 2026-12-16):
;   obj_new:    a = type -> hl = value (base+2), payload
;               value+0..5 zeroed.  Destroys registers.
;   make_string: hl = src, de = len -> hl = string value.
;   str_alloc:  de = len -> hl = arena address.
;   err_throw:  a = error code, never returns.
;   con_putc:   a = char, preserves bc/de/hl.
;   con_puts:   hl = NUL-terminated string.
;   car_hl/cdr_hl: hl = car/cdr (nil -> nil), destroy a only.
;   fix_decode: hl = fixnum -> hl = raw signed int
;               (fixnum range -16384..16383, value = raw*2+1).
;   fix_from_int: hl = raw signed int (in fixnum range)
;               -> hl = fixnum.
;   pa_arg1:    hl = args -> hl = first arg, rest saved;
;               pa_end: throws E_ARITY if rest is non-nil.
;   bool values: #f = 2, #t = 4, nil = 0.  Cons cells are
;   4-byte aligned (bit1 = 0), object values are base+2 with
;   base 8-byte aligned (bit1 = 1), type byte at value-2.
; Payload layouts (spec): Byte +0 byte, Word +0 word,
; Long +0 lo/+2 hi (unsigned 32), Single +0..4 FP5,
; Char +0 word code, BigInt +0 bytes-addr, +2 len,
; +4 sign (0 positive / 1 negative); bytes are little-endian
; magnitude in the string arena.
;
; Entry points:
;   num_parse:   hl = ptr, de = len -> carry set = not a
;                number (symbol), else hl = value.  A token
;                that looks numeric but is malformed throws
;                E_READ; out of range throws E_BIG.
;   num_print:   hl = boxed number/Char -> printed via
;                con_putc/con_puts.  Char prints in write
;                form (#\c, #\space, ...) unless the byte
;                nt_prt_mode is set to 1 (display: bare
;                character) by the packaging before calling;
;                the API carries no mode argument, so this
;                byte is the mode channel.  Default 0.
;   num_arith:   a = op (0+ 1- 2* 3/ 4quotient 5remainder
;                6= 7< 8> 9<= 10>= 11zero? 12abs),
;                hl = args list -> hl = value.  For the
;                comparison ops 6..10 the packaging enters
;                through tscore's cmp_args, which the five
;                comparison primitives CALL: when a boxed
;                argument delegates (cmp_del -> num_del ->
;                num_arith, all jumps), cmp_args' return
;                address is still on the stack above the
;                primitive's own return address.  The
;                cmp_del therefore pops and discards that
;                frame itself before delegating, so the
;                result reaches the primitive's caller
;                instead of falling back into the primitive
;                body, which would recompute from the stale
;                fixnum op_a/op_b cells and discard this
;                result (the 2026-12-16 boxed-comparison
;                bug).  The pop must stay in cmp_del, not in
;                num_arith: behind a paging trampoline
;                (TSCM overlay modules, B22 .SCMNT*) the
;                top frame is the trampoline's return, and
;                popping it in the tower reintroduces the
;                stale-cell answer (B22 xmil check,
;                2026-12-26).  All other ops are entered by
;                direct jump from the primitive.
;   num_pred:    a = which (0byte? 1word? 2long? 3single?
;                4char? 5bigint? 6integer? 7exact?
;                8inexact? 9number?), hl = value -> hl = #t/#f.
;   num_convert: a = which (0->byte 1->word 2->long
;                3->single 4->bigint 5char->integer
;                6integer->char), hl = args list -> hl = value.
;   num_equal:   hl = a, de = b -> carry set iff equal
;                (boxed/fixnum/Char mixtures allowed).
;   num_tostr:   hl = value -> hl = string value.
;   num_isbox:   hl = value -> carry set iff boxed
;                number (incl. BCD/Double) or Char.
;
; Semantics notes / honest limitations:
;   - Normalisation: results shrink to the smallest type:
;     fixnum range -> fixnum, 16384..65535 -> Word,
;     ..2^32-1 -> Long, beyond (and negatives below the
;     fixnum range) -> BigInt.  Byte appears only through
;     ->byte.  Hex literals are at least Word (#x10 is a
;     Word, per spec "range decides Word/Long/BigInt").
;   - BigInt magnitude is capped at 32 bytes (256 bits,
;     about 77 decimal digits); anything larger throws
;     E_BIG.  quotient/remainder are implemented for
;     BigInt too (bit-wise long division).
;   - Single is FP5 (YAHBI/AWK format, not IEEE).  The FP
;     code below is the minimal subset of src/awkfp.inc
;     copied in with every label renamed to the nt_ prefix
;     (awkfp's labels fac/fp_add/... would otherwise be
;     unprefixed in the including image; no collision with
;     tscm/tscore was found, but the prefix keeps the
;     module build safe).  Dropped from awkfp: fp_xchg,
;     fp_ldarg_store, fp_fint, fp_trunc (wrapper),
;     fp_load, fp_pow10, fp_save2.
;   - With NUM_NO_SINGLE defined the FP part is omitted
;     and every Single operation throws E_BIG (including
;     printing / integer? / equal? on a Single value,
;     should one somehow exist in that build).
;   - BCD/Double are type reservations: number? is #t,
;     inexact? is #t for Double only, they print as
;     #<bcd> / #<double>, and any arithmetic, comparison,
;     conversion or equal? on them throws E_BIG.
;   - Char is not a number: arithmetic/comparison on Char
;     throws E_TYPE; equal? compares Char codes.
;   - ->byte/->word/->long/->bigint/integer->char from a
;     Single truncate toward zero.  Out-of-range integer
;     conversions throw E_BIG.
;   - Integer -> Single conversion truncates the mantissa
;     (no rounding); BigInt x Single therefore loses
;     precision, as the spec notes.
;   - Reader grammar: [-]digits, [-]digits[.digits][eE..],
;     [-].digits[eE..], [-]digits eE.., #x hexdigits,
;     #\c / #\space / #\newline / #\tab / #\return /
;     #\uXXXX (extension for codes above 255; the printer
;     emits it).  A leading '+' is not part of a number
;     (spec grammar is [-]...), so +1 reads as a symbol.
;     Single literals longer than 95 characters, or with
;     decimal magnitude outside about 1e-39..3.4e38,
;     throw E_BIG.
;   - With NUM_INT32_ONLY defined (no current packaging;
;     the pre-B22 SCMCORE2 module used it) a
;     separate 32-bit-only implementation below replaces
;     the whole body: Byte/Word/Long/Char only, foreign
;     types recognised/predicated/printed (#<number>)
;     but creation/literals/arithmetic/comparison/
;     conversion throw E_BIG, as does overflow past
;     Long or below the fixnum range.  Its size-driven
;     deviations are listed at its head.  If both
;     NUM_INT32_ONLY and NUM_NO_SINGLE are defined, the
;     int32 build wins.
;   - All nt_* work areas are ds in this file.  Nothing
;     here is reentrant (same convention as tscore).
; ---------------------------------------------------------------

        IF DEFINED NUM_INT32_ONLY

; ---- NUM_INT32_ONLY build ----
; Byte/Word/Long/Char only (the pre-B22 SCMCORE2
; module build; no current packaging defines
; NUM_INT32_ONLY).  BigInt/
; Single/BCD/Double are recognised (type predicates,
; number?/exact?/inexact?, integer? for BigInt) and
; print as #<number>, but creating them, literals,
; arithmetic, comparison, and conversion involving
; them throw E_BIG (equal? against a foreign type
; answers #f, integer? on a Single answers #f).
; Overflow
; past Long, negative results below the fixnum range,
; and fold intermediates past 32 bits throw E_BIG.
; Deviations from the full build, for size: no #\uXXXX
; or #\space-style Char names (Char codes above 255 and
; control codes print as #<char> in write form, and
; #\space etc. throw E_READ); foreign types all print
; as #<number>; a leading-dot token (.5) reads as a
; symbol and #X... is not a hex literal (hex digit
; case-folding via or 20h also reads control codes
; 01h-06h/10h-19h as hex digits); display of
; Char code 0 prints nothing;
; malformed Single literals may throw E_BIG instead of
; E_READ; arithmetic error precedence differs (no
; pre-scan: arity/type/foreign checks happen in
; argument order, a one-argument comparison is #t
; without validating the argument, and an improper
; argument list is not diagnosed).
; Values in flight: HL = magnitude lo, DE = magnitude
; hi, (nt_sign) = sign; second operand in nt_b with
; (nt_sign_b).

; ---- throws (db 1 = ld bc,nn skips the next ld) ----
nt_throw_type:
        ld      a, E_TYPE
        db      1
nt_throw_arity:
        ld      a, E_ARITY
        db      1
nt_throw_read:
        ld      a, E_READ
        db      1
nt_throw_big:
        ld      a, E_BIG
        db      1
nt_throw_div0:
        ld      a, E_DIV0
        jp      err_throw

; ---- classification ----
; nt_class: hl = value -> a = 0 nil, 1 fixnum, 2 bool,
; 3 cons, else the object type byte.  Preserves hl.
nt_class:
        ld      a, h
        or      l
        ret     z
        bit     0, l
        ld      a, 1
        ret     nz
        ld      a, h
        or      a
        jr      nz, nt_cl_notb
        ld      a, l
        cp      6
        jr      c, nt_cl_bool           ; 2 = #f, 4 = #t
nt_cl_notb:
        bit     1, l
        ld      a, 3
        ret     z
        push    hl
        dec     hl
        dec     hl
        ld      a, (hl)
        pop     hl
        ret
nt_cl_bool:
        ld      a, 2
        ret

; num_isbox: hl = value -> carry iff boxed number/Char.
num_isbox:
        call    nt_class
        cp      T_BYTE
        jr      c, nt_no_carry
        cp      T_DOUBLE + 1
        jr      nc, nt_no_carry
        scf
        ret
nt_no_carry:
        or      a
        ret



; ---- small helpers ----
nt_zero:                                ; hl = ptr, b = len
        xor     a
nt_zb_l:
        ld      (hl), a
        inc     hl
        djnz    nt_zb_l
        ret
nt_shl:                                 ; hl = ptr, b = len,
nt_sl_l:                                ; carry-in, carry-out
        rl      (hl)
        inc     hl
        djnz    nt_sl_l
        ret
nt_store_b:
        ld      (nt_b), hl
        ld      (nt_b + 2), de
        ret
; nt_add_mem32: HLDE += (ix), carry out.
nt_add_mem32:
        ld      c, (ix + 0)
        ld      b, (ix + 1)
        add     hl, bc
        ld      c, (ix + 2)
        ld      b, (ix + 3)
        ex      de, hl
        adc     hl, bc
        ex      de, hl
        ret
; nt_sub_mem32: HLDE -= (ix), borrow out.
nt_sub_mem32:
        ld      c, (ix + 0)
        ld      b, (ix + 1)
        or      a
        sbc     hl, bc
        ld      c, (ix + 2)
        ld      b, (ix + 3)
        ex      de, hl
        sbc     hl, bc
        ex      de, hl
        ret

; ---- load value: hl = value -> HLDE magnitude ----
; Foreign types throw E_BIG, Char/other E_TYPE.
nt_load_a:
        ld      ix, nt_sign
        jr      nt_load
nt_load_b:
        ld      ix, nt_sign_b
nt_load:
        ld      (nt_p_left), hl
        call    nt_class
        cp      1
        jr      z, nt_ld_fix
        ld      de, 0
        ld      (ix + 0), 0
        cp      T_BYTE
        jr      z, nt_ld_byte
        cp      T_WORD
        jr      z, nt_ld_word
        cp      T_LONG
        jr      z, nt_ld_long
        cp      T_SINGLE
        jp      z, nt_throw_big
        cp      T_BIGINT
        jp      c, nt_throw_type
        cp      T_DOUBLE + 1
        jp      c, nt_throw_big
        jp      nt_throw_type
nt_ld_byte:
        ld      hl, (nt_p_left)
        ld      l, (hl)
        ld      h, 0
        ret
nt_ld_word:
        ld      hl, (nt_p_left)
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ex      de, hl
        ld      de, 0
        ret
nt_ld_long:
        ld      hl, (nt_p_left)
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        inc     hl
        push    de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        pop     hl
        ret
nt_ld_fix:
        ld      hl, (nt_p_left)
        call    fix_decode
        ld      de, 0
        bit     7, h
        jr      z, nt_ld_pos
        ld      a, 1
        ld      (ix + 0), a
        jr      nt_neg_hl
nt_ld_pos:
        xor     a
        ld      (ix + 0), a
        ret

; ---- construction ----
; nt_mk: a = type, HLDE = payload -> hl = object value.
; All 4 payload bytes are stored; bytes past the type's
; own payload are unused by every reader here.
nt_mk:
        push    hl
        push    de
        call    obj_new
        pop     de
        pop     bc
        push    hl
        ld      (hl), c
        inc     hl
        ld      (hl), b
        inc     hl
        ld      (hl), e
        inc     hl
        ld      (hl), d
        pop     hl
        ret
; nt_mk_char: hl = code -> hl = Char value.
nt_mk_char:
        ld      de, 0
        ld      a, T_CHAR
        jr      nt_mk

; nt_norm: HLDE + (nt_sign) -> hl = normalised value;
; overflow (past Long / negative below fixnum) is E_BIG.
nt_norm:
        ld      a, h
        or      l
        or      d
        or      e
        jr      z, nt_norm_zero
        ld      a, (nt_sign)
        or      a
        jr      nz, nt_norm_neg
        ld      a, d
        or      e
        jr      nz, nt_norm_long
        ld      a, h
        cp      040h
        jp      c, fix_from_int
        ld      a, T_WORD
        jp      nt_mk
nt_norm_long:
        ld      a, T_LONG
        jp      nt_mk
nt_norm_zero:
        ld      hl, 0
        jp      fix_from_int
nt_norm_neg:
        ld      a, d
        or      e
        jp      nz, nt_throw_big
        ld      a, h
        cp      041h
        jp      nc, nt_throw_big
        cp      040h
        jr      nz, nt_norm_negfix
        ld      a, l
        or      a
        jp      nz, nt_throw_big
nt_norm_negfix:
        call    nt_neg_hl
        jp      fix_from_int
; nt_neg_hl: hl = -hl.
nt_neg_hl:
        ld      a, l
        cpl
        ld      l, a
        ld      a, h
        cpl
        ld      h, a
        inc     hl
        ret

; ---- compare / add / multiply / divmod ----
; nt_cmp_mag: HLDE vs nt_b magnitude -> carry iff
; HLDE < nt_b, z iff equal.  Destroys HLDE.
nt_cmp_mag:
        ld      bc, (nt_b + 2)
        ex      de, hl
        or      a
        sbc     hl, bc
        ret     nz
        ld      bc, (nt_b)
        ex      de, hl
        or      a
        sbc     hl, bc
        ret
; nt_cmp: signed HLDE/(nt_sign) vs nt_b/(nt_sign_b)
; -> a = -1/0/+1.  Destroys HLDE.
nt_cmp:
        ld      a, (nt_sign)
        ld      b, a
        ld      a, (nt_sign_b)
        cp      b
        jr      z, nt_ca_same
nt_ca_sign:
        ld      a, (nt_sign)
        or      a
        ld      a, 1
        ret     z
        ld      a, -1
        ret
nt_ca_same:
        call    nt_cmp_mag
        jr      z, nt_ca_zero
        jr      nc, nt_ca_sign
nt_ca_less:
        ld      a, (nt_sign)
        xor     1
        ld      (nt_sign), a
        jr      nt_ca_sign
nt_ca_zero:
        xor     a
        ret

; nt_add: HLDE/(nt_sign) += nt_b/(nt_sign_b).
; Carry past 32 bits is E_BIG.
nt_add:
        ld      a, (nt_sign)
        ld      b, a
        ld      a, (nt_sign_b)
        cp      b
        jr      nz, nt_aa_diff
        ld      ix, nt_b
        call    nt_add_mem32
        jp      c, nt_throw_big
        ret
nt_aa_diff:
        ld      ix, nt_b
        call    nt_sub_mem32
        ret     nc                      ; A magnitude >= B
        xor     a                       ; negate: B - A
        sub     l
        ld      l, a
        ld      a, 0
        sbc     a, h
        ld      h, a
        ld      a, 0
        sbc     a, e
        ld      e, a
        ld      a, 0
        sbc     a, d
        ld      d, a
        ld      a, (nt_sign_b)
        ld      (nt_sign), a
        ret

; nt_mul: HLDE/(nt_sign) *= nt_b/(nt_sign_b).
; Product past 32 bits is E_BIG.
nt_mul:
        ld      a, (nt_sign)
        ld      b, a
        ld      a, (nt_sign_b)
        xor     b
        ld      (nt_sign), a
        ld      (nt_m), hl
        ld      (nt_m + 2), de
        ld      hl, nt_m + 4            ; zero nt_m hi and
        ld      b, 12                   ; nt_t product
        call    nt_zero
        ld      c, 32
nt_mu_l:
        ld      hl, nt_b + 3
        ld      b, 4
        or      a
nt_mu_sr:
        rr      (hl)
        dec     hl
        djnz    nt_mu_sr
        jr      nc, nt_mu_sh
        ld      hl, nt_m
        ld      de, nt_t
        ld      b, 8
        or      a
nt_mu_ap:
        ld      a, (de)
        adc     a, (hl)
        ld      (de), a
        inc     hl
        inc     de
        djnz    nt_mu_ap
nt_mu_sh:
        ld      hl, nt_m
        ld      b, 8
        or      a
        call    nt_shl
        dec     c
        jr      nz, nt_mu_l
        ld      hl, nt_t + 4
        ld      b, 4
        xor     a
nt_mu_hi:
        or      (hl)
        inc     hl
        djnz    nt_mu_hi
        jp      nz, nt_throw_big
        ld      hl, (nt_t)
        ld      de, (nt_t + 2)
        ret

; nt_divmod: HLDE/(nt_sign) / nt_b/(nt_sign_b) ->
; quotient HLDE/(nt_sign), remainder nt_m/(nt_tmp).
; Truncating; remainder takes the dividend sign.
nt_divmod:
        push    hl
        ld      hl, nt_b
        ld      b, 4
        xor     a
nt_dm_bz:
        or      (hl)
        inc     hl
        djnz    nt_dm_bz
        pop     hl
        jp      z, nt_throw_div0
        ld      (nt_a), hl              ; dividend in nt_a
        ld      (nt_a + 2), de
        ld      hl, nt_t + 4
        ld      b, 4
        call    nt_zero                 ; quotient (nt_t+4)
        xor     a
        ld      (nt_strbuf), a
        ld      hl, 0
        ld      de, 0                   ; remainder regs
        ld      a, 32
        ld      (nt_tmp), a
nt_dm_l:
        add     hl, hl                  ; remainder <<= 1
        rl      e
        rl      d
        ld      a, (nt_strbuf)
        rla
        ld      (nt_strbuf), a
        push    hl
        push    de
        ld      hl, nt_t + 4            ; quotient+dividend
        ld      b, 8                    ; shift together
        or      a                        ; (nt_a follows nt_t)
        call    nt_shl                  ; dividend bit out
        pop     de
        pop     hl
        jr      nc, nt_dm_cmp
        set     0, l
nt_dm_cmp:
        ld      a, (nt_strbuf)
        or      a
        jr      nz, nt_dm_sub            ; remainder >= 2^32
        push    hl
        push    de
        call    nt_cmp_mag
        pop     de
        pop     hl
        jr      c, nt_dm_next           ; remainder < divisor
nt_dm_sub:
        xor     a
        ld      (nt_strbuf), a
        ld      ix, nt_b
        call    nt_sub_mem32
        ld      a, (nt_t + 4)
        inc     a                       ; quotient bit (was 0)
        ld      (nt_t + 4), a
nt_dm_next:
        ld      a, (nt_tmp)
        dec     a
        ld      (nt_tmp), a
        jr      nz, nt_dm_l
        ld      (nt_m), hl              ; remainder out
        ld      (nt_m + 2), de
        ld      a, (nt_sign)
        ld      (nt_tmp), a             ; remainder sign
        ld      b, a
        ld      a, (nt_sign_b)
        xor     b
        ld      (nt_sign), a            ; quotient sign
        ld      hl, (nt_t + 4)
        ld      de, (nt_t + 6)
        ret

; ---- formatting ----
nt_str_number:
        db      "#<number>", 0
nt_str_char:
        db      "#<char>", 0

; nt_fmt_int: HLDE/(nt_sign) -> hl = decimal text.
; Repeated divmod by 10 (quotient regs, remainder nt_m).
nt_fmt_int:
        push    hl
        push    de
        ld      a, (nt_sign)
        ld      (nt_which), a
        ld      hl, nt_strbuf + 12
        ld      (hl), 0
        ld      (nt_fmt_ptr), hl
        ld      hl, 10
        ld      (nt_b), hl
        ld      hl, 0
        ld      (nt_b + 2), hl
        xor     a
        ld      (nt_sign_b), a
        pop     de
        pop     hl
nt_fi_loop:
        call    nt_divmod
        push    hl
        push    de
        ld      a, (nt_m)
        add     a, '0'
        call    nt_fi_putc
        pop     de
        pop     hl
        ld      a, h
        or      l
        or      d
        or      e
        jr      nz, nt_fi_loop
        ld      a, (nt_which)
        or      a
        jr      z, nt_fi_done
        ld      a, '-'
        call    nt_fi_putc
nt_fi_done:
        ld      hl, (nt_fmt_ptr)
        ld      de, nt_strbuf + 12
        ex      de, hl
        or      a
        sbc     hl, de
        ex      de, hl
        ret
nt_fi_putc:
        ld      hl, (nt_fmt_ptr)
        dec     hl
        ld      (hl), a
        ld      (nt_fmt_ptr), hl
        ret

nt_str_hash_bs:
        db      '#', 05ch, 0
; nt_print_char: hl = Char value -> printed.
; nt_prt_mode 1 = display (bare char), 0 = write form.
nt_print_char:
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      a, (nt_prt_mode)
        or      a
        jr      nz, nt_pch_disp
        ld      a, d
        or      a
        jr      nz, nt_pch_anon
        ld      a, e
        cp      32
        jr      c, nt_pch_anon
        cp      127
        jr      z, nt_pch_anon
        ld      (nt_tmp), a
        ld      hl, nt_str_hash_bs
        call    con_puts
        ld      a, (nt_tmp)
        jp      con_putc
nt_pch_anon:
        ld      hl, nt_str_char
        jp      con_puts
nt_pch_disp:
        ld      a, d
        or      a
        ld      a, '?'
        jp      nz, con_putc
        ld      a, e
        jp      con_putc

; num_print: hl = boxed number/Char -> printed.
num_print:
        ld      (nt_p_left), hl
        call    nt_class
        cp      T_CHAR
        jr      nz, nt_pr_num
        ld      hl, (nt_p_left)
        jp      nt_print_char
nt_pr_num:
        cp      T_SINGLE
        jr      c, nt_pr_int
        ld      hl, nt_str_number
        jp      con_puts
nt_pr_int:
        ld      hl, (nt_p_left)
        call    nt_load_a
        call    nt_fmt_int
        jp      con_puts

num_tostr:
        call    nt_load_a
        call    nt_fmt_int
        jp      make_string

; ---- predicates ----
; num_pred: a = which, hl = value -> hl = #t/#f.
; Mask table indexed by class (0..13), bit = which:
; 0byte? 1word? 2long? 3single? 4char? 5bigint?
; 6integer? 7exact? 8inexact? 9number?
nt_pred_masks:
        dw      0, 704, 0, 0, 0, 0, 705, 706
        dw      708, 776, 16, 736, 512, 768
num_pred:
        cp      10
        jp      nc, nt_throw_type
        ld      b, a                    ; nt_class keeps bc
        call    nt_class
        add     a, a
        ld      e, a
        ld      d, 0
        ld      hl, nt_pred_masks
        add     hl, de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        inc     b
nt_pd_shift:
        dec     b
        jr      z, nt_pd_test
        srl     d
        rr      e
        jr      nt_pd_shift
nt_pd_test:
        ld      a, e
        and     1
        jr      nz, nt_ret_true
        jr      nt_ret_false
nt_ret_true:
        ld      hl, 4
        ret
nt_ret_false:
        ld      hl, 2
        ret

; ---- conversions ----
; num_convert: a = which, hl = args -> hl = value.
num_convert:
        ld      (nt_which), a
        call    pa_arg1
        ld      (nt_p_left), hl
        call    pa_end
        ld      a, (nt_which)
        cp      5
        jr      z, nt_cv_char_int
        cp      7
        jp      nc, nt_throw_type
        ld      hl, (nt_p_left)
        call    nt_load_a
        ld      a, (nt_which)
        cp      3
        jr      c, nt_cv_sign
        cp      6
        jp      nz, nt_throw_big         ; ->single/->bigint
nt_cv_sign:
        ld      a, (nt_sign)
        or      a
        jp      nz, nt_throw_big
        ld      a, (nt_which)
        cp      2
        jr      z, nt_cv_mk
        ld      a, d
        or      e
        jp      nz, nt_throw_big
        ld      a, (nt_which)
        cp      6
        jp      z, nt_mk_char
        cp      1
        jr      z, nt_cv_mk
        ld      a, h
        or      a
        jp      nz, nt_throw_big
nt_cv_mk:
        ld      a, (nt_which)
        add     a, T_BYTE
        jp      nt_mk
nt_cv_char_int:
        ld      hl, (nt_p_left)
        call    nt_class
        cp      T_CHAR
        jp      nz, nt_throw_type
        ld      hl, (nt_p_left)
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ex      de, hl
        ld      de, 0
        xor     a
        ld      (nt_sign), a
        jp      nt_norm

; ; Equal categories by class: 0 other, 1 int, 2 foreign,
; 3 char.
nt_eq_cats:
        db      0, 1, 0, 0, 0, 0, 1, 1, 1, 2, 3, 2, 2, 2
nt_eq_cat:
        ld      e, a
        ld      d, 0
        ld      hl, nt_eq_cats
        add     hl, de
        ld      a, (hl)
        ret

; ---- equal? ----
; num_equal: hl = a, de = b -> carry iff equal.
; Foreign types throw E_BIG (except against Char: #f).
num_equal:
        ld      (nt_fmt_ptr), hl
        ld      (nt_p_ptr), de
        call    nt_class
        call    nt_eq_cat
        ld      (nt_op), a
        ld      hl, (nt_p_ptr)
        call    nt_class
        call    nt_eq_cat
        ld      (nt_which), a           ; category of b
        ld      a, (nt_op)
        ld      b, a
        ld      a, (nt_which)
        cp      b
        jr      nz, nt_eq_no
        cp      3
        jr      z, nt_eq_char
        cp      1
        jr      nz, nt_eq_no
        ld      hl, (nt_p_ptr)
        call    nt_load_b
        call    nt_store_b
        ld      hl, (nt_fmt_ptr)
        call    nt_load_a
        call    nt_cmp
        or      a
        jr      z, nt_eq_yes
        jr      nt_eq_no
nt_eq_char:
        ld      hl, (nt_fmt_ptr)
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      hl, (nt_p_ptr)
        ld      a, (hl)
        cp      e
        jr      nz, nt_eq_no
        inc     hl
        ld      a, (hl)
        cp      d
        jr      nz, nt_eq_no
nt_eq_yes:
        scf
        ret
nt_eq_no:
        or      a
        ret

; ---- arithmetic ----
; nt_next: hl = next arg (E_ARITY if none);
; (nt_p_ptr) advances.
nt_next:
        ld      hl, (nt_p_ptr)
        ld      a, h
        or      l
        jp      z, nt_throw_arity
        push    hl
        call    cdr_hl
        ld      (nt_p_ptr), hl
        pop     hl
        jp      car_hl
; nt_next_b: next arg loaded into nt_b/(nt_sign_b).
nt_next_b:
        push    hl
        push    de
        call    nt_next
        call    nt_load_b
        call    nt_store_b
        pop     de
        pop     hl
        ret
; nt_end_args: E_ARITY if arguments remain.
nt_end_args:
        call    nt_iter_nil
        ret     z
        jp      nt_throw_arity
; nt_iter_nil: z iff (nt_p_ptr) = nil.  Preserves HLDE.
nt_iter_nil:
        ld      a, (nt_p_ptr)
        ld      b, a
        ld      a, (nt_p_ptr + 1)
        or      b
        ret

; num_arith: a = op, hl = args -> hl = value.
num_arith:
        ld      (nt_op), a
        ld      (nt_p_ptr), hl
        cp      13
        jp      nc, nt_throw_type
        cp      11
        jp      nc, nt_ar_zero_abs
        cp      6
        jp      nc, nt_ar_cmp
        cp      4
        jr      nc, nt_ar_qr
        cp      3
        jr      z, nt_ar_div
        jr      nt_ar_fold
nt_ar_div:                              ; / is Single division
        call    nt_next
        jp      nt_throw_big
nt_ar_qr:
        call    nt_next
        call    nt_load_a
        call    nt_next_b
        call    nt_end_args
        call    nt_divmod
        ld      a, (nt_op)
        cp      5
        jp      nz, nt_norm
        ld      hl, (nt_m)
        ld      de, (nt_m + 2)
        ld      a, (nt_tmp)
        ld      (nt_sign), a
        jp      nt_norm

; + - * fold and comparisons 6..10 share the loop;
; accumulator/prev HLDE/(nt_sign), next arg in nt_b.
; Accept masks over cmp result -1/0/+1 (bits 0/1/2).
nt_cmp_masks:
        db      2, 1, 4, 3, 6           ; = < > <= >=
nt_ar_fold:
        ld      a, (nt_op)
        cp      1
        jr      z, nt_ar_sub_init
        cp      2
        ld      hl, 1
        jr      z, nt_ar_init
        ld      hl, 0
nt_ar_init:
        ld      de, 0
        xor     a
        ld      (nt_sign), a
        jr      nt_ar_loop
nt_ar_sub_init:
        call    nt_next
        call    nt_load_a
        call    nt_iter_nil
        jr      nz, nt_ar_next
        ld      a, (nt_sign)            ; unary -
        xor     1
        ld      (nt_sign), a
        jp      nt_norm
nt_ar_cmp:
        call    nt_iter_nil             ; cmp_args frame is
                                        ; discarded by
                                        ; cmp_del itself
        jp      z, nt_ret_true
        call    nt_next
        call    nt_load_a
nt_ar_loop:
        call    nt_iter_nil
        jr      nz, nt_ar_next
        ld      a, (nt_op)
        cp      6
        jp      nc, nt_ret_true
        jp      nt_norm
nt_ar_next:
        call    nt_next_b
        ld      a, (nt_op)
        cp      6
        jr      nc, nt_ar_cmp_body
        cp      1
        jr      nz, nt_ar_fold_op
        ld      a, (nt_sign_b)          ; - : flip B sign
        xor     1
        ld      (nt_sign_b), a
nt_ar_fold_op:
        ld      a, (nt_op)
        cp      2
        jr      z, nt_ar_fold_mul
        call    nt_add
        jr      nt_ar_loop
nt_ar_fold_mul:
        call    nt_mul
        jr      nt_ar_loop
nt_ar_cmp_body:
        call    nt_cmp
        inc     a                       ; 0/1/2
        ld      b, a
        ld      a, (nt_op)
        ld      e, a
        ld      d, 0
        ld      hl, nt_cmp_masks - 6
        add     hl, de
        ld      a, (hl)
        inc     b
nt_ar_cmp_shift:
        dec     b
        jr      z, nt_ar_cmp_test
        rrca
        jr      nt_ar_cmp_shift
nt_ar_cmp_test:
        and     1
        jp      z, nt_ret_false
        ld      hl, (nt_b)              ; prev = cur
        ld      de, (nt_b + 2)
        ld      a, (nt_sign_b)
        ld      (nt_sign), a
        jr      nt_ar_loop

nt_ar_zero_abs:
        call    nt_next
        call    nt_end_args
        call    nt_load_a
        ld      a, (nt_op)
        cp      12
        jr      z, nt_ar_abs
        ld      a, h
        or      l
        or      d
        or      e
        jp      z, nt_ret_true
        jp      nt_ret_false
nt_ar_abs:
        xor     a
        ld      (nt_sign), a
        jp      nt_norm

; ---- reader ----
; nt_p_peek: a = byte at (nt_p_ptr), carry at end.
; Preserves bc/de/hl.
nt_p_peek:
        push    hl
        push    de
        ld      hl, (nt_p_left)
        ld      a, h
        or      l
        jr      z, nt_pp_end
        ld      hl, (nt_p_ptr)
        ld      a, (hl)
        pop     de
        pop     hl
        or      a
        ret
nt_pp_end:
        pop     de
        pop     hl
        scf
        ret
nt_p_adv:                               ; preserves bc/de/hl
        push    hl
        push    de
        ld      hl, (nt_p_ptr)
        inc     hl
        ld      (nt_p_ptr), hl
        ld      hl, (nt_p_left)
        dec     hl
        ld      (nt_p_left), hl
        pop     de
        pop     hl
        ret

; num_parse: hl = ptr, de = len -> carry = not a number,
; else hl = value.  Single/BigInt literals throw E_BIG.
num_parse:
        ld      (nt_p_ptr), hl
        ld      (nt_p_left), de
        ld      a, d
        or      e
        jr      z, nt_p_no
        ld      a, (hl)
        cp      '#'
        jp      z, nt_p_hash
        xor     a
        ld      (nt_sign), a
        ld      hl, 0
        ld      de, 0
        call    nt_p_peek
        cp      '-'
        jr      nz, nt_p_look
        ld      a, 1
        ld      (nt_sign), a
        call    nt_p_adv
nt_p_look:
        call    nt_p_peek
        jr      c, nt_p_no
        cp      '0'
        jr      c, nt_p_no
        cp      '9' + 1
        jr      nc, nt_p_no
        ld      a, 10
        ld      (nt_which), a
        jp      nt_p_acc_l
nt_p_no:
        scf
        ret

; Accumulate HLDE in base (nt_which) 10/16; E_BIG past
; Long magnitude.  A '.'/'e' tail in decimal is a Single
; literal: E_BIG without validating the rest.
nt_p_acc_l:
        call    nt_p_peek
        jr      c, nt_p_acc_done
        ld      (nt_tmp), a
        ld      a, (nt_which)
        cp      16
        ld      a, (nt_tmp)
        jr      z, nt_p_hex_digit
        cp      '0'
        jr      c, nt_p_int_tail
        cp      '9' + 1
        jr      nc, nt_p_int_tail
        sub     '0'
        jr      nt_p_got
nt_p_hex_digit:
        or      20h                     ; fold A-F to a-f
        cp      '0'
        jp      c, nt_throw_read
        cp      '9' + 1
        jr      c, nt_p_digit
        cp      'a'
        jp      c, nt_throw_read
        cp      'f' + 1
        jp      nc, nt_throw_read
        sub     'a' - 10
        jr      nt_p_got
nt_p_digit:
        sub     '0'
nt_p_got:
        ld      (nt_tmp), a
        ld      a, (nt_which)
        ld      (nt_b), a
        xor     a
        ld      (nt_b + 1), a
        ld      (nt_b + 2), a
        ld      (nt_b + 3), a
        ld      (nt_sign_b), a
        call    nt_mul
        ld      a, (nt_tmp)
        ld      c, a
        ld      b, 0
        add     hl, bc
        jr      nc, nt_p_next
        inc     de
        ld      a, d
        or      e
        jp      z, nt_throw_big
nt_p_next:
        call    nt_p_adv
        jr      nt_p_acc_l
nt_p_int_tail:
        cp      '.'
        jp      z, nt_throw_big
        cp      'e'
        jp      z, nt_throw_big
        cp      'E'
        jp      z, nt_throw_big
        jp      nt_throw_read
nt_p_acc_done:
        ld      a, (nt_which)
        cp      16
        jr      z, nt_ph_done
        call    nt_norm
        or      a
        ret
nt_ph_done:
        ld      a, d
        or      e
        ld      a, T_WORD
        jr      z, nt_ph_mk
        ld      a, T_LONG
nt_ph_mk:
        call    nt_mk
        or      a
        ret

; #x... and #\... forms.
nt_p_hash:
        ld      b, 2
        call    nt_p_len_lt
        jp      c, nt_p_no
        ld      hl, (nt_p_ptr)
        inc     hl
        ld      a, (hl)
        cp      'x'
        jr      z, nt_p_hex
        cp      05ch
        jp      z, nt_p_char
        jp      nt_p_no
nt_p_hex:
        ld      b, 3
        call    nt_p_len_lt
        jp      c, nt_throw_read
        call    nt_p_adv
        call    nt_p_adv
        xor     a
        ld      (nt_sign), a
        ld      a, 16
        ld      (nt_which), a
        ld      hl, 0
        ld      de, 0
        jp      nt_p_acc_l

; nt_p_len_lt: carry iff token length < b.
nt_p_len_lt:
        ld      hl, (nt_p_left)
        ld      a, h
        or      a
        ret     nz
        ld      a, l
        cp      b
        ret
nt_p_char:
        ld      hl, (nt_p_left)
        ld      a, h
        or      a
        jr      nz, nt_pc_bad
        ld      a, l
        cp      3
        jr      nz, nt_pc_bad
        ld      hl, (nt_p_ptr)
        inc     hl
        inc     hl
        ld      l, (hl)
        ld      h, 0
        call    nt_mk_char
        or      a
        ret
nt_pc_bad:
        jp      nt_throw_read

; ---- work areas ----
nt_prt_mode:    db      0
nt_sign:        ds      1
nt_sign_b:      ds      1
nt_b:           ds      4
nt_m:           ds      8
nt_t:           ds      8
nt_a:           ds      4
nt_strbuf:      ds      13
nt_fmt_ptr:     ds      2
nt_p_ptr:       ds      2
nt_p_left:      ds      2
nt_op:          ds      1
nt_which:       ds      1
nt_tmp:         ds      1

        ELSE

NT_MAX          equ     32              ; BigInt magnitude cap (bytes)
NT_BUFSZ        equ     36              ; sign,len,34 magnitude bytes

; ---- throws ----
nt_throw_type:
        ld      a, E_TYPE
        jp      err_throw
nt_throw_arity:
        ld      a, E_ARITY
        jp      err_throw
nt_throw_read:
        ld      a, E_READ
        jp      err_throw
nt_throw_big:
        ld      a, E_BIG
        jp      err_throw
nt_throw_div0:
        ld      a, E_DIV0
        jp      err_throw
nt_err_div0:                            ; FP5 divide-by-zero hook
        jp      nt_throw_div0

; ---- classification ----
; nt_class: hl = value -> a = 0 nil, 1 fixnum, 2 bool,
; 3 cons, else the object type byte (T_*).  Preserves hl.
nt_class:
        ld      a, h
        or      l
        ret     z                       ; nil, a = 0
        bit     0, l
        ld      a, 1
        ret     nz                      ; fixnum
        ld      a, h
        or      a
        jr      nz, nt_cl_notb
        ld      a, l
        cp      2
        jr      z, nt_cl_bool
        cp      4
        jr      z, nt_cl_bool
nt_cl_notb:
        bit     1, l
        ld      a, 3
        ret     z                       ; cons
        push    hl
        dec     hl
        dec     hl
        ld      a, (hl)                 ; type byte at value-2
        pop     hl
        ret
nt_cl_bool:
        ld      a, 2
        ret

; num_isbox: hl = value -> carry iff boxed number/Char.
num_isbox:
        call    nt_class
        cp      T_BYTE
        jr      c, nt_ib_no
        cp      T_DOUBLE + 1
        jr      nc, nt_ib_no
        scf
        ret
nt_ib_no:
        or      a
        ret

; ---- signed-magnitude buffers ----
; Layout: +0 sign (0/1), +1 len, +2.. magnitude LE.
; Invariant: bytes at/after len are zero; zero is len 0,
; sign 0.  nt_trim restores the invariant.

; nt_zero_buf: ix = buf -> zero value, all bytes cleared.
nt_zero_buf:
        push    ix
        pop     hl
        ld      b, NT_BUFSZ
        xor     a
nt_zb_l:
        ld      (hl), a
        inc     hl
        djnz    nt_zb_l
        ret

; nt_trim: ix = buf -> drop leading zero bytes, fix sign
; of zero, zero the tail beyond len.
nt_trim:
        ld      a, (ix + 1)
        or      a
        jr      z, nt_tr_zero
        push    ix
        pop     hl
        ld      e, a
        ld      d, 0
        add     hl, de
        inc     hl                      ; hl = top byte
nt_tr_l:
        ld      a, (hl)
        or      a
        jr      nz, nt_tr_tail
        dec     (ix + 1)
        jr      z, nt_tr_zero
        dec     hl
        jr      nt_tr_l
nt_tr_zero:
        xor     a
        ld      (ix + 0), a
        ld      (ix + 1), a
nt_tr_tail:
        ld      a, (ix + 1)
        cp      34
        ret     nc
        push    ix
        pop     hl
        ld      e, a
        ld      d, 0
        add     hl, de
        inc     hl
        inc     hl                      ; hl = first tail byte
        ld      a, 34
        sub     (ix + 1)
        ld      b, a
        xor     a
nt_tr_tl:
        ld      (hl), a
        inc     hl
        djnz    nt_tr_tl
        ret

; nt_copy: hl = src buf, de = dst buf (36 bytes).
nt_copy:
        ld      bc, NT_BUFSZ
        ldir
        ret
nt_t_to_a:
        ld      hl, nt_t
        ld      de, nt_a
        jr      nt_copy
nt_a_to_t:
        ld      hl, nt_a
        ld      de, nt_t
        jr      nt_copy
nt_r_to_a:
        ld      hl, nt_r
        ld      de, nt_a
        jr      nt_copy

; nt_load_a / nt_load_b: hl = integer value -> nt_a / nt_b.
; nt_load: hl = value, ix = buf.  Throws E_TYPE for
; Char/Single/non-numbers, E_BIG for BCD/Double and for
; BigInt magnitudes over NT_MAX.
nt_load_a:
        ld      ix, nt_a
        jr      nt_load
nt_load_b:
        ld      ix, nt_b
nt_load:
        ld      (nt_ld_val), hl
        call    nt_zero_buf
        ld      hl, (nt_ld_val)
        call    nt_class
        cp      1
        jr      z, nt_ld_fix
        cp      T_BYTE
        jr      z, nt_ld_1
        cp      T_WORD
        jr      z, nt_ld_2
        cp      T_LONG
        jr      z, nt_ld_4
        cp      T_BIGINT
        jp      z, nt_ld_big
        cp      T_BCD
        jp      z, nt_throw_big
        cp      T_DOUBLE
        jp      z, nt_throw_big
        jp      nt_throw_type
nt_ld_fix:
        ld      hl, (nt_ld_val)
        call    fix_decode              ; hl = raw int
        bit     7, h
        jr      z, nt_ld_fpos
        ld      (ix + 0), 1
        ld      a, l
        cpl
        ld      l, a
        ld      a, h
        cpl
        ld      h, a
        inc     hl
nt_ld_fpos:
        ld      (ix + 2), l
        ld      (ix + 3), h
        ld      (ix + 1), 2
        jp      nt_trim
nt_ld_1:
        ld      b, 1
        jr      nt_ld_copy
nt_ld_2:
        ld      b, 2
        jr      nt_ld_copy
nt_ld_4:
        ld      b, 4
nt_ld_copy:
        ld      (ix + 1), b
        ld      hl, (nt_ld_val)
        push    ix
        pop     de
        inc     de
        inc     de
        ld      c, b
        ld      b, 0
        ldir
        jp      nt_trim
nt_ld_big:
        ld      hl, (nt_ld_val)
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        inc     hl                      ; de = bytes addr
        ld      a, (hl)
        inc     hl
        ld      c, a                    ; c = len low
        ld      a, (hl)
        inc     hl
        or      a
        jp      nz, nt_throw_big        ; len > 255
        ld      a, c
        cp      NT_MAX + 1
        jp      nc, nt_throw_big
        ld      (ix + 1), a
        ld      a, (hl)                 ; sign word low byte
        and     1
        ld      (ix + 0), a
        ld      a, c
        or      a
        jp      z, nt_trim
        push    ix
        pop     hl
        inc     hl
        inc     hl
        ex      de, hl                  ; hl = src, de = dst
        ld      b, 0
        ldir
        jp      nt_trim

; nt_cmp_mag: ix vs iy magnitudes -> a = -1/0/+1.
nt_cmp_mag:
        ld      a, (ix + 1)
        cp      (iy + 1)
        jr      z, nt_cm_bytes
        jr      c, nt_cm_less
        ld      a, 1
        ret
nt_cm_less:
        ld      a, -1
        ret
nt_cm_bytes:
        or      a
        ret     z                       ; both zero, a = 0
        ld      b, a
        push    ix
        pop     hl
        ld      e, b
        ld      d, 0
        add     hl, de
        inc     hl                      ; hl = ix top byte
        push    hl
        push    iy
        pop     hl
        ld      e, b
        ld      d, 0
        add     hl, de
        inc     hl
        ex      de, hl                  ; de = iy top byte
        pop     hl
nt_cm_l:
        ld      a, (de)
        cp      (hl)                    ; iy byte vs ix byte
        jr      z, nt_cm_next
        jr      c, nt_cm_gtr            ; iy < ix
        ld      a, -1
        ret
nt_cm_gtr:
        ld      a, 1
        ret
nt_cm_next:
        dec     hl
        dec     de
        djnz    nt_cm_l
        xor     a
        ret

; nt_cmp_ab: nt_a vs nt_b signed -> a = -1/0/+1.
nt_cmp_ab:
        ld      a, (nt_a)
        ld      b, a
        ld      a, (nt_b)
        cp      b
        jr      z, nt_ca_same
        ld      a, (nt_a)
        or      a
        jr      nz, nt_ca_less
        ld      a, 1
        ret
nt_ca_less:
        ld      a, -1
        ret
nt_ca_same:
        ld      ix, nt_a
        ld      iy, nt_b
        call    nt_cmp_mag
        ld      b, a
        ld      a, (nt_a)
        or      a
        ld      a, b
        ret     z
        neg
        ret

; nt_add_mag_gen: nt_t = |ix| + |iy|, sign = (nt_op_sign).
nt_add_mag_gen:
        ld      a, (ix + 1)
        ld      b, a
        ld      a, (iy + 1)
        cp      b
        jr      nc, nt_am_len
        ld      a, b
nt_am_len:
        ld      (nt_t + 1), a
        ld      b, a
        push    ix
        pop     hl
        inc     hl
        inc     hl
        push    iy
        pop     de
        inc     de
        inc     de
        ld      ix, nt_t + 2
        ld      a, b
        or      a                       ; clear carry
        jr      z, nt_am_done
nt_am_l:
        ld      a, (de)
        adc     a, (hl)
        ld      (ix + 0), a
        inc     hl
        inc     de
        inc     ix
        djnz    nt_am_l
        jr      nc, nt_am_done
        ld      (ix + 0), 1
        ld      hl, nt_t + 1
        inc     (hl)
nt_am_done:
        ld      a, (nt_op_sign)
        ld      (nt_t), a
        ld      ix, nt_t
        jp      nt_trim

; nt_sub_mag_gen: nt_t = |ix| - |iy| (requires |ix| >=
; |iy|), sign = (nt_op_sign).
nt_sub_mag_gen:
        ld      a, (ix + 1)
        ld      (nt_t + 1), a
        ld      b, a
        push    ix
        pop     hl
        inc     hl
        inc     hl
        push    iy
        pop     de
        inc     de
        inc     de
        ld      ix, nt_t + 2
        ld      a, b
        or      a
        jr      z, nt_sm_done
nt_sm_l:
        ld      a, (de)
        ld      c, a
        ld      a, (hl)
        sbc     a, c
        ld      (ix + 0), a
        inc     hl
        inc     de
        inc     ix
        djnz    nt_sm_l
nt_sm_done:
        ld      a, (nt_op_sign)
        ld      (nt_t), a
        ld      ix, nt_t
        jp      nt_trim

; nt_t_zero: nt_t = 0.
nt_t_zero:
        ld      ix, nt_t
        jp      nt_zero_buf

; nt_add_ab: nt_t = nt_a + nt_b (signed).
nt_add_ab:
        ld      a, (nt_a)
        ld      b, a
        ld      a, (nt_b)
        cp      b
        jr      nz, nt_aa_diff
        ld      a, (nt_a)
        ld      (nt_op_sign), a
        ld      ix, nt_a
        ld      iy, nt_b
        jp      nt_add_mag_gen
nt_aa_diff:
        ld      ix, nt_a
        ld      iy, nt_b
        call    nt_cmp_mag
        or      a
        jp      z, nt_t_zero
        bit     7, a
        jr      nz, nt_aa_bbig
        ld      a, (nt_a)
        ld      (nt_op_sign), a
        ld      ix, nt_a
        ld      iy, nt_b
        jp      nt_sub_mag_gen
nt_aa_bbig:
        ld      a, (nt_b)
        ld      (nt_op_sign), a
        ld      ix, nt_b
        ld      iy, nt_a
        jp      nt_sub_mag_gen

; nt_mul8: a * e -> hl.
nt_mul8:
        ld      d, 0
        ld      hl, 0
        ld      b, 8
nt_m8_l:
        add     hl, hl
        add     a, a
        jr      nc, nt_m8_n
        add     hl, de
nt_m8_n:
        djnz    nt_m8_l
        ret

; nt_mul_ab: nt_t = nt_a * nt_b (signed).
; Throws E_BIG if the product magnitude exceeds NT_MAX.
nt_mul_ab:
        ld      a, (nt_a + 1)
        or      a
        jp      z, nt_t_zero
        ld      b, a
        ld      a, (nt_b + 1)
        or      a
        jp      z, nt_t_zero
        add     a, b                    ; la + lb
        cp      NT_MAX + 2
        jp      nc, nt_throw_big        ; len >= la+lb-1 > NT_MAX
        ld      (nt_mul_len), a
        ld      ix, nt_t
        call    nt_zero_buf
        ld      a, (nt_a)
        ld      b, a
        ld      a, (nt_b)
        xor     b
        ld      (nt_t), a
        xor     a
        ld      (nt_i), a
nt_mu_il:
        xor     a
        ld      (nt_carry), a
        ld      (nt_j), a
nt_mu_jl:
        ; hl = a[i] * b[j]
        ld      a, (nt_i)
        ld      e, a
        ld      d, 0
        ld      hl, nt_a + 2
        add     hl, de
        ld      a, (hl)
        push    af
        ld      a, (nt_j)
        ld      e, a
        ld      d, 0
        ld      hl, nt_b + 2
        add     hl, de
        ld      e, (hl)
        pop     af
        call    nt_mul8                ; hl = product
        ld      a, (nt_carry)
        add     a, l
        ld      l, a
        jr      nc, nt_mu_c1
        inc     h
nt_mu_c1:
        ; de = &t[i+j]
        ld      a, (nt_i)
        ld      b, a
        ld      a, (nt_j)
        add     a, b
        ld      e, a
        ld      d, 0
        push    hl
        ld      hl, nt_t + 2
        add     hl, de
        ex      de, hl
        pop     hl
        ld      a, (de)
        add     a, l
        ld      (de), a
        jr      nc, nt_mu_c2
        inc     h
nt_mu_c2:
        ld      a, h
        ld      (nt_carry), a
        ld      a, (nt_j)
        inc     a
        ld      (nt_j), a
        ld      b, a
        ld      a, (nt_b + 1)
        cp      b
        jp      nz, nt_mu_jl
        ; t[i+lb] = carry (cell untouched so far)
        ld      a, (nt_i)
        ld      b, a
        ld      a, (nt_b + 1)
        add     a, b
        ld      e, a
        ld      d, 0
        ld      hl, nt_t + 2
        add     hl, de
        ld      a, (nt_carry)
        ld      (hl), a
        ld      a, (nt_i)
        inc     a
        ld      (nt_i), a
        ld      b, a
        ld      a, (nt_a + 1)
        cp      b
        jp      nz, nt_mu_il
        ld      a, (nt_mul_len)
        ld      (nt_t + 1), a
        ld      ix, nt_t
        jp      nt_trim

; nt_sub_inplace: ix = |ix| - |iy| (requires |ix| >= |iy|),
; sign of ix preserved (trim may clear it for zero).
nt_sub_inplace:
        ld      b, (ix + 1)
        push    ix
        pop     hl
        inc     hl
        inc     hl
        push    iy
        pop     de
        inc     de
        inc     de
        ld      a, b
        or      a
        jr      z, nt_si_done
nt_si_l:
        ld      a, (de)
        ld      c, a
        ld      a, (hl)
        sbc     a, c
        ld      (hl), a
        inc     hl
        inc     de
        djnz    nt_si_l
nt_si_done:
        jp      nt_trim

; nt_shl1_buf: ix = buf, magnitude <<= 1 (34 bytes).
nt_shl1_buf:
        push    ix
        pop     hl
        inc     hl
        inc     hl
        ld      b, 34
        or      a
nt_sl_l:
        rl      (hl)
        inc     hl
        djnz    nt_sl_l
        ret

; nt_getbit: hl = bit position (signed word), buf = nt_a
; -> a = 0/1.  Negative position reads as 0.
nt_getbit:
        bit     7, h
        jr      z, nt_gb_pos
        xor     a
        ret
nt_gb_pos:
        ld      a, l
        and     7
        ld      (nt_bitmod), a
        srl     h
        rr      l
        srl     h
        rr      l
        srl     h
        rr      l                       ; hl = byte index
        ld      de, nt_a + 2
        add     hl, de
        ld      a, (hl)
        ld      b, a
        ld      a, (nt_bitmod)
        or      a
        jr      z, nt_gb_done
        ld      c, a
nt_gb_sh:
        srl     b
        dec     c
        jr      nz, nt_gb_sh
nt_gb_done:
        ld      a, b
        and     1
        ret

; nt_setbit_t: set bit (nt_bit) in nt_t magnitude.
nt_setbit_t:
        ld      hl, (nt_bit)
        ld      a, l
        and     7
        ld      c, a
        srl     h
        rr      l
        srl     h
        rr      l
        srl     h
        rr      l
        ld      de, nt_t + 2
        add     hl, de
        ld      a, 1
        ld      b, c
        ld      c, a
        ld      a, b
        or      a
        jr      z, nt_sb_or
nt_sb_sh:
        sla     c
        dec     a
        jr      nz, nt_sb_sh
nt_sb_or:
        ld      a, (hl)
        or      c
        ld      (hl), a
        ret

; nt_topbit_a: hl = index of highest set bit in nt_a
; (nt_a nonzero).
nt_topbit_a:
        ld      a, (nt_a + 1)
        dec     a
        ld      l, a
        ld      h, 0
        add     hl, hl
        add     hl, hl
        add     hl, hl                  ; (len-1)*8
        push    hl
        ld      a, (nt_a + 1)
        ld      e, a
        ld      d, 0
        push    de
        ld      hl, nt_a + 1
        add     hl, de                  ; top byte
        ld      a, (hl)
        pop     de
        pop     hl
        ld      b, 7
nt_tb_l:
        bit     7, a
        jr      nz, nt_tb_done
        add     a, a
        dec     b
        jr      nt_tb_l
nt_tb_done:
        ld      e, b
        ld      d, 0
        add     hl, de
        ret

; nt_divmod_ab: nt_t = quotient, nt_r = remainder of
; nt_a / nt_b, truncated toward zero (remainder takes the
; dividend's sign).  Bit-wise long division.
nt_divmod_ab:
        ld      a, (nt_b + 1)
        or      a
        jp      z, nt_throw_div0
        ld      ix, nt_t
        call    nt_zero_buf
        ld      ix, nt_r
        call    nt_zero_buf
        ld      a, (nt_a + 1)
        or      a
        ret     z                       ; 0 / b
        ld      a, (nt_a)
        ld      b, a
        ld      a, (nt_b)
        xor     b
        ld      (nt_t), a               ; quotient sign
        ld      a, (nt_a)
        ld      (nt_r), a               ; remainder sign
        ld      a, (nt_a + 1)
        ld      (nt_t + 1), a
        call    nt_topbit_a
        ld      (nt_bit), hl
nt_dm_l:
        ld      ix, nt_r
        call    nt_shl1_buf
        ld      hl, (nt_bit)
        call    nt_getbit               ; a = dividend bit
        or      a
        jr      z, nt_dm_cmp
        ld      hl, nt_r + 2
        set     0, (hl)
nt_dm_cmp:
        ld      a, 34
        ld      (nt_r + 1), a           ; let trim find actual len
        ld      ix, nt_r
        call    nt_trim                 ; actual len for cmp
        ld      a, (nt_a)
        ld      (nt_r), a               ; trim may clear sign
        ld      ix, nt_r
        ld      iy, nt_b
        call    nt_cmp_mag
        bit     7, a
        jr      nz, nt_dm_next          ; r < b
        ld      ix, nt_r
        ld      iy, nt_b
        call    nt_sub_inplace
        ld      a, (nt_a)
        ld      (nt_r), a               ; trim may clear sign
        call    nt_setbit_t
nt_dm_next:
        ld      hl, (nt_bit)
        dec     hl
        ld      (nt_bit), hl
        bit     7, h
        jr      z, nt_dm_l
        ld      ix, nt_t
        call    nt_trim
        ld      ix, nt_r
        jp      nt_trim

; nt_mul_small_add: nt_a = nt_a * (nt_m) + (nt_d).
; Used by the reader (m = 10 or 16); throws E_BIG past
; NT_MAX bytes.
nt_mul_small_add:
        xor     a
        ld      (nt_carry), a
        ld      (nt_i), a
        ld      a, (nt_a + 1)
        or      a
        jp      z, nt_ms_add
nt_ms_l:
        ld      a, (nt_i)
        ld      e, a
        ld      d, 0
        ld      hl, nt_a + 2
        add     hl, de
        ld      a, (hl)
        ld      e, a
        ld      a, (nt_m)
        push    hl
        call    nt_mul8                ; hl = byte * m (a=m,e=byte)
        ld      a, (nt_carry)
        add     a, l
        ld      l, a
        jr      nc, nt_ms_c
        inc     h
nt_ms_c:
        ld      a, h
        ld      (nt_carry), a
        ld      a, l
        pop     hl
        ld      (hl), a
        ld      a, (nt_i)
        inc     a
        ld      (nt_i), a
        ld      b, a
        ld      a, (nt_a + 1)
        cp      b
        jr      nz, nt_ms_l
        ld      a, (nt_carry)
        or      a
        jr      z, nt_ms_add
        ld      hl, nt_a + 1
        ld      a, (hl)
        cp      34
        jp      nc, nt_throw_big
        ld      e, a
        ld      d, 0
        push    hl
        ld      hl, nt_a + 2
        add     hl, de
        ld      a, (nt_carry)
        ld      (hl), a
        pop     hl
        inc     (hl)
nt_ms_add:
        ld      a, (nt_d)
        or      a
        jr      z, nt_ms_chk
        ld      hl, nt_a + 2
        add     a, (hl)
        ld      (hl), a
        jr      nc, nt_ms_len1
        ld      b, 33
nt_ms_prop:
        inc     hl
        ld      a, (hl)
        inc     a
        ld      (hl), a
        jr      nz, nt_ms_len1
        djnz    nt_ms_prop
        jp      nt_throw_big
nt_ms_len1:
        ; the +d carry may have grown past the old len;
        ; recompute len from the bytes.
        ld      ix, nt_a
        ld      (ix + 1), 34
        call    nt_trim
nt_ms_chk:
        ld      a, (nt_a + 1)
        cp      NT_MAX + 1
        jp      nc, nt_throw_big
        ret

; nt_div_small: ix = buf, a = divisor -> a = remainder,
; buf /= divisor.
nt_div_small:
        ld      (nt_m), a
        xor     a
        ld      (nt_rem), a
        ld      a, (ix + 1)
        or      a
        ret     z
        ld      b, a
        push    ix
        pop     hl
        ld      e, b
        ld      d, 0
        add     hl, de
        inc     hl                      ; hl = top byte
nt_ds_l:
        ld      a, (nt_rem)
        ld      d, a
        ld      e, (hl)                 ; de = rem*256 + byte
        push    hl
        push    bc
        ex      de, hl                  ; hl = cur
        ld      a, (nt_m)
        ld      e, a
        ld      d, 0
        ld      c, 0                    ; quotient byte
nt_ds_sub:
        or      a
        sbc     hl, de
        jr      c, nt_ds_done
        inc     c
        jr      nt_ds_sub
nt_ds_done:
        add     hl, de                  ; hl = remainder
        ld      a, l
        ld      (nt_rem), a
        ld      a, c
        ld      (nt_d), a               ; quotient byte (pop bc
        pop     bc                      ; would restore c)
        pop     hl
        ld      a, (nt_d)
        ld      (hl), a
        dec     hl
        djnz    nt_ds_l
        call    nt_trim
        ld      a, (nt_rem)
        ret

; ---- value construction ----
; nt_mk_forced: a = type (T_BYTE/T_WORD/T_LONG/T_CHAR/
; T_BIGINT), ix = buf -> hl = object value with that type
; (range already checked by the caller; BigInt len is
; checked here).  Payload is taken from the magnitude.
nt_mk_forced:
        cp      T_BIGINT
        jr      z, nt_mk_bigint
        ld      (nt_mk_type), a
        push    ix
        pop     hl
        inc     hl
        inc     hl
        ld      de, nt_mk_buf
        ld      bc, 4
        ldir
        ld      a, (nt_mk_type)
        call    obj_new
        ld      (nt_mk_val), hl
        ex      de, hl
        ld      hl, nt_mk_buf
        ld      a, (nt_mk_type)
        cp      T_BYTE
        ld      bc, 1
        jr      z, nt_mk_copy
        cp      T_LONG
        ld      bc, 4
        jr      z, nt_mk_copy
        ld      bc, 2                    ; Word / Char
nt_mk_copy:
        ldir
        ld      hl, (nt_mk_val)
        ret
nt_mk_bigint:
        ld      a, (ix + 1)
        cp      NT_MAX + 1
        jp      nc, nt_throw_big
        ld      (nt_mk_len), a
        ld      a, (ix + 0)
        ld      (nt_mk_sign), a
        push    ix
        pop     hl
        ld      (nt_mk_bufptr), hl
        ld      a, (nt_mk_len)
        ld      e, a
        ld      d, 0
        call    str_alloc               ; hl = bytes addr
        ld      (nt_mk_addr), hl
        ld      a, (nt_mk_len)
        or      a
        jr      z, nt_mk_bobj
        ex      de, hl
        ld      hl, (nt_mk_bufptr)
        inc     hl
        inc     hl
        ld      a, (nt_mk_len)
        ld      c, a
        ld      b, 0
        ldir
nt_mk_bobj:
        ld      a, T_BIGINT
        call    obj_new                 ; hl = value
        ld      (nt_mk_val), hl
        ld      de, (nt_mk_addr)
        ld      (hl), e
        inc     hl
        ld      (hl), d
        inc     hl
        ld      a, (nt_mk_len)
        ld      (hl), a
        inc     hl
        ld      (hl), 0
        inc     hl
        ld      a, (nt_mk_sign)
        ld      (hl), a
        inc     hl
        ld      (hl), 0
        ld      hl, (nt_mk_val)
        ret

; nt_mk_char: hl = code -> hl = Char value.
nt_mk_char:
        ld      (nt_mk_buf), hl
        ld      a, T_CHAR
        call    obj_new
        ld      (nt_mk_val), hl
        ld      de, (nt_mk_buf)
        ld      (hl), e
        inc     hl
        ld      (hl), d
        ld      hl, (nt_mk_val)
        ret

; nt_norm_a: hl = normalised value of nt_a.
; nt_norm: ix = buf -> hl = normalised value.
nt_norm_a:
        ld      ix, nt_a
nt_norm:
        ld      a, (ix + 1)
        or      a
        jr      z, nt_norm_zero
        ld      a, (ix + 0)
        or      a
        jr      nz, nt_norm_neg
        ld      a, (ix + 1)
        cp      3
        jr      nc, nt_norm_big3
        cp      2
        jr      z, nt_norm_len2
        ld      l, (ix + 2)             ; len 1: fixnum
        ld      h, 0
        jp      fix_from_int
nt_norm_len2:
        ld      l, (ix + 2)
        ld      h, (ix + 3)
        ld      a, h
        cp      040h
        jp      c, fix_from_int         ; <= 16383
        ld      a, T_WORD
        jp      nt_mk_forced
nt_norm_big3:
        cp      5
        jr      nc, nt_norm_bigint
        ld      a, T_LONG
        jp      nt_mk_forced
nt_norm_bigint:
        ld      a, T_BIGINT
        jp      nt_mk_forced
nt_norm_zero:
        ld      hl, 0
        jp      fix_from_int
nt_norm_neg:
        ld      a, (ix + 1)
        cp      2
        jr      z, nt_norm_neg2
        jr      nc, nt_norm_bigint      ; len >= 3
        xor     a                       ; len 1: -byte
        sub     (ix + 2)
        ld      l, a
        ld      h, 0ffh
        jp      fix_from_int
nt_norm_neg2:
        ld      l, (ix + 2)
        ld      h, (ix + 3)
        ld      a, h
        cp      041h
        jr      nc, nt_norm_bigint
        cp      040h
        jr      nz, nt_norm_negfix
        ld      a, l
        or      a
        jr      nz, nt_norm_bigint      ; magnitude > 16384
nt_norm_negfix:
        ld      a, l
        cpl
        ld      l, a
        ld      a, h
        cpl
        ld      h, a
        inc     hl
        jp      fix_from_int

        IF      DEFINED NUM_NO_SINGLE
; Single operations in the no-Single build fail honestly.
nt_single_big:
        jp      nt_throw_big
        ELSE
; ---- FP5 glue (full build) ----
; nt_mk_single_fac: hl = Single value from nt_fac.
nt_mk_single_fac:
        ld      hl, nt_fac
        ld      de, nt_mk_buf
        ld      bc, 5
        ldir
        ld      a, (nt_mk_buf)
        or      a
        jr      nz, nt_msf_obj
        ld      hl, nt_mk_buf           ; canonical zero
        ld      b, 5
        xor     a
nt_msf_z:
        ld      (hl), a
        inc     hl
        djnz    nt_msf_z
nt_msf_obj:
        ld      a, T_SINGLE
        call    obj_new
        ld      (nt_mk_val), hl
        ex      de, hl
        ld      hl, nt_mk_buf
        ld      bc, 5
        ldir
        ld      hl, (nt_mk_val)
        ret

; nt_val_to_fac / nt_val_to_farg: hl = number value ->
; FP5 in nt_fac / nt_farg.  Throws E_TYPE (Char/other),
; E_BIG (BCD/Double, magnitude beyond FP5 range).
nt_val_to_fac:
        ld      de, nt_fac
        jr      nt_val_to_fp
nt_val_to_farg:
        ld      de, nt_farg
nt_val_to_fp:
        ld      (nt_fp_dest), de
        ld      (nt_ld_val), hl
        call    nt_class
        cp      T_SINGLE
        jr      z, nt_vf_copy
        cp      T_BCD
        jp      z, nt_throw_big
        cp      T_DOUBLE
        jp      z, nt_throw_big
        ld      hl, (nt_ld_val)
        call    nt_load_a               ; E_TYPE if not integer
        jp      nt_buf_to_fp
nt_vf_copy:
        ld      hl, (nt_ld_val)
        ld      de, (nt_fp_dest)
        ld      bc, 5
        ldir
        ret

; nt_buf_to_fp: nt_a -> FP5 at (nt_fp_dest), mantissa
; truncated (no rounding).  E_BIG beyond FP5 range.
nt_buf_to_fp:
        ld      hl, (nt_fp_dest)
        ld      b, 5
        xor     a
nt_bf_zero:
        ld      (hl), a
        inc     hl
        djnz    nt_bf_zero
        ld      a, (nt_a + 1)
        or      a
        ret     z
        call    nt_topbit_a             ; hl = p (top bit)
        ld      (nt_p), hl
        ld      de, 128
        or      a
        sbc     hl, de
        jp      nc, nt_throw_big        ; p > 127: overflow
        ld      hl, (nt_p)
        ld      a, l
        add     a, 128
        ld      hl, (nt_fp_dest)
        ld      (hl), a                 ; exponent byte
        ; mantissa M32 = bits p .. p-31 into nt_mant (BE)
        ld      hl, nt_mant
        ld      b, 4
        xor     a
nt_bf_mz:
        ld      (hl), a
        inc     hl
        djnz    nt_bf_mz
        xor     a
        ld      (nt_i), a
nt_bf_l:
        ld      hl, nt_mant + 3         ; BE: carry low -> high
        ld      b, 4
        or      a
nt_bf_sh:
        rl      (hl)
        dec     hl
        djnz    nt_bf_sh
        ld      hl, (nt_p)
        ld      a, (nt_i)
        ld      e, a
        ld      d, 0
        or      a
        sbc     hl, de                  ; hl = p - i
        call    nt_getbit               ; a = bit (nt_a)
        or      a
        jr      z, nt_bf_next
        ld      hl, nt_mant + 3
        set     0, (hl)
nt_bf_next:
        ld      a, (nt_i)
        inc     a
        ld      (nt_i), a
        cp      32
        jr      nz, nt_bf_l
        ld      hl, (nt_fp_dest)
        inc     hl                      ; dest+1
        ex      de, hl
        ld      hl, nt_mant
        ld      bc, 4
        ldir
        ld      hl, (nt_fp_dest)
        inc     hl
        ld      a, (hl)
        and     07fh
        ld      b, a
        ld      a, (nt_a)
        or      a
        ld      a, b
        jr      z, nt_bf_sign
        or      080h
nt_bf_sign:
        ld      (hl), a
        ret

; nt_fp_to_buf: nt_fac -> nt_a, truncated toward zero.
; E_BIG if the magnitude needs more than NT_MAX bytes.
nt_fp_to_buf:
        ld      ix, nt_a
        call    nt_zero_buf
        ld      a, (nt_fac)
        or      a
        ret     z
        ld      a, (nt_fac + 1)
        and     080h
        jr      z, nt_fb_sign
        ld      a, 1
        ld      (nt_a), a
nt_fb_sign:
        ld      a, (nt_fac)
        sub     128                     ; e (signed byte)
        ld      (nt_e), a
        bit     7, a
        ret     nz                      ; |x| < 1: truncates to 0
        ; M32 (implicit 1) little-endian into nt_a bytes
        ld      a, (nt_fac + 4)
        ld      (nt_a + 2), a
        ld      a, (nt_fac + 3)
        ld      (nt_a + 3), a
        ld      a, (nt_fac + 2)
        ld      (nt_a + 4), a
        ld      a, (nt_fac + 1)
        and     07fh
        or      080h
        ld      (nt_a + 5), a
        ld      a, 4
        ld      (nt_a + 1), a
        ; shift by k = e - 31
        ld      a, (nt_e)
        sub     31
        ld      (nt_k), a
        or      a
        jr      z, nt_fb_trim
        bit     7, a
        jr      nz, nt_fb_right
        ; left shift k bits (k = 1..96)
        ld      b, a
nt_fb_ll:
        ld      ix, nt_a
        push    bc
        call    nt_shl1_buf
        pop     bc
        djnz    nt_fb_ll
        ld      ix, nt_a
        ld      (ix + 1), 34
        call    nt_trim
        ld      a, (nt_a + 1)
        cp      NT_MAX + 1
        jp      nc, nt_throw_big
        ret
nt_fb_right:
        neg                             ; shift right -k bits
        ld      b, a
nt_fb_rl:
        push    bc
        ld      hl, nt_a + 35           ; top byte
        ld      b, 34
        or      a
nt_fb_rs:
        rr      (hl)
        dec     hl
        djnz    nt_fb_rs
        pop     bc
        djnz    nt_fb_rl
nt_fb_trim:
        ld      ix, nt_a
        jp      nt_trim

; nt_single_integral: hl = Single value -> a = 1 if the
; value is integral, else 0.
nt_single_integral:
        ld      de, nt_fac
        ld      bc, 5
        ldir
        ld      hl, nt_fac
        ld      de, nt_fp_sv
        ld      bc, 5
        ldir
        call    nt_fp_trunc2
        ld      hl, nt_fac
        ld      de, nt_fp_sv
        ld      b, 5
nt_si_cmp:
        ld      a, (de)
        cp      (hl)
        jr      nz, nt_si_no
        inc     hl
        inc     de
        djnz    nt_si_cmp
        ld      a, 1
        ret
nt_si_no:
        xor     a
        ret
        ENDIF

; ---- formatting ----
; nt_strcpy_buf: hl = NUL-terminated src -> nt_strbuf.
nt_strcpy_buf:
        ld      de, nt_strbuf
nt_sc_l:
        ld      a, (hl)
        ld      (de), a
        or      a
        ret     z
        inc     hl
        inc     de
        jr      nt_sc_l

; nt_format: hl = value -> nt_strbuf (NUL-terminated).
; Char follows nt_prt_mode; BCD/Double print as
; #<bcd>/#<double>; non-numbers throw E_TYPE.
nt_format:
        ld      (nt_ld_val), hl
        call    nt_class
        cp      T_CHAR
        jp      z, nt_format_char
        cp      T_BCD
        jr      z, nt_fmt_bcd
        cp      T_DOUBLE
        jr      z, nt_fmt_double
        cp      T_SINGLE
        jr      z, nt_fmt_single
        ; integer / fixnum (nt_load_a throws otherwise)
        ld      hl, (nt_ld_val)
        call    nt_load_a
        jp      nt_fmt_int
nt_fmt_bcd:
        ld      hl, nt_str_bcd
        jp      nt_strcpy_buf
nt_fmt_double:
        ld      hl, nt_str_double
        jp      nt_strcpy_buf
nt_str_bcd:
        db      "#<bcd>", 0
nt_str_double:
        db      "#<double>", 0
nt_fmt_single:
        IF      DEFINED NUM_NO_SINGLE
        jp      nt_throw_big
        ELSE
        ld      hl, (nt_ld_val)
        ld      de, nt_fac
        ld      bc, 5
        ldir
        ld      de, nt_strbuf
        call    nt_fp_tostr             ; de = at NUL
        ; ensure a '.' so the text reads back as Single:
        ; append .0, or insert .0 before the exponent.
        ld      hl, nt_strbuf
nt_fs_scan:
        ld      a, (hl)
        or      a
        jr      z, nt_fs_append
        cp      '.'
        ret     z
        cp      'E'
        jr      z, nt_fs_insert
        inc     hl
        jr      nt_fs_scan
nt_fs_append:
        ld      (hl), '.'
        inc     hl
        ld      (hl), '0'
        inc     hl
        ld      (hl), 0
        ret
nt_fs_insert:
        push    hl                      ; insert position
        ld      b, 0
nt_fs_len:
        ld      a, (hl)
        inc     hl
        inc     b
        or      a
        jr      nz, nt_fs_len
        dec     hl                      ; hl = NUL (src end)
        ld      d, h
        ld      e, l
        inc     de
        inc     de                      ; de = new NUL pos
        ld      c, b
        ld      b, 0
        lddr                            ; shift tail right 2
        pop     hl
        ld      (hl), '.'
        inc     hl
        ld      (hl), '0'
        ret
        ENDIF

; nt_fmt_int: nt_a -> nt_strbuf decimal.
nt_fmt_int:
        ld      a, (nt_a)
        ld      (nt_fmt_sign), a
        call    nt_a_to_t
        xor     a
        ld      (nt_fmt_n), a
        ld      a, (nt_t + 1)
        or      a
        jr      nz, nt_fi_l
        ld      a, '0'
        ld      (nt_strbuf + 83), a
        ld      a, 1
        ld      (nt_fmt_n), a
        jr      nt_fi_out
nt_fi_l:
        ld      ix, nt_t
        ld      a, 10
        call    nt_div_small            ; a = digit
        add     a, '0'
        ld      e, a
        ld      a, (nt_fmt_n)
        ld      c, a
        ld      b, 0
        ld      hl, nt_strbuf + 83
        or      a
        sbc     hl, bc                  ; digits grow downward
        ld      (hl), e                 ; from strbuf+83
        inc     a
        ld      (nt_fmt_n), a
        ld      a, (nt_t + 1)
        or      a
        jr      nz, nt_fi_l
nt_fi_out:
        ld      de, nt_strbuf
        ld      a, (nt_fmt_sign)
        or      a
        jr      z, nt_fi_rev
        ld      a, '-'
        ld      (de), a
        inc     de
nt_fi_rev:
        ld      a, (nt_fmt_n)
        ld      b, a
        ld      c, a
        ld      hl, nt_strbuf + 84
        ld      a, c
        ld      c, a
        push    bc
        ld      b, 0
        or      a
        sbc     hl, bc                  ; first digit
        pop     bc                      ; b = digit count
nt_fi_rl:
        ld      a, (hl)
        ld      (de), a
        inc     hl
        inc     de
        djnz    nt_fi_rl
        xor     a
        ld      (de), a
        ret

; nt_format_char: (nt_ld_val) = Char -> nt_strbuf.
nt_format_char:
        ld      hl, (nt_ld_val)
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      (nt_char_code), de
        ld      a, (nt_prt_mode)
        or      a
        jp      nz, nt_fc_disp
        ; write form
        ld      hl, nt_strbuf
        ld      (hl), '#'
        inc     hl
        ld      (hl), 05ch              ; backslash
        inc     hl
        ld      (nt_fmt_ptr), hl
        ld      hl, (nt_char_code)
        ld      a, h
        or      a
        jp      nz, nt_fc_unicode
        ld      a, l
        cp      32
        jr      z, nt_fc_space
        cp      10
        jr      z, nt_fc_newline
        cp      9
        jr      z, nt_fc_tab
        cp      13
        jr      z, nt_fc_return
        ; single raw byte (printable or control)
        ld      hl, (nt_fmt_ptr)
        ld      (hl), a
        inc     hl
        ld      (hl), 0
        ret
nt_fc_space:
        ld      hl, nt_name_space
        jr      nt_fc_name
nt_fc_newline:
        ld      hl, nt_name_newline
        jr      nt_fc_name
nt_fc_tab:
        ld      hl, nt_name_tab
        jr      nt_fc_name
nt_fc_return:
        ld      hl, nt_name_return
nt_fc_name:
        ld      de, (nt_fmt_ptr)
nt_fc_nl:
        ld      a, (hl)
        ld      (de), a
        or      a
        ret     z
        inc     hl
        inc     de
        jr      nt_fc_nl
nt_fc_unicode:
        ld      hl, (nt_fmt_ptr)
        ld      (hl), 'u'
        inc     hl
        ld      (nt_fmt_ptr), hl
        ld      hl, (nt_char_code)
        ld      b, 4
nt_fc_ul:
        ld      a, h
        rrca
        rrca
        rrca
        rrca
        and     0fh
        call    nt_hex_char             ; a = hex digit char
        ld      de, (nt_fmt_ptr)
        ld      (de), a
        inc     de
        ld      (nt_fmt_ptr), de
        add     hl, hl
        add     hl, hl
        add     hl, hl
        add     hl, hl
        djnz    nt_fc_ul
        ld      hl, (nt_fmt_ptr)
        ld      (hl), 0
        ret
nt_fc_disp:
        ld      hl, (nt_char_code)
        ld      a, h
        or      a
        ld      a, '?'
        jr      nz, nt_fc_d1
        ld      a, l
nt_fc_d1:
        ld      (nt_strbuf), a
        xor     a
        ld      (nt_strbuf + 1), a
        ret
nt_name_space:
        db      "space", 0
nt_name_newline:
        db      "newline", 0
nt_name_tab:
        db      "tab", 0
nt_name_return:
        db      "return", 0

; nt_hex_char: a = 0..15 -> a = '0'..'9','A'..'F'.
nt_hex_char:
        cp      10
        jr      c, nt_hc_digit
        add     a, 'A' - 10
        ret
nt_hc_digit:
        add     a, '0'
        ret

; num_print: hl = boxed number/Char -> printed.
num_print:
        ld      (nt_ld_val), hl
        call    nt_class
        cp      T_CHAR
        jr      nz, nt_pr_fmt
        ld      a, (nt_prt_mode)
        or      a
        jr      z, nt_pr_fmt
        ld      hl, (nt_ld_val)         ; display: bare char
        ld      a, (hl)
        inc     hl
        ld      b, (hl)
        ld      a, b
        or      a
        ld      a, '?'
        jp      nz, con_putc
        ld      hl, (nt_ld_val)
        ld      a, (hl)
        jp      con_putc
nt_pr_fmt:
        ld      hl, (nt_ld_val)
        call    nt_format
        ld      hl, nt_strbuf
        jp      con_puts

; num_tostr: hl = value -> hl = string value.
; Char throws E_TYPE, BCD/Double throw E_BIG.
num_tostr:
        ld      (nt_ld_val), hl
        call    nt_class
        cp      T_CHAR
        jp      z, nt_throw_type
        cp      T_BCD
        jp      z, nt_throw_big
        cp      T_DOUBLE
        jp      z, nt_throw_big
        ld      hl, (nt_ld_val)
        call    nt_format
        ld      hl, nt_strbuf
        ld      de, 0
nt_ts_len:
        ld      a, (hl)
        or      a
        jr      z, nt_ts_go
        inc     hl
        inc     de
        jr      nt_ts_len
nt_ts_go:
        ld      hl, nt_strbuf
        jp      make_string

; ---- predicates ----
; num_pred: a = which, hl = value -> hl = #t/#f.
num_pred:
        ld      (nt_which), a
        ld      (nt_ld_val), hl
        call    nt_class
        ld      (nt_class_a), a
        ld      a, (nt_which)
        cp      6
        jr      c, nt_pd_type
        cp      6
        jr      z, nt_pd_integer
        cp      7
        jr      z, nt_pd_exact
        cp      8
        jr      z, nt_pd_inexact
        cp      9
        jp      z, nt_pd_number
        jp      nt_throw_type
nt_pd_type:
        ; which 0..5 map to T_BYTE..T_BIGINT in order
        add     a, T_BYTE
        ld      b, a
        ld      a, (nt_class_a)
        cp      b
        jp      z, nt_ret_true
        jp      nt_ret_false
nt_pd_integer:
        call    nt_class_is_int
        jr      nz, nt_ret_true
        ld      a, (nt_class_a)
        cp      T_SINGLE
        jr      nz, nt_ret_false
        IF      DEFINED NUM_NO_SINGLE
        jp      nt_throw_big
        ELSE
        ld      hl, (nt_ld_val)
        call    nt_single_integral
        or      a
        jr      nz, nt_ret_true
        jr      nt_ret_false
        ENDIF
nt_pd_exact:
        call    nt_class_is_int
        jr      nz, nt_ret_true
        jr      nt_ret_false
nt_pd_inexact:
        ld      a, (nt_class_a)
        cp      T_SINGLE
        jr      z, nt_ret_true
        cp      T_DOUBLE
        jr      z, nt_ret_true
        jr      nt_ret_false
nt_pd_number:
        ld      a, (nt_class_a)
        cp      1
        jr      z, nt_ret_true           ; fixnum
        cp      T_BYTE
        jr      c, nt_ret_false
        cp      T_DOUBLE + 1
        jr      nc, nt_ret_false
        cp      T_CHAR
        jr      z, nt_ret_false
        jr      nt_ret_true
nt_ret_true:
        ld      hl, 4
        ret
nt_ret_false:
        ld      hl, 2
        ret

; nt_class_is_int: (nt_class_a) -> nz iff fixnum/Byte/
; Word/Long/BigInt.
nt_class_is_int:
        ld      a, (nt_class_a)
        cp      1
        jr      z, nt_ci_yes            ; fixnum
        cp      T_BYTE
        jr      z, nt_ci_yes
        cp      T_WORD
        jr      z, nt_ci_yes
        cp      T_LONG
        jr      z, nt_ci_yes
        cp      T_BIGINT
        jr      z, nt_ci_yes
        xor     a                       ; z = not integer
        ret
nt_ci_yes:
        or      1                       ; nz = integer
        ret

; ---- conversions ----
; nt_get_buf_a: hl = value -> nt_a integer buffer.
; Single truncates toward zero; Char/other E_TYPE;
; BCD/Double (and Single in no-Single build) E_BIG.
nt_get_buf_a:
        ld      (nt_ld_val), hl
        call    nt_class
        cp      T_SINGLE
        jr      z, nt_gb_single
        ld      hl, (nt_ld_val)
        jp      nt_load_a
nt_gb_single:
        IF      DEFINED NUM_NO_SINGLE
        jp      nt_throw_big
        ELSE
        ld      hl, (nt_ld_val)
        ld      de, nt_fac
        ld      bc, 5
        ldir
        jp      nt_fp_to_buf
        ENDIF

; num_convert: a = which, hl = args -> hl = value.
num_convert:
        ld      (nt_which), a
        call    pa_arg1                 ; hl = arg
        ld      (nt_ld_val), hl
        call    pa_end
        ld      a, (nt_which)
        cp      3
        jr      c, nt_cv_int            ; ->byte/word/long
        cp      3
        jr      z, nt_cv_single
        cp      4
        jp      z, nt_cv_bigint
        cp      5
        jp      z, nt_cv_char_int
        cp      6
        jp      z, nt_cv_int_char
        jp      nt_throw_type
nt_cv_int:
        ld      hl, (nt_ld_val)
        call    nt_get_buf_a
        ld      a, (nt_a)
        or      a
        jp      nz, nt_throw_big        ; negative
        ld      a, (nt_which)
        cp      0
        ld      b, 1
        ld      c, T_BYTE
        jr      z, nt_cv_chk
        cp      1
        ld      b, 2
        ld      c, T_WORD
        jr      z, nt_cv_chk
        ld      b, 4
        ld      c, T_LONG
nt_cv_chk:
        ld      a, (nt_a + 1)
        cp      b
        jr      z, nt_cv_mk
        jr      c, nt_cv_mk
        jp      nt_throw_big
nt_cv_mk:
        ld      a, c
        ld      ix, nt_a
        jp      nt_mk_forced
nt_cv_single:
        IF      DEFINED NUM_NO_SINGLE
        jp      nt_throw_big
        ELSE
        ld      hl, (nt_ld_val)
        call    nt_class
        cp      T_SINGLE
        jr      z, nt_cv_same
        cp      T_BCD
        jp      z, nt_throw_big
        cp      T_DOUBLE
        jp      z, nt_throw_big
        ld      hl, (nt_ld_val)
        call    nt_load_a               ; E_TYPE for Char/other
        ld      de, nt_fac
        ld      (nt_fp_dest), de
        call    nt_buf_to_fp
        jp      nt_mk_single_fac
nt_cv_same:
        ld      hl, (nt_ld_val)
        ret
        ENDIF
nt_cv_bigint:
        ld      hl, (nt_ld_val)
        call    nt_get_buf_a
        ld      a, T_BIGINT
        ld      ix, nt_a
        jp      nt_mk_forced
nt_cv_char_int:
        ld      hl, (nt_ld_val)
        call    nt_class
        cp      T_CHAR
        jp      nz, nt_throw_type
        ld      ix, nt_a
        call    nt_zero_buf
        ld      hl, (nt_ld_val)
        ld      a, (hl)
        ld      (nt_a + 2), a
        inc     hl
        ld      a, (hl)
        ld      (nt_a + 3), a
        ld      a, 2
        ld      (nt_a + 1), a
        ld      ix, nt_a
        call    nt_trim
        jp      nt_norm_a
nt_cv_int_char:
        ld      hl, (nt_ld_val)
        call    nt_get_buf_a
        ld      a, (nt_a)
        or      a
        jp      nz, nt_throw_big
        ld      a, (nt_a + 1)
        cp      3
        jp      nc, nt_throw_big
        ld      hl, (nt_a + 2)           ; code (bytes LE)
        jp      nt_mk_char

; ---- equal? ----
; num_equal: hl = a, de = b -> carry iff equal.
num_equal:
        ld      (nt_val_a), hl
        ld      (nt_val_b), de
        call    nt_class
        ld      (nt_class_a), a
        ld      hl, (nt_val_b)
        call    nt_class
        ld      (nt_class_b), a
        ld      a, (nt_class_a)
        cp      T_CHAR
        jr      z, nt_eq_char
        ld      a, (nt_class_b)
        cp      T_CHAR
        jp      z, nt_eq_no
        ld      a, (nt_class_a)
        cp      T_BCD
        jp      z, nt_throw_big
        cp      T_DOUBLE
        jp      z, nt_throw_big
        ld      a, (nt_class_b)
        cp      T_BCD
        jp      z, nt_throw_big
        cp      T_DOUBLE
        jp      z, nt_throw_big
        ld      a, (nt_class_a)
        cp      T_SINGLE
        jp      z, nt_eq_single
        ld      a, (nt_class_b)
        cp      T_SINGLE
        jr      z, nt_eq_single
        ; both integer types?
        call    nt_class_is_int
        jp      z, nt_eq_ident
        ld      a, (nt_class_b)
        ld      (nt_class_a), a
        call    nt_class_is_int
        jp      z, nt_eq_no
        ld      hl, (nt_val_a)
        call    nt_load_a
        ld      hl, (nt_val_b)
        call    nt_load_b
        call    nt_cmp_ab
        or      a
        jp      z, nt_eq_yes
        jp      nt_eq_no
nt_eq_char:
        ld      a, (nt_class_b)
        cp      T_CHAR
        jp      nz, nt_eq_no
        ld      hl, (nt_val_a)
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      hl, (nt_val_b)
        ld      a, (hl)
        cp      e
        jp      nz, nt_eq_no
        inc     hl
        ld      a, (hl)
        cp      d
        jr      nz, nt_eq_no
        jp      nt_eq_yes
nt_eq_single:
        IF      DEFINED NUM_NO_SINGLE
        jp      nt_throw_big
        ELSE
        ; other side must be a number
        ld      a, (nt_class_a)
        cp      T_SINGLE
        jr      z, nt_eq_s_b
        call    nt_class_is_int
        jr      z, nt_eq_no
nt_eq_s_b:
        ld      a, (nt_class_b)
        cp      T_SINGLE
        jr      z, nt_eq_s_go
        ld      (nt_class_a), a
        call    nt_class_is_int
        jr      z, nt_eq_no
nt_eq_s_go:
        ld      hl, (nt_val_a)
        call    nt_val_to_fac
        ld      hl, (nt_val_b)
        call    nt_val_to_farg
        call    nt_fp_cmp
        or      a
        jr      z, nt_eq_yes
        jr      nt_eq_no
        ENDIF
nt_eq_ident:
        ld      hl, (nt_val_a)
        ld      de, (nt_val_b)
        or      a
        sbc     hl, de
        jr      z, nt_eq_yes
nt_eq_no:
        or      a
        ret
nt_eq_yes:
        scf
        ret

; ---- arithmetic ----
; nt_scan_args: hl = args list -> (nt_count),
; (nt_any_single).  Validates the list shape and that
; every element is a number: Char/other E_TYPE,
; BCD/Double E_BIG.
nt_scan_args:
        ld      (nt_iter), hl
        xor     a
        ld      (nt_count), a
        ld      (nt_any_single), a
nt_sa_l:
        ld      hl, (nt_iter)
        call    nt_class
        or      a
        ret     z                       ; nil: done
        cp      3
        jp      nz, nt_throw_type       ; improper list
        ld      hl, (nt_iter)
        call    car_hl
        ld      (nt_cur), hl
        call    nt_class
        ld      (nt_class_a), a
        cp      T_SINGLE
        jr      z, nt_sa_single
        cp      T_BCD
        jp      z, nt_throw_big
        cp      T_DOUBLE
        jp      z, nt_throw_big
        call    nt_class_is_int
        jp      z, nt_throw_type
        jr      nt_sa_next
nt_sa_single:
        ld      a, 1
        ld      (nt_any_single), a
nt_sa_next:
        ld      a, (nt_count)
        cp      255
        jr      z, nt_sa_adv            ; saturate: arity
        inc     a                       ; checks stay correct
        ld      (nt_count), a
nt_sa_adv:
        ld      hl, (nt_iter)
        call    cdr_hl
        ld      (nt_iter), hl
        jr      nt_sa_l

; nt_next: hl = next arg from (nt_args) iteration;
; (nt_iter) advances.  Caller guarantees an arg remains.
nt_next:
        ld      hl, (nt_iter)
        push    hl
        call    cdr_hl
        ld      (nt_iter), hl
        pop     hl
        jp      car_hl

; num_arith: a = op, hl = args list -> hl = value.
num_arith:
        ld      (nt_op), a
        ld      (nt_args), hl
        cp      13
        jp      nc, nt_throw_type
        call    nt_scan_args
        ld      hl, (nt_args)
        ld      (nt_iter), hl
        ld      a, (nt_op)
        cp      11
        jp      z, nt_ar_zero
        cp      12
        jp      z, nt_ar_abs
        cp      6
        jp      nc, nt_ar_cmp           ; 6..10 comparisons
        cp      4
        jr      nc, nt_ar_qr            ; 4/5 quotient/remainder
        ; + - * / arity
        cp      1
        jr      z, nt_ar_need1          ; -
        cp      3
        jr      z, nt_ar_need1          ; /
        jr      nt_ar_fold              ; + *
nt_ar_need1:
        ld      a, (nt_count)
        or      a
        jp      z, nt_throw_arity
        jr      nt_ar_fold
nt_ar_qr:
        ld      a, (nt_count)
        cp      2
        jp      nz, nt_throw_arity
        ld      a, (nt_any_single)
        or      a
        jp      nz, nt_throw_type       ; integer-only ops
        call    nt_next
        call    nt_load_a
        call    nt_next
        call    nt_load_b
        call    nt_divmod_ab
        ld      a, (nt_op)
        cp      5
        jr      z, nt_ar_rem
        call    nt_t_to_a
        jp      nt_norm_a
nt_ar_rem:
        call    nt_r_to_a
        jp      nt_norm_a

; + - * / fold: FP path if any Single or op is /.
nt_ar_fold:
        ld      a, (nt_any_single)
        or      a
        jp      nz, nt_ar_fp
        ld      a, (nt_op)
        cp      3
        jp      z, nt_ar_fp
        ; integer fold
        cp      0
        jr      z, nt_ar_iadd
        cp      2
        jp      z, nt_ar_imul
        ; integer -
        call    nt_next
        call    nt_load_a
        ld      a, (nt_count)
        cp      1
        jr      z, nt_ar_ineg
nt_ar_isub_l:
        ld      hl, (nt_iter)
        ld      a, h
        or      l
        jp      z, nt_norm_a
        call    nt_next
        call    nt_load_b
        ld      a, (nt_b + 1)
        or      a
        jr      z, nt_ar_isub_go
        ld      a, (nt_b)
        xor     1
        ld      (nt_b), a
nt_ar_isub_go:
        call    nt_add_ab
        call    nt_t_to_a
        jr      nt_ar_isub_l
nt_ar_ineg:
        ld      a, (nt_a + 1)
        or      a
        jp      z, nt_norm_a
        ld      a, (nt_a)
        xor     1
        ld      (nt_a), a
        jp      nt_norm_a
nt_ar_iadd:
        ld      ix, nt_a
        call    nt_zero_buf
nt_ar_iadd_l:
        ld      hl, (nt_iter)
        ld      a, h
        or      l
        jp      z, nt_norm_a
        call    nt_next
        call    nt_load_b
        call    nt_add_ab
        call    nt_t_to_a
        jr      nt_ar_iadd_l
nt_ar_imul:
        ld      ix, nt_a
        call    nt_zero_buf
        ld      a, 1
        ld      (nt_a + 1), a
        ld      (nt_a + 2), a
nt_ar_imul_l:
        ld      hl, (nt_iter)
        ld      a, h
        or      l
        jp      z, nt_norm_a
        call    nt_next
        call    nt_load_b
        call    nt_mul_ab
        call    nt_t_to_a
        jr      nt_ar_imul_l

nt_ar_fp:
        IF      DEFINED NUM_NO_SINGLE
        jp      nt_throw_big
        ELSE
        ld      a, (nt_op)
        cp      0
        jp      z, nt_ar_fadd
        cp      2
        jp      z, nt_ar_fmul
        ; - or /: first operand into FAC
        call    nt_next
        call    nt_val_to_fac
        ld      a, (nt_count)
        cp      1
        jr      z, nt_ar_fone
nt_ar_fsub_l:
        ld      hl, (nt_iter)
        ld      a, h
        or      l
        jp      z, nt_mk_single_fac
        call    nt_next
        call    nt_val_to_farg
        ld      a, (nt_op)
        cp      3
        jr      z, nt_ar_fdiv
        call    nt_fp_sub
        jr      nt_ar_fchk
nt_ar_fdiv:
        call    nt_fp_div
nt_ar_fchk:
        jp      c, nt_throw_big
        jr      nt_ar_fsub_l
nt_ar_fone:
        ld      a, (nt_op)
        cp      3
        jr      z, nt_ar_frecip
        call    nt_fp_neg
        jp      nt_mk_single_fac
nt_ar_frecip:
        ld      hl, nt_fac
        ld      de, nt_farg
        ld      bc, 5
        ldir
        call    nt_fp_one
        call    nt_fp_div
        jp      c, nt_throw_big
        jp      nt_mk_single_fac
nt_ar_fadd:
        call    nt_fp_zero
nt_ar_fadd_l:
        ld      hl, (nt_iter)
        ld      a, h
        or      l
        jp      z, nt_mk_single_fac
        call    nt_next
        call    nt_val_to_farg
        call    nt_fp_add
        jp      c, nt_throw_big
        jr      nt_ar_fadd_l
nt_ar_fmul:
        call    nt_fp_one
nt_ar_fmul_l:
        ld      hl, (nt_iter)
        ld      a, h
        or      l
        jp      z, nt_mk_single_fac
        call    nt_next
        call    nt_val_to_farg
        call    nt_fp_mul
        jp      c, nt_throw_big
        jr      nt_ar_fmul_l
        ENDIF

; comparisons 6..10: chain over args; 0/1 args -> #t.
nt_ar_cmp:
        ld      a, (nt_count)           ; cmp_args frame is
                                        ; discarded by
                                        ; cmp_del itself
        cp      2
        jp      c, nt_ret_true
        call    nt_next
        ld      (nt_prev), hl
nt_ar_cmp_l:
        ld      hl, (nt_iter)
        ld      a, h
        or      l
        jp      z, nt_ret_true
        call    nt_next
        ld      (nt_cur), hl
        ld      a, (nt_any_single)
        or      a
        jr      nz, nt_ar_cmp_fp
        ld      hl, (nt_prev)
        call    nt_load_a
        ld      hl, (nt_cur)
        call    nt_load_b
        call    nt_cmp_ab               ; a = -1/0/+1
        jr      nt_ar_cmp_chk
nt_ar_cmp_fp:
        IF      DEFINED NUM_NO_SINGLE
        jp      nt_throw_big
        ELSE
        ld      hl, (nt_prev)
        call    nt_val_to_fac
        ld      hl, (nt_cur)
        call    nt_val_to_farg
        call    nt_fp_cmp
        ENDIF
nt_ar_cmp_chk:
        ld      (nt_cmp_r), a
        ld      a, (nt_op)
        cp      6
        jr      z, nt_ar_cmp_eq
        cp      7
        jr      z, nt_ar_cmp_lt
        cp      8
        jr      z, nt_ar_cmp_gt
        cp      9
        jr      z, nt_ar_cmp_le
        ; >= : r != -1
        ld      a, (nt_cmp_r)
        cp      -1
        jp      z, nt_ret_false
        jr      nt_ar_cmp_adv
nt_ar_cmp_eq:
        ld      a, (nt_cmp_r)
        or      a
        jp      nz, nt_ret_false
        jr      nt_ar_cmp_adv
nt_ar_cmp_lt:
        ld      a, (nt_cmp_r)
        cp      -1
        jp      nz, nt_ret_false
        jr      nt_ar_cmp_adv
nt_ar_cmp_gt:
        ld      a, (nt_cmp_r)
        cp      1
        jp      nz, nt_ret_false
        jr      nt_ar_cmp_adv
nt_ar_cmp_le:
        ld      a, (nt_cmp_r)
        cp      1
        jp      z, nt_ret_false
nt_ar_cmp_adv:
        ld      hl, (nt_cur)
        ld      (nt_prev), hl
        jp      nt_ar_cmp_l

nt_ar_zero:
        ld      a, (nt_count)
        cp      1
        jp      nz, nt_throw_arity
        call    nt_next
        ld      (nt_cur), hl
        call    nt_class
        cp      T_SINGLE
        jr      z, nt_ar_zero_fp
        ld      hl, (nt_cur)
        call    nt_load_a
        ld      a, (nt_a + 1)
        or      a
        jp      z, nt_ret_true
        jp      nt_ret_false
nt_ar_zero_fp:
        IF      DEFINED NUM_NO_SINGLE
        jp      nt_throw_big
        ELSE
        ld      hl, (nt_cur)
        ld      a, (hl)                  ; FP5 exponent byte
        or      a
        jp      z, nt_ret_true
        jp      nt_ret_false
        ENDIF

nt_ar_abs:
        ld      a, (nt_count)
        cp      1
        jp      nz, nt_throw_arity
        call    nt_next
        ld      (nt_cur), hl
        call    nt_class
        cp      T_SINGLE
        jr      z, nt_ar_abs_fp
        ld      hl, (nt_cur)
        call    nt_load_a
        xor     a
        ld      (nt_a), a
        jp      nt_norm_a
nt_ar_abs_fp:
        IF      DEFINED NUM_NO_SINGLE
        jp      nt_throw_big
        ELSE
        ld      hl, (nt_cur)
        ld      de, nt_fac
        ld      bc, 5
        ldir
        call    nt_fp_abs
        jp      nt_mk_single_fac
        ENDIF

; ---- reader ----
; nt_p_peek: a = byte at (nt_p_idx), carry set at end.
; Preserves bc/de.
nt_p_peek:
        push    bc
        push    de
        ld      hl, (nt_p_len)
        ld      de, (nt_p_idx)
        or      a
        sbc     hl, de
        jr      z, nt_pp_end
        jr      c, nt_pp_end
        ld      hl, (nt_p_ptr)
        add     hl, de
        ld      a, (hl)
        pop     de
        pop     bc
        or      a
        ret
nt_pp_end:
        pop     de
        pop     bc
        scf
        ret

; nt_p_adv: idx++.
nt_p_adv:
        ld      hl, (nt_p_idx)
        inc     hl
        ld      (nt_p_idx), hl
        ret

; nt_is_digit: a = char -> carry iff '0'..'9' (a kept).
nt_is_digit:
        cp      '0'
        jr      c, nt_id_no
        cp      '9' + 1
        jr      nc, nt_id_no
        scf
        ret
nt_id_no:
        or      a
        ret

; num_parse: hl = ptr, de = len -> carry = not a number,
; else hl = value.
num_parse:
        ld      (nt_p_ptr), hl
        ld      (nt_p_len), de
        ld      a, d
        or      e
        jp      z, nt_p_no
        ld      a, (hl)
        cp      '#'
        jp      z, nt_p_hash
        ld      hl, 0
        ld      (nt_p_idx), hl
        xor     a
        ld      (nt_p_sign), a
        ld      (nt_p_single), a
        call    nt_p_peek
        cp      '-'
        jr      nz, nt_p_look
        ld      a, 1
        ld      (nt_p_sign), a
        call    nt_p_adv
nt_p_look:
        call    nt_p_peek
        jr      c, nt_p_no              ; "-" alone: symbol
        call    nt_is_digit
        jr      c, nt_p_scan
        cp      '.'
        jr      nz, nt_p_no
        call    nt_p_adv               ; '.' must precede digit
        call    nt_p_peek
        jr      c, nt_p_no
        call    nt_is_digit
        jr      nc, nt_p_no
        ; rewind to just after the sign
        ld      hl, 0
        ld      a, (nt_p_sign)
        or      a
        jr      z, nt_p_rew
        inc     hl
nt_p_rew:
        ld      (nt_p_idx), hl
        jr      nt_p_scan
nt_p_no:
        scf
        ret

; Scan and validate the token; numeric-looking but
; malformed throws E_READ.
nt_p_scan:
        xor     a
        ld      (nt_p_infrac), a
        ld      (nt_p_sig1), a          ; 0 = none yet (digit+1)
        ld      (nt_p_sig2), a
        ld      (nt_p_sigfrac), a
        ld      hl, 0
        ld      (nt_p_expv), hl
        ld      (nt_p_pos), hl
        ld      (nt_p_intn), hl
        ld      (nt_p_fracn), hl
        ; integer part digits
nt_p_int_l:
        call    nt_p_peek
        jr      c, nt_p_dot
        call    nt_is_digit
        jr      nc, nt_p_dot
        call    nt_p_sig_digit          ; a = digit char
        call    nt_p_adv
        ld      hl, (nt_p_intn)
        inc     hl
        ld      (nt_p_intn), hl
        ld      hl, (nt_p_pos)
        inc     hl
        ld      (nt_p_pos), hl
        jr      nt_p_int_l
nt_p_dot:
        call    nt_p_peek
        jr      c, nt_p_exp_chk
        cp      '.'
        jr      nz, nt_p_exp_chk
        ld      a, 1
        ld      (nt_p_single), a
        call    nt_p_adv
        ld      hl, 0
        ld      (nt_p_pos), hl
nt_p_frac_l:
        call    nt_p_peek
        jr      c, nt_p_exp_chk
        call    nt_is_digit
        jr      nc, nt_p_exp_chk
        ld      a, 1
        ld      (nt_p_infrac), a
        call    nt_p_peek
        call    nt_p_sig_digit
        xor     a
        ld      (nt_p_infrac), a
        call    nt_p_adv
        ld      hl, (nt_p_fracn)
        inc     hl
        ld      (nt_p_fracn), hl
        ld      hl, (nt_p_pos)
        inc     hl
        ld      (nt_p_pos), hl
        jr      nt_p_frac_l
nt_p_exp_chk:
        call    nt_p_peek
        jp      c, nt_p_end_chk
        cp      'e'
        jr      z, nt_p_exp
        cp      'E'
        jp      nz, nt_p_end_chk
nt_p_exp:
        ld      a, 1
        ld      (nt_p_single), a
        call    nt_p_adv
        xor     a
        ld      (nt_p_expsign), a
        ld      (nt_p_expn), a
        call    nt_p_peek
        jp      c, nt_p_bad
        cp      '-'
        jr      z, nt_p_exp_neg
        cp      '+'
        jr      nz, nt_p_exp_l
        call    nt_p_adv
        jr      nt_p_exp_l
nt_p_exp_neg:
        ld      a, 1
        ld      (nt_p_expsign), a
        call    nt_p_adv
nt_p_exp_l:
        call    nt_p_peek
        jr      c, nt_p_exp_done
        call    nt_is_digit
        jr      nc, nt_p_exp_done
        sub     '0'
        ld      c, a
        ld      hl, (nt_p_expv)
        ld      de, 100
        or      a
        sbc     hl, de
        jr      nc, nt_p_exp_cap         ; keep capped at >=100
        ld      hl, (nt_p_expv)
        add     hl, hl
        ld      d, h
        ld      e, l
        add     hl, hl
        add     hl, hl
        add     hl, de                  ; exp*10
        ld      e, c
        ld      d, 0
        add     hl, de
        ld      (nt_p_expv), hl
nt_p_exp_cap:
        call    nt_p_adv
        ld      hl, nt_p_expn
        inc     (hl)
        jr      nt_p_exp_l
nt_p_exp_done:
        ld      a, (nt_p_expn)
        or      a
        jr      z, nt_p_bad
nt_p_end_chk:
        ld      hl, (nt_p_idx)
        ld      de, (nt_p_len)
        or      a
        sbc     hl, de
        jr      nz, nt_p_bad             ; trailing junk
        ld      a, (nt_p_single)
        or      a
        jp      nz, nt_p_mk_single
        jp      nt_p_mk_int
nt_p_bad:
        jp      nt_throw_read

; nt_p_sig_digit: a = digit char; record first two
; significant digits and the first one's position.
nt_p_sig_digit:
        sub     '0'
        or      a
        ret     z
        ld      c, a
        ld      a, (nt_p_sig1)
        or      a
        jr      nz, nt_p_sig_2
        ld      a, c
        inc     a
        ld      (nt_p_sig1), a
        ld      hl, (nt_p_pos)
        ld      (nt_p_sigpos), hl
        ld      a, (nt_p_infrac)
        ld      (nt_p_sigfrac), a
        ret
nt_p_sig_2:
        ld      a, (nt_p_sig2)
        or      a
        ret     nz
        ld      a, c
        inc     a
        ld      (nt_p_sig2), a
        ret

; Integer literal: re-walk the digits into nt_a.
nt_p_mk_int:
        ld      ix, nt_a
        call    nt_zero_buf
        ld      a, 10
        ld      (nt_m), a
        ld      hl, (nt_p_ptr)
        ld      a, (nt_p_sign)
        or      a
        jr      z, nt_pi_go
        inc     hl
nt_pi_go:
        ld      (nt_p_cur), hl
        ld      hl, (nt_p_len)
        ld      a, (nt_p_sign)
        or      a
        jr      z, nt_pi_len
        dec     hl
nt_pi_len:
        ld      (nt_p_leftw), hl
nt_pi_l:
        ld      hl, (nt_p_leftw)
        ld      a, h
        or      l
        jr      z, nt_pi_done
        ld      hl, (nt_p_cur)
        ld      a, (hl)
        inc     hl
        ld      (nt_p_cur), hl
        sub     '0'
        ld      (nt_d), a
        call    nt_mul_small_add
        ld      hl, (nt_p_leftw)
        dec     hl
        ld      (nt_p_leftw), hl
        jr      nt_pi_l
nt_pi_done:
        ld      a, (nt_p_sign)
        ld      (nt_a), a
        ld      ix, nt_a
        call    nt_trim                 ; -0 -> 0
        call    nt_norm_a
        or      a                       ; carry clear: a number
        ret

; Single literal: range-check, copy token, FP-parse.
nt_p_mk_single:
        IF      DEFINED NUM_NO_SINGLE
        jp      nt_throw_big
        ELSE
        ; decimal magnitude estimate: total = E10 + exp
        ld      a, (nt_p_sig1)
        or      a
        jp      z, nt_ps_zero           ; 0.0...eanything
        ld      a, (nt_p_sigfrac)
        or      a
        jr      nz, nt_ps_efrac
        ld      hl, (nt_p_intn)
        dec     hl
        ld      de, (nt_p_sigpos)
        or      a
        sbc     hl, de                  ; E10 = intn-1-sigpos
        jr      nt_ps_total
nt_ps_efrac:
        ld      hl, (nt_p_sigpos)
        inc     hl
        ld      a, l
        cpl
        ld      l, a
        ld      a, h
        cpl
        ld      h, a
        inc     hl                      ; E10 = -(sigpos+1)
nt_ps_total:
        ld      de, (nt_p_expv)
        ld      a, (nt_p_expsign)
        or      a
        jr      z, nt_ps_add
        ld      a, e
        cpl
        ld      e, a
        ld      a, d
        cpl
        ld      d, a
        inc     de
nt_ps_add:
        add     hl, de                  ; hl = total exponent
        ld      (nt_p_total), hl
        ld      de, 39
        or      a
        sbc     hl, de
        bit     7, h
        jp      z, nt_throw_big         ; total >= 39 (signed)
        ld      hl, (nt_p_total)
        ld      de, 38
        or      a
        sbc     hl, de
        jr      nz, nt_ps_low
        ; total == 38: leading digits must stay < 3.5
        ; (FP5 max is about 3.4e38, exponent byte 255)
        ld      a, (nt_p_sig1)
        dec     a                       ; digit value
        cp      4
        jp      nc, nt_throw_big
        cp      3
        jr      nz, nt_ps_low
        ld      a, (nt_p_sig2)
        or      a
        jr      z, nt_ps_low
        dec     a
        cp      5
        jp      nc, nt_throw_big
nt_ps_low:
        ld      hl, (nt_p_total)
        ld      de, 40
        add     hl, de
        bit     7, h
        jp      nz, nt_throw_big        ; total < -40 (signed)
        ; copy token to nt_strbuf + NUL
        ld      hl, (nt_p_len)
        ld      de, 96
        or      a
        sbc     hl, de
        jp      nc, nt_throw_big        ; token too long
        ld      hl, (nt_p_ptr)
        ld      de, nt_strbuf
        ld      bc, (nt_p_len)
        ld      a, b
        or      c
        jr      z, nt_ps_nul
        ldir
nt_ps_nul:
        xor     a
        ld      (de), a
        ld      hl, nt_strbuf
        call    nt_fp_parse
        jp      c, nt_throw_read
        ld      a, (nt_fac)
        or      a
        jp      z, nt_throw_big         ; underflow to zero
        call    nt_mk_single_fac
        or      a
        ret
nt_ps_zero:
        call    nt_fp_zero
        call    nt_mk_single_fac
        or      a
        ret
        ENDIF

; #x... and #\... forms.
nt_p_hash:
        ld      hl, (nt_p_len)
        ld      de, 2
        or      a
        sbc     hl, de
        jp      c, nt_p_no              ; "#" alone: symbol
        ld      hl, (nt_p_ptr)
        inc     hl
        ld      a, (hl)
        cp      'x'
        jr      z, nt_p_hex
        cp      'X'
        jr      z, nt_p_hex
        cp      05ch
        jp      z, nt_p_char
        jp      nt_p_no                 ; other #..: not ours

nt_p_hex:
        ld      hl, (nt_p_len)
        ld      de, 3
        or      a
        sbc     hl, de
        jp      c, nt_throw_read        ; "#x" alone
        ld      ix, nt_a
        call    nt_zero_buf
        ld      a, 16
        ld      (nt_m), a
        ld      hl, (nt_p_ptr)
        inc     hl
        inc     hl
        ld      (nt_p_cur), hl
        ld      hl, (nt_p_len)
        dec     hl
        dec     hl
        ld      (nt_p_leftw), hl
nt_ph_l:
        ld      hl, (nt_p_leftw)
        ld      a, h
        or      l
        jr      z, nt_ph_done
        ld      hl, (nt_p_cur)
        ld      a, (hl)
        inc     hl
        ld      (nt_p_cur), hl
        call    nt_hex_val              ; a = 0..15, carry = bad
        jp      c, nt_throw_read
        ld      (nt_d), a
        call    nt_mul_small_add
        ld      hl, (nt_p_leftw)
        dec     hl
        ld      (nt_p_leftw), hl
        jr      nt_ph_l
nt_ph_done:
        ld      a, (nt_a + 1)
        cp      3
        jr      c, nt_ph_word
        cp      5
        jr      c, nt_ph_long
        ld      a, T_BIGINT
        jr      nt_ph_mk
nt_ph_word:
        ld      a, T_WORD
        jr      nt_ph_mk
nt_ph_long:
        ld      a, T_LONG
nt_ph_mk:
        ld      ix, nt_a
        call    nt_mk_forced
        or      a
        ret

; nt_hex_val: a = char -> a = 0..15, carry set if not hex.
nt_hex_val:
        cp      '0'
        jr      c, nt_hv_no
        cp      '9' + 1
        jr      c, nt_hv_digit
        cp      'a'
        jr      c, nt_hv_up
        cp      'f' + 1
        jr      nc, nt_hv_no
        sub     'a' - 10
        or      a
        ret
nt_hv_up:
        cp      'A'
        jr      c, nt_hv_no
        cp      'F' + 1
        jr      nc, nt_hv_no
        sub     'A' - 10
        or      a
        ret
nt_hv_digit:
        sub     '0'
        or      a
        ret
nt_hv_no:
        scf
        ret

nt_p_char:
        ld      hl, (nt_p_len)
        ld      de, 3
        or      a
        sbc     hl, de
        jp      c, nt_throw_read        ; "#\" alone
        jr      nz, nt_pc_name
        ld      hl, (nt_p_ptr)          ; single char
        inc     hl
        inc     hl
        ld      l, (hl)
        ld      h, 0
        call    nt_mk_char
        or      a
        ret
nt_pc_name:
        ; #\uXXXX ?
        ld      hl, (nt_p_len)
        ld      de, 7
        or      a
        sbc     hl, de
        jr      nz, nt_pc_names
        ld      hl, (nt_p_ptr)
        inc     hl
        inc     hl
        ld      a, (hl)
        cp      'u'
        jr      nz, nt_pc_names
        inc     hl
        ld      (nt_p_cur), hl
        ld      hl, 0
        ld      (nt_char_code), hl
        ld      b, 4
nt_pc_ul:
        push    bc
        ld      hl, (nt_p_cur)
        ld      a, (hl)
        inc     hl
        ld      (nt_p_cur), hl
        call    nt_hex_val
        jp      c, nt_throw_read
        ld      hl, (nt_char_code)
        add     hl, hl
        add     hl, hl
        add     hl, hl
        add     hl, hl
        ld      e, a
        ld      d, 0
        add     hl, de
        ld      (nt_char_code), hl
        pop     bc
        djnz    nt_pc_ul
        ld      hl, (nt_char_code)
        call    nt_mk_char
        or      a
        ret
nt_pc_names:
        ld      hl, nt_name_space
        ld      de, 32
        call    nt_p_name_eq
        jr      nc, nt_pc_mk
        ld      hl, nt_name_newline
        ld      de, 10
        call    nt_p_name_eq
        jr      nc, nt_pc_mk
        ld      hl, nt_name_tab
        ld      de, 9
        call    nt_p_name_eq
        jr      nc, nt_pc_mk
        ld      hl, nt_name_return
        ld      de, 13
        call    nt_p_name_eq
        jr      nc, nt_pc_mk
        jp      nt_throw_read
nt_pc_mk:
        ex      de, hl
        call    nt_mk_char
        or      a
        ret

; nt_p_name_eq: hl = name (NUL-term), de = code ->
; carry clear (and de = code) iff token[2..] equals the
; name, case-insensitively.
nt_p_name_eq:
        ld      (nt_p_name), hl
        ld      (nt_p_code), de
        ld      hl, (nt_p_ptr)
        inc     hl
        inc     hl
        ld      (nt_p_cur), hl
        ld      hl, (nt_p_len)
        dec     hl
        dec     hl
        ld      (nt_p_leftw), hl
nt_pn_l:
        ld      hl, (nt_p_name)
        ld      a, (hl)
        or      a
        jr      z, nt_pn_end
        ld      hl, (nt_p_leftw)
        ld      a, h
        or      l
        jr      z, nt_pn_no
        ld      hl, (nt_p_cur)
        ld      a, (hl)
        cp      'A'
        jr      c, nt_pn_cmp
        cp      'Z' + 1
        jr      nc, nt_pn_cmp
        add     a, 32                   ; fold to lower case
nt_pn_cmp:
        ld      hl, (nt_p_name)
        cp      (hl)
        jr      nz, nt_pn_no
        inc     hl
        ld      (nt_p_name), hl
        ld      hl, (nt_p_cur)
        inc     hl
        ld      (nt_p_cur), hl
        ld      hl, (nt_p_leftw)
        dec     hl
        ld      (nt_p_leftw), hl
        jr      nt_pn_l
nt_pn_end:
        ld      hl, (nt_p_leftw)
        ld      a, h
        or      l
        jr      nz, nt_pn_no
        ld      de, (nt_p_code)
        or      a
        ret
nt_pn_no:
        scf
        ret

; ---------------------------------------------------------------
; FP5 package: minimal subset of src/awkfp.inc (itself
; extracted from YAHBI ybfp.inc/ybfp2.inc), copied in
; with every label renamed to the nt_ prefix.  FAC is
; nt_fac, second operand nt_farg; binary ops compute
; nt_fac := nt_fac <op> nt_farg, carry set on overflow.
; Format: 5 bytes big-endian, exponent byte (0 = zero),
; sign bit plus 31-bit fraction,
; value = (-1)^s * (1 + M/2^31) * 2^(E-128).
; ---------------------------------------------------------------
        IF      DEFINED NUM_NO_SINGLE
        ELSE
nt_fp_ld_fac:                      ; FAC <- (HL)
        ld      de, nt_fac
        ld      bc, 5
        ldir
        ret
nt_fp_ld_arg:                      ; nt_farg <- (HL)
        ld      de, nt_farg
        ld      bc, 5
        ldir
        ret
nt_fp_zero:
        xor     a
        ld      (nt_fac), a
        ret
nt_fp_one:
        ld      hl, nt_fp_c_one
        jr      nt_fp_ld_fac
nt_fp_neg:
        ld      a, (nt_fac)
        or      a
        ret     z
        ld      a, (nt_fac + 1)
        xor     080h
        ld      (nt_fac + 1), a
        ret
nt_fp_abs:
        ld      a, (nt_fac + 1)
        and     07fh
        ld      (nt_fac + 1), a
        ret
nt_fp_sign:                        ; A = -1/0/+1
        ld      a, (nt_fac)
        or      a
        ret     z
        ld      a, (nt_fac + 1)
        and     080h
        ld      a, 1
        ret     z
        ld      a, -1
        ret

; ---- unpack / pack ----
nt_unpack_fac:                     ; nt_fsign/nt_fexp/nt_fman <- FAC
        ld      a, (nt_fac)
        ld      (nt_fexp), a
        or      a
        jr      z, nt_uf_zero
        ld      a, (nt_fac + 1)
        ld      (nt_fsign), a
        and     07fh
        or      080h
        ld      (nt_fman), a
        ld      a, (nt_fac + 2)
        ld      (nt_fman + 1), a
        ld      a, (nt_fac + 3)
        ld      (nt_fman + 2), a
        ld      a, (nt_fac + 4)
        ld      (nt_fman + 3), a
        xor     a
        ld      (nt_fman + 4), a
        ret
nt_uf_zero:
        ld      hl, nt_fman
        ld      b, 5
        xor     a
nt_uf_zl:  ld      (hl), a
        inc     hl
        djnz    nt_uf_zl
        ld      (nt_fsign), a
        ret
nt_unpack_arg:                     ; nt_asign/nt_aexp/nt_aman <- nt_farg
        ld      a, (nt_farg)
        ld      (nt_aexp), a
        or      a
        jr      z, nt_ua_zero
        ld      a, (nt_farg + 1)
        ld      (nt_asign), a
        and     07fh
        or      080h
        ld      (nt_aman), a
        ld      a, (nt_farg + 2)
        ld      (nt_aman + 1), a
        ld      a, (nt_farg + 3)
        ld      (nt_aman + 2), a
        ld      a, (nt_farg + 4)
        ld      (nt_aman + 3), a
        xor     a
        ld      (nt_aman + 4), a
        ret
nt_ua_zero:
        ld      hl, nt_aman
        ld      b, 5
        xor     a
nt_ua_zl:  ld      (hl), a
        inc     hl
        djnz    nt_ua_zl
        ld      (nt_asign), a
        ret
; nt_pack_fac: FAC <- nt_fsign/nt_fexp/nt_fman (normalise + round).
; Carry set on overflow.
nt_pack_fac:
        ld      a, (nt_fexp)
        or      a
        jp      z, nt_pf_zero
        ld      a, (nt_fman)
        ld      b, a
        ld      a, (nt_fman + 1)
        or      b
        ld      b, a
        ld      a, (nt_fman + 2)
        or      b
        ld      b, a
        ld      a, (nt_fman + 3)
        or      b
        ld      b, a
        ld      a, (nt_fman + 4)
        or      b
        jp      z, nt_pf_zero
nt_pf_nrm:
        ld      a, (nt_fman)
        and     080h
        jr      nz, nt_pf_rnd
        call    nt_fman_shl
        ld      a, (nt_fexp)
        dec     a
        ld      (nt_fexp), a
        jr      nz, nt_pf_nrm
        jp      nt_pf_zero
nt_pf_rnd:
        ld      a, (nt_fman + 4)
        cp      080h
        jr      c, nt_pf_pack
        ld      hl, nt_fman + 3
        call    nt_man_inc
        jr      nc, nt_pf_pack
        ld      a, 080h
        ld      (nt_fman), a
        xor     a
        ld      (nt_fman + 1), a
        ld      (nt_fman + 2), a
        ld      (nt_fman + 3), a
        ld      a, (nt_fexp)
        inc     a
        ld      (nt_fexp), a
        jr      z, nt_pf_ovf
nt_pf_pack:
        ld      a, (nt_fexp)
        ld      (nt_fac), a
        ld      a, (nt_fman)
        and     07fh
        ld      b, a
        ld      a, (nt_fsign)
        and     080h
        or      b
        ld      (nt_fac + 1), a
        ld      a, (nt_fman + 1)
        ld      (nt_fac + 2), a
        ld      a, (nt_fman + 2)
        ld      (nt_fac + 3), a
        ld      a, (nt_fman + 3)
        ld      (nt_fac + 4), a
        or      a
        ret
nt_pf_zero:
        xor     a
        ld      (nt_fac), a
        ld      (nt_fac + 1), a
        or      a
        ret
nt_pf_ovf:
        scf
        ret
nt_fman_shl:                       ; nt_fman (5B) <<= 1
        ld      hl, nt_fman + 4
        ld      b, 5
        or      a
nt_fsl_l:  rl      (hl)
        dec     hl
        djnz    nt_fsl_l
        ret
nt_fman_shr:                       ; nt_fman (5B) >>= 1
        ld      hl, nt_fman
        ld      b, 5
        or      a
nt_fsr_l:  rr      (hl)
        inc     hl
        djnz    nt_fsr_l
        ret
nt_fman_shrc:                      ; nt_fman (5B) >>= 1 through
        ld      hl, nt_fman        ; carry (carry-in at top)
        ld      b, 5
nt_fsr_cl: rr      (hl)
        inc     hl
        djnz    nt_fsr_cl
        ret
nt_aman_shr:                       ; nt_aman (5B) >>= 1
        ld      hl, nt_aman
        ld      b, 5
        or      a
nt_asr_l:  rr      (hl)
        inc     hl
        djnz    nt_asr_l
        ret
nt_man_inc:                        ; ++(4 bytes ending at (HL))
        ld      b, 4            ; carry out in carry
nt_mi_l:   inc     (hl)
        ret     nz
        dec     hl
        djnz    nt_mi_l
        scf
        ret

; ---- compare ----
; nt_fp_cmp: A = -1/0/+1 for FAC vs nt_farg
nt_fp_cmp:
        ld      a, (nt_fac)
        or      a
        jr      nz, nt_fc_nz1
        ld      a, (nt_farg)
        or      a
        ret     z
        ld      a, (nt_farg + 1)
        and     080h
        ld      a, -1
        ret     z
        ld      a, 1
        ret
nt_fc_nz1:
        ld      a, (nt_farg)
        or      a
        jr      nz, nt_fc_nz2
        jp      nt_fp_sign
nt_fc_nz2:
        ld      a, (nt_farg + 1)
        ld      b, a
        ld      a, (nt_fac + 1)
        xor     b
        and     080h
        jr      z, nt_fc_same
        jp      nt_fp_sign
nt_fc_same:
        ld      a, (nt_farg)
        ld      b, a
        ld      a, (nt_fac)
        cp      b
        jr      nz, nt_fc_mag
        ld      hl, nt_fac + 1
        ld      de, nt_farg + 1
        ld      b, 4
nt_fc_ml:  ld      a, (de)
        ld      c, a
        ld      a, (hl)
        cp      c
        jr      nz, nt_fc_mag2
        inc     hl
        inc     de
        djnz    nt_fc_ml
        xor     a
        ret
nt_fc_mag2:
        jr      c, nt_fc_less
        jr      nt_fc_gtr
nt_fc_mag:
        jr      c, nt_fc_less
nt_fc_gtr:
        ld      a, (nt_fac + 1)
        and     080h
        ld      a, 1
        ret     z
        ld      a, -1
        ret
nt_fc_less:
        ld      a, (nt_fac + 1)
        and     080h
        ld      a, -1
        ret     z
        ld      a, 1
        ret

; ---- add / sub ----
nt_fp_add:                         ; FAC = FAC + nt_farg
        ld      a, (nt_farg)
        or      a
        ret     z
        ld      a, (nt_fac)
        or      a
        jr      z, nt_fa_take
        call    nt_unpack_fac
        call    nt_unpack_arg
        ld      a, (nt_aexp)
        ld      b, a
        ld      a, (nt_fexp)
        sub     b                   ; nt_fexp - nt_aexp
        jr      z, nt_fa_aligned
        jr      c, nt_fa_shift_fac     ; nt_fexp < nt_aexp
        ; nt_fexp > nt_aexp: shift arg right by A
        cp      41
        jr      nc, nt_fa_retfac       ; arg vanishes
        ld      c, a
nt_fa_sa:  call    nt_aman_shr
        dec     c
        jr      nz, nt_fa_sa
        jr      nt_fa_aligned
nt_fa_shift_fac:
        neg
        cp      41
        jr      nc, nt_fa_take2        ; nt_fac vanishes
        ld      c, a
        ld      a, (nt_aexp)
        ld      (nt_fexp), a
nt_fa_sf:  call    nt_fman_shr
        dec     c
        jr      nz, nt_fa_sf
        jr      nt_fa_aligned
nt_fa_retfac:
        call    nt_pack_fac_keep       ; FAC unchanged (repack
        ret                         ; not needed: just return)
nt_fa_take2:
nt_fa_take:
        ld      hl, nt_farg
        jp      nt_fp_ld_fac
nt_fa_aligned:
        ld      a, (nt_fsign)
        ld      b, a
        ld      a, (nt_asign)
        xor     b
        and     080h
        jr      nz, nt_fa_submag
        ld      hl, nt_fman + 4
        ld      de, nt_aman + 4
        ld      b, 5
        or      a
nt_fa_al:  ld      a, (de)
        adc     a, (hl)
        ld      (hl), a
        dec     hl
        dec     de
        djnz    nt_fa_al
        jp      nc, nt_fa_pack
        call    nt_fman_shrc           ; carry bit enters top
        ld      a, (nt_fexp)
        inc     a
        ld      (nt_fexp), a
        jp      z, nt_pf_ovf
        jr      nt_fa_pack
nt_fa_submag:
        call    nt_mag_cmp
        jr      nc, nt_fa_do_sub
        ld      a, (nt_asign)
        ld      (nt_fsign), a
        ld      hl, nt_fman
        ld      de, nt_aman
        ld      b, 5
nt_fa_swl: ld      a, (de)
        ld      c, (hl)
        ld      (hl), a
        ld      a, c
        ld      (de), a
        inc     hl
        inc     de
        djnz    nt_fa_swl
nt_fa_do_sub:
        ld      hl, nt_fman + 4
        ld      de, nt_aman + 4
        ld      b, 5
        or      a
nt_fa_sl:  ld      a, (de)
        ld      c, a
        ld      a, (hl)
        sbc     a, c
        ld      (hl), a
        dec     hl
        dec     de
        djnz    nt_fa_sl
nt_fa_pack:
        jp      nt_pack_fac
nt_pack_fac_keep:
        ret
nt_fp_sub:                         ; FAC = FAC - nt_farg
        ld      a, (nt_farg)
        or      a
        ret     z
        ld      a, (nt_farg + 1)
        xor     080h
        ld      (nt_farg + 1), a
        jp      nt_fp_add
nt_mag_cmp:                        ; carry if nt_fman < nt_aman (5B)
        ld      hl, nt_fman
        ld      de, nt_aman
        ld      b, 5
nt_mc_l:   ld      a, (de)
        ld      c, a
        ld      a, (hl)
        cp      c
        ret     nz
        inc     hl
        inc     de
        djnz    nt_mc_l
        or      a
        ret

; ---- multiply ----
nt_fp_mul:                         ; FAC = FAC * nt_farg
        ld      a, (nt_fac)
        or      a
        ret     z
        ld      a, (nt_farg)
        or      a
        jr      z, nt_fp_zero_j
        call    nt_unpack_fac
        call    nt_unpack_arg
        ld      a, (nt_fsign)
        ld      b, a
        ld      a, (nt_asign)
        xor     b
        ld      (nt_rsign), a
        ld      a, (nt_fexp)
        ld      b, a
        ld      a, (nt_aexp)
        add     a, b
        jr      c, nt_fm_carry
        sub     128
        jr      z, nt_fp_zero_j
        jr      c, nt_fp_zero_j
        ld      (nt_rexp), a
        jr      nt_fm_prod
nt_fm_carry:
        add     a, 128
        jr      c, nt_fm_ovf
        ld      (nt_rexp), a
        jr      nt_fm_prod
nt_fm_ovf:
        scf
        ret
nt_fp_zero_j:
        jp      nt_fp_zero
nt_fm_prod:
        ld      hl, nt_prod
        ld      b, 8
        xor     a
nt_fz_zl:  ld      (hl), a
        inc     hl
        djnz    nt_fz_zl
        xor     a
        ld      (nt_mb_i), a
nt_fm_il:  xor     a
        ld      (nt_mb_j), a
nt_fm_jl:  ld      a, (nt_mb_i)
        ld      e, a
        ld      d, 0
        ld      hl, nt_fman
        add     hl, de
        ld      a, (hl)
        ld      (nt_mb_x), a
        ld      a, (nt_mb_j)
        ld      e, a
        ld      d, 0
        ld      hl, nt_aman
        add     hl, de
        ld      a, (hl)
        ld      (nt_mb_y), a
        ld      a, (nt_mb_i)
        ld      b, a
        ld      a, (nt_mb_j)
        add     a, b
        ld      (nt_mb_p), a
        call    nt_mulbb_acc
        ld      a, (nt_mb_j)
        inc     a
        ld      (nt_mb_j), a
        cp      4
        jr      nz, nt_fm_jl
        ld      a, (nt_mb_i)
        inc     a
        ld      (nt_mb_i), a
        cp      4
        jr      nz, nt_fm_il
        ld      hl, nt_prod
        ld      de, nt_fman
        ld      bc, 5
        ldir
        ld      a, (nt_rexp)
        ld      (nt_fexp), a
        ld      a, (nt_rsign)
        ld      (nt_fsign), a
        ld      a, (nt_prod)
        cp      080h
        jr      nc, nt_fm_adj
        call    nt_fman_shl            ; m < 2: nt_fman = m * 2^39
        jr      nt_fm_pk
nt_fm_adj: ld      a, (nt_fexp)           ; m >= 2: nt_fman already
        inc     a                   ; (m/2) * 2^39, bump exp
        jp      z, nt_fm_ovf
        ld      (nt_fexp), a
nt_fm_pk:  jp      nt_pack_fac
; nt_mulbb_acc: nt_prod += (nt_mb_x * nt_mb_y) << ((6 - nt_mb_p) * 8)
nt_mulbb_acc:
        ld      a, (nt_mb_x)
        ld      c, a
        ld      a, (nt_mb_y)
        ld      e, c
        ld      d, 0                ; DE = x
        ld      hl, 0
        ld      b, 8
nt_mb_ml:  add     hl, hl
        add     a, a
        jr      nc, nt_mb_mn
        add     hl, de
nt_mb_mn:  djnz    nt_mb_ml
        ; HL = x*y; low byte -> nt_prod[p+1], high -> nt_prod[p]
        ld      a, (nt_mb_p)
        ld      e, a
        ld      d, 0
        ld      ix, nt_prod
        add     ix, de
        ld      a, (ix + 1)
        add     a, l
        ld      (ix + 1), a
        jr      nc, nt_mb_h
        inc     (ix + 0)
        jr      nz, nt_mb_h
        push    ix
        pop     hl
nt_mb_ca1: dec     hl
        inc     (hl)
        jr      z, nt_mb_ca1
nt_mb_h:   ld      a, (ix + 0)
        add     a, h
        ld      (ix + 0), a
        ret     nc
        push    ix
        pop     hl
nt_mb_ca2: dec     hl
        inc     (hl)
        jr      z, nt_mb_ca2
        ret

; ---- divide ----
nt_fp_div:                         ; FAC = FAC / nt_farg
        ld      a, (nt_farg)
        or      a
        jp      z, nt_err_div0
        ld      a, (nt_fac)
        or      a
        ret     z
        call    nt_unpack_fac
        call    nt_unpack_arg
        ld      a, (nt_fsign)
        ld      b, a
        ld      a, (nt_asign)
        xor     b
        ld      (nt_rsign), a
        ld      a, (nt_aexp)
        ld      b, a
        ld      a, (nt_fexp)
        sub     b
        jr      c, nt_fd_neg
        add     a, 128
        jr      c, nt_fd_ovf
        ld      (nt_rexp), a
        jr      nt_fd_go
nt_fd_neg:
        add     a, 128
        jr      c, nt_fd_ok
        jp      nt_fp_zero
nt_fd_ok:  ld      (nt_rexp), a
        jr      nt_fd_go
nt_fd_ovf:
        scf
        ret
nt_fd_go:
        xor     a
        ld      (nt_fd_phase), a
        ld      a, (nt_rexp)
        ld      (nt_fexp), a
        ; if nt_fman < nt_aman (32-bit), halve the divisor
        ; instead (shifting nt_fman left would lose its top
        ; bit) and compensate the exponent.
        call    nt_mag_cmp32
        jr      nc, nt_fd_div
        call    nt_aman_shr
        ld      a, (nt_fexp)
        dec     a
        ld      (nt_fexp), a
        ; fall through
nt_fd_div:
        ; remainder nt_rman = 0, nt_fman[0..3]; divisor = nt_aman.
        ; 40 rounds: nt_rman = (nt_rman<<1) | next bit of the
        ; dividend stream: the dividend's bits are nt_fman
        ; followed by zeros.  We hold the remaining
        ; dividend in nt_fman and shift it left each round,
        ; the bit leaving nt_fman enters nt_rman.
        ld      hl, nt_rman
        ld      b, 5
        xor     a
nt_fd_zr:  ld      (hl), a
        inc     hl
        djnz    nt_fd_zr
        ld      hl, nt_qman
        ld      b, 5
nt_fd_zq:  ld      (hl), a
        inc     hl
        djnz    nt_fd_zq
        ld      a, 40
        ld      (nt_mb_i), a
nt_fd_loop:
        ; shift nt_fman left, carry-out -> carry flag
        ld      hl, nt_fman + 4
        ld      b, 5
        or      a
nt_fd_fl:  rl      (hl)
        dec     hl
        djnz    nt_fd_fl
        ; shift nt_rman left through carry; the carry-out
        ; is bit 40 of the true remainder (nt_rman can reach
        ; 2*divisor-1, a 41-bit value)
        ld      hl, nt_rman + 4
        ld      b, 5
nt_fd_rl:  rl      (hl)
        dec     hl
        djnz    nt_fd_rl
        push    af                  ; save bit40 flag
        ; shift nt_qman left
        ld      hl, nt_qman + 4
        ld      b, 5
        or      a
nt_fd_ql:  rl      (hl)
        dec     hl
        djnz    nt_fd_ql
        pop     af
        jr      c, nt_fd_dosub         ; bit40 set: rem >= div
        ; if nt_rman >= nt_aman (as 40-bit with nt_aman[4]=0): sub
        call    nt_rman_cmp
        jr      c, nt_fd_nosub
nt_fd_dosub:
        ld      hl, nt_rman + 4
        ld      de, nt_aman + 4
        ld      b, 5
        or      a
nt_fd_sl:  ld      a, (de)
        ld      c, a
        ld      a, (hl)
        sbc     a, c
        ld      (hl), a
        dec     hl
        dec     de
        djnz    nt_fd_sl
        ld      a, (nt_qman + 4)
        or      1
        ld      (nt_qman + 4), a
nt_fd_nosub:
        ld      a, (nt_mb_i)
        dec     a
        ld      (nt_mb_i), a
        jp      nz, nt_fd_loop
        ld      a, (nt_fd_phase)
        or      a
        jr      nz, nt_fd_fin
        ; phase 0 done: integer bit (1) computed, remainder
        ; in nt_rman, dividend stream exhausted (nt_fman = 0).
        ; Phase 1: 40 more rounds streaming zeros collect
        ; the fraction bits; then set the leading 1.
        ld      a, 1
        ld      (nt_fd_phase), a
        ld      hl, nt_qman
        ld      b, 5
        xor     a
nt_fd_zq2: ld      (hl), a
        inc     hl
        djnz    nt_fd_zq2
        ld      a, 40
        ld      (nt_mb_i), a
        jp      nt_fd_loop
nt_fd_fin: ld      hl, nt_qman            ; fraction bits sit one
        ld      b, 5                ; position too high: shift
        or      a                   ; the 5-byte field right 1
nt_fd_sr:  rr      (hl)
        inc     hl
        djnz    nt_fd_sr
        ld      a, (nt_qman)
        or      080h                ; leading 1 at bit 39
        ld      (nt_qman), a
        ld      hl, nt_qman
        ld      de, nt_fman
        ld      bc, 5
        ldir
        ld      a, (nt_rsign)
        ld      (nt_fsign), a
        jp      nt_pack_fac
nt_fd_phase: db 0
nt_rman_cmp:                       ; carry if nt_rman < nt_aman (5B)
        ld      hl, nt_rman
        ld      de, nt_aman
        ld      b, 5
nt_rc_l:   ld      a, (de)
        ld      c, a
        ld      a, (hl)
        cp      c
        ret     nz
        inc     hl
        inc     de
        djnz    nt_rc_l
        or      a
        ret
nt_mag_cmp32:                      ; carry if nt_fman[0..3] < nt_aman[0..3]
        ld      hl, nt_fman
        ld      de, nt_aman
        ld      b, 4
nt_mc3_l:  ld      a, (de)
        ld      c, a
        ld      a, (hl)
        cp      c
        ret     nz
        inc     hl
        inc     de
        djnz    nt_mc3_l
        or      a
        ret

; ---- integer conversions ----
; nt_fp_from_i16: FAC = (HL) signed
nt_fp_from_i16:
        ld      a, h
        or      l
        jp      z, nt_fp_zero
        ld      (nt_fsign), a          ; bit7 of H = sign byte
        bit     7, h
        jr      z, nt_fi_pos
        ld      a, l
        cpl
        ld      l, a
        ld      a, h
        cpl
        ld      h, a
        inc     hl
nt_fi_pos:
        ; HL = magnitude (1..32768).  Normalise into nt_fman:
        ; want mantissa in [1,2): value = HL = m * 2^e with
        ; m in [1,2): e = position of top bit.
        ld      a, 128 + 15
        ld      (nt_fexp), a
        ; nt_fman = HL << 16 initially (HL in top 16 bits of
        ; the 32-bit fraction field, i.e. value =
        ; HL / 2^16 * 2^... adjust by shifting.
        ld      a, h
        ld      (nt_fman), a
        ld      a, l
        ld      (nt_fman + 1), a
        xor     a
        ld      (nt_fman + 2), a
        ld      (nt_fman + 3), a
        ld      (nt_fman + 4), a
        ; value = (nt_fman / 2^39) * 2^(nt_fexp-128+?)... we set
        ; nt_fman so that HL occupies bits 39..24: nt_fman/2^39 =
        ; HL/2^15... let pack normalise: nt_fman as [1,2)
        ; fraction F satisfies value = F * 2^(nt_fexp-128).
        ; F = HL / 2^k where k = top bit index.  With HL in
        ; bits 39..24, F = HL / 2^15 gives F in [1,2) iff
        ; HL in [2^15, 2^16) - only for HL=32768.  General:
        ; nt_pack_fac shifts left until top bit set, each
        ; shift decrements nt_fexp: starting F0 = HL/2^15 with
        ; nt_fexp-128 = 15 -> value = HL/2^15 * 2^15 = HL.
        ; After s left shifts F = HL/2^(15-s), nt_fexp-128 =
        ; 15-s: value = HL.  Correct for all HL.
        jp      nt_pack_fac
; nt_fp_to_i16: HL = trunc(FAC) toward zero; carry if the
; truncated value is outside -32768..32767.
nt_fp_to_i16:
        ld      a, (nt_fac)
        or      a
        jp      z, nt_ti_zero
        call    nt_unpack_fac
        ld      a, (nt_fexp)
        sub     128                 ; true exponent e
        jp      c, nt_ti_zero          ; |x| < 1
        cp      16
        jp      nc, nt_ti_big          ; |x| >= 65536
        ; Integer part I = frac32 >> (31 - e).  fman40 =
        ; frac32 << 8, so I = fman40 >> (39 - e), landing
        ; in the low 16 bits (nt_fman+3, nt_fman+4).
        ld      b, a                ; e
        ld      a, 39
        sub     b
        ld      c, a                ; shift count 24..39
nt_ti_sh:  call    nt_fman_shr
        dec     c
        jr      nz, nt_ti_sh
nt_ti_take:
        ld      a, (nt_fman + 3)
        ld      h, a
        ld      a, (nt_fman + 4)
        ld      l, a
        ; range check for signed 16-bit
        ld      a, (nt_fsign)
        and     080h
        jr      nz, nt_ti_neg
        ld      a, h
        cp      080h
        jr      nc, nt_ti_big          ; > 32767 (incl 32768)
        or      a
        ret
nt_ti_neg:
        ld      a, h
        cp      081h
        jr      nc, nt_ti_big
        cp      080h
        jr      nz, nt_ti_negok
        ld      a, l
        or      a
        jr      nz, nt_ti_big          ; < -32768
nt_ti_negok:
        ld      a, l
        cpl
        ld      l, a
        ld      a, h
        cpl
        ld      h, a
        inc     hl
        or      a
        ret
nt_ti_zero:
        ld      hl, 0
        or      a
        ret
nt_ti_big:
        scf
        ret
nt_trunc_cnt: db 0
; fp_fint: FAC = floor(FAC) (BASIC INT)
nt_fp_trunc2:
        xor     a
        ld      (nt_trunc_lost), a
        ld      a, (nt_fac)
        or      a
        ret     z
        call    nt_unpack_fac
        ld      a, (nt_fexp)
        sub     128
        jr      c, nt_ft2_zero         ; |x| < 1
        cp      39
        ret     nc                  ; already integral
        ld      b, a
        ld      a, 39
        sub     b
        ld      (nt_trunc_cnt), a
        ld      c, a
        ; shift right k times; the carry out of each
        ; nt_fman_shr is a dropped bit.
nt_ft2_s1: call    nt_fman_shr
        jr      nc, nt_ft2_s1n
        ld      a, 1
        ld      (nt_trunc_lost), a
nt_ft2_s1n:
        dec     c
        jr      nz, nt_ft2_s1
        ld      a, (nt_trunc_cnt)
        ld      c, a
nt_ft2_s2: call    nt_fman_shl
        dec     c
        jr      nz, nt_ft2_s2
        jp      nt_pack_fac
nt_ft2_zero:
        ; |x| < 1: trunc = 0, lost = 1 (x nonzero)
        ld      a, 1
        ld      (nt_trunc_lost), a
        jp      nt_pf_zero

; ---- conversions (from ybfp2.inc) ----
nt_fp_f2a:                         ; nt_farg <- FAC
        ld      hl, nt_fac
        ld      de, nt_farg
        ld      bc, 5
        ldir
        ret
nt_fp_save:                        ; (DE) <- FAC  (DE = 5-byte buf)
        ld      hl, nt_fac
        ld      bc, 5
        ldir
        ret
; Carry set if no digits were read.
nt_fp_parse:
        xor     a
        ld      (nt_num_sign), a
        ld      (nt_num_frac), a
        ld      (nt_num_seen), a
        ld      (nt_num_dot), a
        ld      a, (hl)
        cp      '-'
        jr      nz, nt_np_p1
        ld      a, 1
        ld      (nt_num_sign), a
        inc     hl
        jr      nt_np_main
nt_np_p1:  cp      '+'
        jr      nz, nt_np_main
        inc     hl
nt_np_main:
        call    nt_fp_zero
nt_np_loop:
        ld      a, (hl)
        cp      '.'
        jr      z, nt_np_dot
        sub     '0'
        jp      c, nt_np_exp
        cp      10
        jr      nc, nt_np_exp
        ld      (nt_num_d), a
        ld      a, 1
        ld      (nt_num_seen), a
        push    hl
        ld      hl, nt_fp_c_ten
        call    nt_fp_ld_arg
        call    nt_fp_mul
        ld      de, nt_ntmp
        call    nt_fp_save
        ld      a, (nt_num_d)
        ld      l, a
        ld      h, 0
        call    nt_fp_from_i16
        call    nt_fp_f2a
        ld      hl, nt_ntmp
        call    nt_fp_ld_fac
        call    nt_fp_add
        pop     hl
        inc     hl
        ld      a, (nt_num_dot)
        or      a
        jr      z, nt_np_loop
        ld      a, (nt_num_frac)
        inc     a
        ld      (nt_num_frac), a
        jr      nt_np_loop
nt_np_dot:
        ld      a, (nt_num_dot)
        or      a
        jr      nz, nt_np_exp
        ld      a, 1
        ld      (nt_num_dot), a
        inc     hl
        jp      nt_np_loop
nt_np_exp:
        xor     a
        ld      (nt_num_e), a
        ld      (nt_num_esign), a
        ld      a, (hl)
        cp      'E'
        jr      z, nt_np_e1
        cp      'e'
        jr      nz, nt_np_apply
nt_np_e1:  inc     hl
        ld      a, (hl)
        cp      '-'
        jr      nz, nt_np_e2
        ld      a, 1
        ld      (nt_num_esign), a
        inc     hl
        jr      nt_np_e3
nt_np_e2:  cp      '+'
        jr      nz, nt_np_e3
        inc     hl
nt_np_e3:  ld      a, (hl)
        sub     '0'
        jr      c, nt_np_apply
        cp      10
        jr      nc, nt_np_apply
        ld      b, a
        ld      a, (nt_num_e)
        ld      c, a
        add     a, a
        add     a, a
        add     a, c
        add     a, a                ; e*10
        add     a, b
        ld      (nt_num_e), a
        inc     hl
        jr      nt_np_e3
nt_np_apply:
        ld      a, (nt_num_seen)
        or      a
        jp      z, nt_np_none
        ld      a, (nt_num_e)
        ld      b, a
        ld      a, (nt_num_esign)
        or      a
        jr      z, nt_np_x1
        ld      a, b
        neg
        ld      b, a
nt_np_x1:  ld      a, (nt_num_frac)
        ld      c, a
        ld      a, b
        sub     c
        ld      (nt_num_x), a
        or      a
        jr      z, nt_np_sign
        bit     7, a
        jr      nz, nt_np_div10
        ld      b, a
nt_np_m10: push    bc
        push    hl
        ld      hl, nt_fp_c_ten
        call    nt_fp_ld_arg
        call    nt_fp_mul
        pop     hl
        pop     bc
        djnz    nt_np_m10
        jr      nt_np_sign
nt_np_div10:
        neg
        ld      b, a
nt_np_d10: push    bc
        push    hl
        ld      hl, nt_fp_c_ten
        call    nt_fp_ld_arg
        call    nt_fp_div
        pop     hl
        pop     bc
        djnz    nt_np_d10
nt_np_sign:
        ld      a, (nt_num_sign)
        or      a
        ret     z
        jp      nt_fp_neg
nt_np_none:
        scf
        ret

; ---- FP -> text ----
; nt_fp_tostr: FAC (destroyed) -> ASCII at DE, NUL-terminated.
; Plain notation for decimal exponents -2..6, else
; d.ddddddE+XX style.  Output goes through nt_ts_putc using
; the (nt_ts_out) pointer; DE is returned at the NUL.
nt_ts_putc:
        push    hl
        ld      hl, (nt_ts_out)
        ld      (hl), a
        inc     hl
        ld      (nt_ts_out), hl
        pop     hl
        ret
nt_fp_tostr:
        ld      (nt_ts_out), de
        ld      a, (nt_fac)
        or      a
        jp      z, nt_ts_zero
        ld      a, (nt_fac + 1)
        and     080h
        jr      z, nt_ts_pos
        ld      a, '-'
        call    nt_ts_putc
        call    nt_fp_abs
nt_ts_pos:
        xor     a
        ld      (nt_ts_e), a
nt_ts_n1:  ; while FAC >= 10: /= 10, e++
        ld      hl, nt_fp_c_ten
        call    nt_fp_ld_arg
        call    nt_fp_cmp
        cp      -1
        jr      z, nt_ts_n2
        ld      hl, nt_fp_c_ten
        call    nt_fp_ld_arg
        call    nt_fp_div
        ld      a, (nt_ts_e)
        inc     a
        ld      (nt_ts_e), a
        jr      nt_ts_n1
nt_ts_n2:  ; while FAC < 1: *= 10, e--
        ld      hl, nt_fp_c_one
        call    nt_fp_ld_arg
        call    nt_fp_cmp
        cp      -1
        jr      nz, nt_ts_digits
        ld      hl, nt_fp_c_ten
        call    nt_fp_ld_arg
        call    nt_fp_mul
        ld      a, (nt_ts_e)
        dec     a
        ld      (nt_ts_e), a
        jr      nt_ts_n2
nt_ts_digits:
        ld      hl, nt_digbuf
        ld      (nt_digptr), hl
        ld      b, 8
nt_ts_dl:  push    bc
        ld      de, nt_ntmp
        call    nt_fp_save
        call    nt_fp_trunc2
        call    nt_fp_to_i16
        ld      a, l
        ld      (nt_ts_d), a
        ld      hl, (nt_digptr)
        ld      (hl), a
        inc     hl
        ld      (nt_digptr), hl
        ld      hl, nt_ntmp
        call    nt_fp_ld_fac
        ld      a, (nt_ts_d)
        ld      l, a
        ld      h, 0
        call    nt_fp_from_i16
        call    nt_fp_f2a
        ld      hl, nt_ntmp
        call    nt_fp_ld_fac
        call    nt_fp_sub              ; nt_fac = frac part
        ld      hl, nt_fp_c_ten
        call    nt_fp_ld_arg
        call    nt_fp_mul
        pop     bc
        djnz    nt_ts_dl
        ; round at 7 digits using digit 8
        ld      a, (nt_digbuf + 7)
        cp      5
        jr      c, nt_ts_fmt
        ld      hl, nt_digbuf + 6
        ld      b, 7
nt_ts_ru:  ld      a, (hl)
        inc     a
        cp      10
        jr      nz, nt_ts_ru2
        ld      (hl), 0
        dec     hl
        djnz    nt_ts_ru
        ld      a, 1
        ld      (nt_digbuf), a
        ld      a, (nt_ts_e)
        inc     a
        ld      (nt_ts_e), a
        jr      nt_ts_fmt
nt_ts_ru2: ld      (hl), a
nt_ts_fmt:
        ld      a, (nt_ts_e)
        ld      b, a
        add     a, 2
        and     080h
        jp      nz, nt_ts_sci          ; e < -2
        ld      a, b
        bit     7, a
        jp      nz, nt_ts_small        ; e = -1 or -2
        cp      7
        jp      nc, nt_ts_sci          ; e > 6
        ; integer part: digits[0..e]
        ld      hl, nt_digbuf
        ld      c, b
        inc     c                   ; e+1 digits
nt_ts_ip:  ld      a, (hl)
        add     a, '0'
        call    nt_ts_putc
        inc     hl
        dec     c
        jr      nz, nt_ts_ip
        ; fraction: digits[e+1..6], count = 6-e, trimmed
        ld      a, 6
        sub     b
        jp      z, nt_ts_done
        ld      c, a
        ld      hl, nt_digbuf + 6
nt_ts_tz:  ld      a, (hl)
        or      a
        jr      nz, nt_ts_tz2
        dec     hl
        dec     c
        jr      nz, nt_ts_tz
        jp      nt_ts_done
nt_ts_tz2: ; C = significant fraction digits
        ld      a, '.'
        call    nt_ts_putc
        ld      a, b
        ld      e, a
        ld      d, 0
        ld      hl, nt_digbuf + 1
        add     hl, de              ; nt_digbuf + e + 1
        push    hl
        pop     ix
nt_ts_fl:  ld      a, (ix + 0)
        add     a, '0'
        call    nt_ts_putc
        inc     ix
        dec     c
        jr      nz, nt_ts_fl
        jp      nt_ts_done
nt_ts_small:
        ; 0.00ddd form (e = -1 or -2)
        ld      a, '0'
        call    nt_ts_putc
        ld      a, '.'
        call    nt_ts_putc
        ld      a, b
        neg
        dec     a                   ; leading zeros
        jr      z, nt_ts_sz
        ld      c, a
nt_ts_sz0: ld      a, '0'
        call    nt_ts_putc
        dec     c
        jr      nz, nt_ts_sz0
nt_ts_sz:  ld      hl, nt_digbuf + 6
        ld      c, 7
nt_ts_st:  ld      a, (hl)
        or      a
        jr      nz, nt_ts_st2
        dec     hl
        dec     c
        jr      nz, nt_ts_st
        jp      nt_ts_done
nt_ts_st2: ld      hl, nt_digbuf
nt_ts_sl:  ld      a, (hl)
        add     a, '0'
        call    nt_ts_putc
        inc     hl
        dec     c
        jr      nz, nt_ts_sl
        jp      nt_ts_done
nt_ts_sci:
        ld      a, (nt_digbuf)
        add     a, '0'
        call    nt_ts_putc
        ld      hl, nt_digbuf + 6
        ld      c, 6
nt_ts_ct:  ld      a, (hl)
        or      a
        jr      nz, nt_ts_ct2
        dec     hl
        dec     c
        jr      nz, nt_ts_ct
        jr      nt_ts_ce
nt_ts_ct2: ld      a, '.'
        call    nt_ts_putc
        ld      hl, nt_digbuf + 1
nt_ts_cl:  ld      a, (hl)
        add     a, '0'
        call    nt_ts_putc
        inc     hl
        dec     c
        jr      nz, nt_ts_cl
nt_ts_ce:  ld      a, 'E'
        call    nt_ts_putc
        ld      a, b
        bit     7, a
        jr      z, nt_ts_ep
        ld      a, '-'
        call    nt_ts_putc
        ld      a, b
        neg
        jr      nt_ts_e2
nt_ts_ep:  ld      a, '+'
        call    nt_ts_putc
        ld      a, b
nt_ts_e2:  ; A = |e|: print as two digits
        ld      c, 0
nt_ts_et:  cp      10
        jr      c, nt_ts_eu
        sub     10
        inc     c
        jr      nt_ts_et
nt_ts_eu:  push    af
        ld      a, c
        add     a, '0'
        call    nt_ts_putc
        pop     af
        add     a, '0'
        call    nt_ts_putc
        jr      nt_ts_done
nt_ts_zero:
        ld      a, '0'
        call    nt_ts_putc
nt_ts_done:
        xor     a
        call    nt_ts_putc
        ld      de, (nt_ts_out)
        dec     de                  ; back to the NUL
        ret
; fp_save2: like nt_fp_save but (nt_ntmp) was already loaded;
; saves FAC to (nt_ntmp) -- used by nt_ts_dl where DE is spare.
nt_fp_c_zero: db 0, 0, 0, 0, 0
nt_fp_c_one: db 080h, 0, 0, 0, 0
nt_fp_c_ten: db 083h, 020h, 0, 0, 0
        ENDIF

; ---- work areas ----
nt_prt_mode:    db      0               ; num_print Char mode
nt_a:           ds      NT_BUFSZ
nt_b:           ds      NT_BUFSZ
nt_t:           ds      NT_BUFSZ
nt_r:           ds      NT_BUFSZ
nt_strbuf:      ds      96
nt_mk_buf:      ds      8
nt_mant:        ds      4
nt_fp_sv:       ds      5
nt_ld_val:      ds      2
nt_mk_val:      ds      2
nt_mk_bufptr:   ds      2
nt_mk_addr:     ds      2
nt_fp_dest:     ds      2
nt_p:           ds      2
nt_bit:         ds      2
nt_val_a:       ds      2
nt_val_b:       ds      2
nt_args:        ds      2
nt_iter:        ds      2
nt_cur:         ds      2
nt_prev:        ds      2
nt_fmt_ptr:     ds      2
nt_char_code:   ds      2
nt_p_ptr:       ds      2
nt_p_len:       ds      2
nt_p_idx:       ds      2
nt_p_pos:       ds      2
nt_p_sigpos:    ds      2
nt_p_expv:      ds      2
nt_p_total:     ds      2
nt_p_cur:       ds      2
nt_p_leftw:     ds      2
nt_p_name:      ds      2
nt_p_code:      ds      2
nt_p_intn:      ds      2
nt_p_fracn:     ds      2
nt_op_sign:     ds      1
nt_mul_len:     ds      1
nt_i:           ds      1
nt_j:           ds      1
nt_carry:       ds      1
nt_bitmod:      ds      1
nt_m:           ds      1
nt_d:           ds      1
nt_rem:         ds      1
nt_mk_type:     ds      1
nt_mk_len:      ds      1
nt_mk_sign:     ds      1
nt_e:           ds      1
nt_k:           ds      1
nt_fmt_sign:    ds      1
nt_fmt_n:       ds      1
nt_which:       ds      1
nt_class_a:     ds      1
nt_class_b:     ds      1
nt_op:          ds      1
nt_count:       ds      1
nt_any_single:  ds      1
nt_cmp_r:       ds      1
nt_p_sign:      ds      1
nt_p_single:    ds      1
nt_p_infrac:    ds      1
nt_p_sig1:      ds      1
nt_p_sig2:      ds      1
nt_p_sigfrac:   ds      1
nt_p_expsign:   ds      1
nt_p_expn:      ds      1
        IF      DEFINED NUM_NO_SINGLE
        ELSE
; FP5 work areas (awkfp.inc contract, nt_ prefixed)
nt_fac:         ds      5
nt_farg:        ds      5
nt_fsign:       ds      1
nt_fexp:        ds      1
nt_fman:        ds      5
nt_asign:       ds      1
nt_aexp:        ds      1
nt_aman:        ds      5
nt_rsign:       ds      1
nt_rexp:        ds      1
nt_prod:        ds      8
nt_mb_x:        ds      1
nt_mb_y:        ds      1
nt_mb_p:        ds      1
nt_mb_i:        ds      1
nt_mb_j:        ds      1
nt_rman:        ds      5
nt_qman:        ds      5
nt_trunc_lost:  ds      1
nt_ntmp:        ds      5
nt_num_sign:    ds      1
nt_num_frac:    ds      1
nt_num_seen:    ds      1
nt_num_dot:     ds      1
nt_num_d:       ds      1
nt_num_e:       ds      1
nt_num_esign:   ds      1
nt_num_x:       ds      1
nt_ts_out:      ds      2
nt_ts_e:        ds      1
nt_ts_d:        ds      1
nt_digbuf:      ds      8
nt_digptr:      ds      2
        ENDIF

        ENDIF
