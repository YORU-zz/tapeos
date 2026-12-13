; lzrc.inc - LZRC profile 0 codec (roadmap 85).
;
; LZRC is ACoward's LZSS + context-adaptive binary range
; coder, published as a C99 reference implementation
; under the Unlicense (github.com/ACoward-Kakuyomu/lzrc).
; This is an independent Z80 implementation of profile 0
; from that project's LZRC_implementation_spec.md:
; 256-byte window, match length 3-18, offset 1-256,
; 16-bit carryless range coder with nibble
; renormalisation (TOP=0x1000, BOT=0x0100), bound by
; the square-table method (no multiply instruction, no
; shift approximation), probability update SHIFT=5,
; contexts: flag 2 + literal 255 + length-mini 15 +
; offset-near 255 = 527 bytes, all initialised to 128.
; The profile-0 simple search (oldest candidate first,
; first match of length >= 3 wins, failed verification
; range is not rescanned) is the specification's fixed
; encoder policy and is implemented as written, with
; CPIR doing the candidate scan as the spec envisages.
; The square table is generated into RAM at init, so it
; costs no file bytes.  This include is the shared
; codec body: TAR (roadmap 85) is its first consumer,
; and the wish-56 standalone port reuses it as-is
; rather than growing a second implementation.
;
; Interface (the including program sets the callbacks):
;   (lz_in_fn)  dw  input byte source:
;                   -> A = byte, carry = EOF / error.
;                   Used by the encoder for plain bytes
;                   and by the decoder for compressed
;                   bytes.  May clobber all registers.
;   (lz_out_fn) dw  output byte sink for the encoder:
;                   A = byte in.  May clobber all
;                   registers; errors are the caller's
;                   to record (the codec keeps going).
;   lz_init_enc     reset encoder state
;   lz_encode       compress until input EOF, then
;                   flush (4 nibbles + pad).  The
;                   container header (profile byte +
;                   32-bit size) is the caller's job.
;   lz_init_dec     HL = plain size; reset decoder
;                   state and prime the code register
;                   from the first 4 input nibbles.
;   lz_dec_getc     -> A = next plain byte, carry =
;                   end of stream.  (lz_err) != 0
;                   distinguishes a corrupt/truncated
;                   stream from a clean end.
; All routines clobber AF/BC/DE/HL.  Work RAM is the
; ds block at the end (contexts, square table, the
; encoder's 1 KB sliding buffer, decoder history).

lz_call_in:
        ld      hl, (lz_in_fn)
        jp      (hl)
lz_call_out:
        ld      hl, (lz_out_fn)
        jp      (hl)

; --- common initialisation ---
lz_init_common:
        xor     a
        ld      (lz_prev), a
        ld      (lz_err), a
        ld      (lz_nibpend), a
        ld      (lz_inpend), a
        ld      hl, 0
        ld      (lz_low), hl
        ld      (lz_code), hl
        ld      hl, 0ffffh
        ld      (lz_range), hl
        ; contexts := 128
        ld      hl, lz_ctxs
        ld      bc, 527
        ld      a, 128
lz_ic_ctx:
        ld      (hl), a
        inc     hl
        dec     bc
        ld      a, b
        or      c
        ld      a, 128
        jr      nz, lz_ic_ctx
        ; square table: SQ[i] = i*i by odd increments
        xor     a
        ld      (lz_cnt), a
        ld      hl, lz_sqtab            ; ptr
        ld      de, 0                   ; value
        ld      bc, 1                   ; odd step
lz_ic_sq:
        ld      (hl), e
        inc     hl
        ld      (hl), d
        inc     hl
        ex      de, hl                  ; hl = value
        add     hl, bc
        inc     bc
        inc     bc
        ex      de, hl                  ; hl = ptr, de = value
        ld      a, (lz_cnt)
        inc     a
        ld      (lz_cnt), a
        jr      nz, lz_ic_sq
        ret

lz_init_enc:
        call    lz_init_common
        ld      hl, 0
        ld      (lz_buflen), hl
        ld      (lz_bufpos), hl
        xor     a
        ld      (lz_eof), a
        ret

; lz_init_dec: HL = plain size
lz_init_dec:
        ld      (lz_remain), hl
        call    lz_init_common
        ld      hl, 0
        ld      (lz_prod), hl
        xor     a
        ld      (lz_mleft), a
        ld      (lz_histpos), a
        ld      b, 4
lz_id_lp:
        push    bc
        ld      hl, (lz_code)
        add     hl, hl
        add     hl, hl
        add     hl, hl
        add     hl, hl
        ld      (lz_code), hl
        call    lz_in_nib
        ld      hl, lz_code
        or      (hl)
        ld      (hl), a
        pop     bc
        djnz    lz_id_lp
        ret

; --- square-table multiply ---
; lz_sq: A = index -> HL = SQ[A].  Clobbers DE.
lz_sq:
        ld      l, a
        ld      h, 0
        add     hl, hl
        ld      de, lz_sqtab
        add     hl, de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ex      de, hl
        ret

; lz_mul8: B = x, C = y -> HL = x*y, by
; (SQ[x] + SQ[y] - SQ[|x-y|]) >> 1 with the 17th bit
; carried through the add/subtract.  Preserves BC.
lz_mul8:
        push    bc
        ld      a, b
        call    lz_sq
        push    hl
        ld      a, c
        call    lz_sq
        pop     de
        add     hl, de
        ld      a, 0
        jr      nc, lz_m8_nc
        inc     a
lz_m8_nc:
        ld      (lz_carry), a
        ld      a, b
        sub     c
        jr      nc, lz_m8_pos
        neg
lz_m8_pos:
        push    hl
        call    lz_sq
        ex      de, hl
        pop     hl
        or      a
        sbc     hl, de
        jr      nc, lz_m8_nb
        ld      a, (lz_carry)
        dec     a
        ld      (lz_carry), a
lz_m8_nb:
        ld      a, (lz_carry)
        rrca                            ; carry = bit 16
        rr      h
        rr      l
        pop     bc
        ret

; lz_bound_calc: (lz_prob) -> HL = floor(range*prob/256)
; = mul8(range>>8, prob) + (mul8(range&255, prob) >> 8)
lz_bound_calc:
        ld      a, (lz_range + 1)
        ld      b, a
        ld      a, (lz_prob)
        ld      c, a
        call    lz_mul8
        push    hl
        ld      a, (lz_range)
        ld      b, a
        ld      a, (lz_prob)
        ld      c, a
        call    lz_mul8
        ld      l, h
        ld      h, 0
        pop     de
        add     hl, de
        ret

; lz_upd_prob: probability update for (lz_ctxptr) after a
; bit (lz_bit); no-op for direct bits (ctx = 0).
lz_upd_prob:
        ld      hl, (lz_ctxptr)
        ld      a, h
        or      l
        ret     z
        ld      a, (lz_prob)
        ld      b, a
        ld      a, (lz_bit)
        or      a
        jr      nz, lz_up_1
        ld      a, 255
        sub     b
        srl     a
        srl     a
        srl     a
        srl     a
        srl     a
        add     a, b
        jr      lz_up_st
lz_up_1:
        ld      a, b
        srl     a
        srl     a
        srl     a
        srl     a
        srl     a
        ld      c, a
        ld      a, b
        sub     c
lz_up_st:
        ld      hl, (lz_ctxptr)
        ld      (hl), a
        ret

; lz_renorm_check: -> carry = renormalise one nibble.
; The BOT branch rewrites (lz_range) exactly as the
; reference does, and only when the TOP condition did
; not already fire.
lz_renorm_check:
        ld      hl, (lz_low)
        ld      de, (lz_range)
        add     hl, de
        ex      de, hl                  ; de = low+range
        ld      hl, (lz_low)
        ld      a, h
        xor     d
        cp      010h                    ; (low^sum) < 0x1000?
        jr      c, lz_rc_yes
        ld      a, (lz_range + 1)
        or      a
        jr      nz, lz_rc_no            ; range >= BOT
        ld      a, (lz_low)
        neg
        ld      (lz_range), a            ; range = (-low)&0xFF
        xor     a
        ld      (lz_range + 1), a
lz_rc_yes:
        ld      hl, (lz_range)
        ld      a, h
        or      l
        jr      nz, lz_rc_ok
        ld      hl, 000ffh              ; safety valve
        ld      (lz_range), hl
lz_rc_ok:
        scf
        ret
lz_rc_no:
        or      a
        ret

lz_shift4:
        ld      hl, (lz_low)
        add     hl, hl
        add     hl, hl
        add     hl, hl
        add     hl, hl
        ld      (lz_low), hl
        ld      hl, (lz_range)
        add     hl, hl
        add     hl, hl
        add     hl, hl
        add     hl, hl
        ld      (lz_range), hl
        ret

; lz_out_nib: A = nibble (low 4 bits)
lz_out_nib:
        ld      b, a
        ld      a, (lz_nibpend)
        or      a
        jr      nz, lz_on_2
        ld      a, b
        add     a, a
        add     a, a
        add     a, a
        add     a, a
        ld      (lz_nibbuf), a
        ld      a, 1
        ld      (lz_nibpend), a
        ret
lz_on_2:
        xor     a
        ld      (lz_nibpend), a
        ld      a, (lz_nibbuf)
        or      b
        jp      lz_call_out

; lz_in_nib: -> A = nibble; input EOF sets (lz_err)
; and yields 0 so the decoder always terminates.
lz_in_nib:
        ld      a, (lz_inpend)
        or      a
        jr      z, lz_in_rd
        xor     a
        ld      (lz_inpend), a
        ld      a, (lz_inbuf)
        ret
lz_in_rd:
        call    lz_call_in
        jr      nc, lz_in_ok
        ld      a, 1
        ld      (lz_err), a
        xor     a
        ret
lz_in_ok:
        ld      b, a
        and     00fh
        ld      (lz_inbuf), a
        ld      a, 1
        ld      (lz_inpend), a
        ld      a, b
        srl     a
        srl     a
        srl     a
        srl     a
        ret

; --- range coder bit encode/decode ---
; Encode: (lz_ctxptr) = context ptr or 0 (direct),
; (lz_prob) = probability, (lz_bit) = bit.
lz_enc_bit:
        call    lz_bound_calc
        ld      (lz_bound), hl
        ld      a, (lz_bit)
        or      a
        jr      nz, lz_eb_1
        ld      hl, (lz_bound)
        ld      (lz_range), hl
        jr      lz_eb_up
lz_eb_1:
        ld      hl, (lz_low)
        ld      de, (lz_bound)
        add     hl, de
        ld      (lz_low), hl
        ld      hl, (lz_range)
        or      a
        sbc     hl, de
        ld      (lz_range), hl
lz_eb_up:
        call    lz_upd_prob
lz_eb_rn:
        call    lz_renorm_check
        ret     nc
        ld      a, (lz_low + 1)
        srl     a
        srl     a
        srl     a
        srl     a
        call    lz_out_nib
        call    lz_shift4
        jr      lz_eb_rn

; Decode: (lz_ctxptr)/(lz_prob) in -> A = bit, (lz_bit).
lz_dec_bit:
        call    lz_bound_calc
        ld      (lz_bound), hl
        ld      hl, (lz_code)
        ld      de, (lz_low)
        or      a
        sbc     hl, de                  ; hl = code-low
        ld      de, (lz_bound)
        or      a
        sbc     hl, de                  ; diff < bound?
        jr      c, lz_db_0
        ld      a, 1
        ld      (lz_bit), a
        ld      hl, (lz_low)
        ld      de, (lz_bound)
        add     hl, de
        ld      (lz_low), hl
        ld      hl, (lz_range)
        or      a
        sbc     hl, de
        ld      (lz_range), hl
        jr      lz_db_up
lz_db_0:
        xor     a
        ld      (lz_bit), a
        ld      hl, (lz_bound)
        ld      (lz_range), hl
lz_db_up:
        call    lz_upd_prob
lz_db_rn:
        call    lz_renorm_check
        jr      nc, lz_db_done
        call    lz_in_nib
        ld      b, a
        ld      hl, (lz_code)
        add     hl, hl
        add     hl, hl
        add     hl, hl
        add     hl, hl
        ld      a, l
        or      b
        ld      l, a
        ld      (lz_code), hl
        call    lz_shift4
        jr      lz_db_rn
lz_db_done:
        ld      a, (lz_bit)
        ret

; lz_enc_direct / lz_dec_direct: fixed prob 128, no
; adaptation (unary prefixes).
lz_enc_direct:                          ; A = bit
        ld      (lz_bit), a
        ld      a, 128
        ld      (lz_prob), a
        ld      hl, 0
        ld      (lz_ctxptr), hl
        jp      lz_enc_bit
lz_dec_direct:                          ; -> A = bit
        ld      a, 128
        ld      (lz_prob), a
        ld      hl, 0
        ld      (lz_ctxptr), hl
        jp      lz_dec_bit

; --- bit trees ---
; lz_enc_tree: HL = context base, B = bits, A = value
lz_enc_tree:
        ld      (lz_tbase), hl
        ld      a, b
        ld      (lz_tbits), a
        ld      a, 8
        sub     b                       ; left-align value
        ld      b, a
        ld      a, (lz_tval_in)
        jr      z, lz_et_al
lz_et_sh:
        add     a, a
        djnz    lz_et_sh
lz_et_al:
        ld      (lz_tval), a
        ld      hl, 1
        ld      (lz_tidx), hl
lz_et_lp:
        ld      a, (lz_tval)
        rlca                            ; carry = next bit
        ld      (lz_tval), a
        ld      a, 0
        adc     a, 0
        ld      (lz_bit), a
        ld      hl, (lz_tbase)
        ld      de, (lz_tidx)
        add     hl, de
        dec     hl
        ld      (lz_ctxptr), hl
        ld      a, (hl)
        ld      (lz_prob), a
        call    lz_enc_bit
        ld      hl, (lz_tidx)
        add     hl, hl
        ld      a, (lz_bit)
        or      l
        ld      l, a
        ld      (lz_tidx), hl
        ld      a, (lz_tbits)
        dec     a
        ld      (lz_tbits), a
        jr      nz, lz_et_lp
        ret

; lz_dec_tree: HL = context base, B = bits -> A = value
lz_dec_tree:
        ld      (lz_tbase), hl
        ld      a, b
        ld      (lz_tbits), a
        ld      (lz_tbits0), a
        ld      hl, 1
        ld      (lz_tidx), hl
lz_dt_lp:
        ld      hl, (lz_tbase)
        ld      de, (lz_tidx)
        add     hl, de
        dec     hl
        ld      (lz_ctxptr), hl
        ld      a, (hl)
        ld      (lz_prob), a
        call    lz_dec_bit
        ld      hl, (lz_tidx)
        add     hl, hl
        ld      a, (lz_bit)
        or      l
        ld      l, a
        ld      (lz_tidx), hl
        ld      a, (lz_tbits)
        dec     a
        ld      (lz_tbits), a
        jr      nz, lz_dt_lp
        ld      de, 1                    ; de = 1 << bits
        ld      a, (lz_tbits0)
        ld      b, a
lz_dt_sh:
        sla     e
        rl      d
        djnz    lz_dt_sh
        ld      hl, (lz_tidx)
        or      a
        sbc     hl, de
        ld      a, l
        ret

; --- token encode ---
lz_enc_flag:                            ; A = flag bit
        ld      (lz_bit), a
        ld      a, (lz_prev)
        ld      e, a
        ld      d, 0
        ld      hl, lz_ctxs
        add     hl, de
        ld      (lz_ctxptr), hl
        ld      a, (hl)
        ld      (lz_prob), a
        jp      lz_enc_bit

lz_enc_literal:                         ; A = byte
        ld      (lz_tval_in), a
        xor     a
        call    lz_enc_flag
        ld      hl, lz_ctxs + 2
        ld      b, 8
        call    lz_enc_tree
        xor     a
        ld      (lz_prev), a
        ret

; lz_enc_match: B = length (3-18), C = offset-1
lz_enc_match:
        ld      a, b
        ld      (lz_mlen), a
        ld      a, c
        ld      (lz_moff), a
        ld      a, 1
        call    lz_enc_flag
        xor     a
        call    lz_enc_direct           ; length unary: 0
        ld      a, (lz_mlen)
        sub     3
        ld      (lz_tval_in), a
        ld      hl, lz_ctxs + 2 + 255
        ld      b, 4
        call    lz_enc_tree
        xor     a
        call    lz_enc_direct           ; offset unary: 0
        ld      a, (lz_moff)
        ld      (lz_tval_in), a
        ld      hl, lz_ctxs + 2 + 255 + 15
        ld      b, 8
        call    lz_enc_tree
        ld      a, 1
        ld      (lz_prev), a
        ret

; --- encoder main ---
lz_refill:
        ld      a, (lz_eof)
        or      a
        ret     nz
lz_rf_lp:
        ld      hl, (lz_buflen)
        ld      de, 1024
        or      a
        sbc     hl, de
        ret     nc                      ; buffer full
        call    lz_call_in
        jr      c, lz_rf_eof
        ld      b, a
        ld      hl, (lz_buflen)
        ld      de, lz_buf
        add     hl, de
        ld      (hl), b
        ld      hl, (lz_buflen)
        inc     hl
        ld      (lz_buflen), hl
        jr      lz_rf_lp
lz_rf_eof:
        ld      a, 1
        ld      (lz_eof), a
        ret

; lz_encode: compress the input stream to EOF + flush.
lz_encode:
lz_en_lp:
        ; slide when pos reaches the halfway mark
        ld      hl, (lz_bufpos)
        ld      de, 512
        or      a
        sbc     hl, de
        jr      c, lz_en_fill
        ld      hl, (lz_buflen)
        ld      de, 512
        or      a
        sbc     hl, de                  ; hl = bytes to keep
        ld      b, h
        ld      c, l
        ld      (lz_buflen), hl
        ld      hl, (lz_bufpos)
        ld      de, 512
        or      a
        sbc     hl, de
        ld      (lz_bufpos), hl
        ld      a, b
        or      c
        jr      z, lz_en_fill
        ld      hl, lz_buf + 512
        ld      de, lz_buf
        ldir
lz_en_fill:
        call    lz_refill
        ld      hl, (lz_buflen)
        ld      de, (lz_bufpos)
        or      a
        sbc     hl, de                  ; hl = available
        ld      a, h
        or      l
        jp      z, lz_en_fin            ; nothing left
        ld      a, h
        or      a
        ld      a, 18
        jr      nz, lz_en_max           ; avail >= 256
        ld      a, l
        cp      18
        jr      c, lz_en_max2
        ld      a, 18
lz_en_max2:
        jr      lz_en_max3
lz_en_max:
lz_en_max3:
        ld      (lz_maxlen), a
        call    lz_search
        jr      c, lz_en_match
        ; literal
        ld      hl, (lz_bufpos)
        ld      de, lz_buf
        add     hl, de
        ld      a, (hl)
        call    lz_enc_literal
        ld      hl, (lz_bufpos)
        inc     hl
        ld      (lz_bufpos), hl
        jp      lz_en_lp
lz_en_match:
        call    lz_enc_match           ; B/C from search
        ld      a, (lz_mlen)
        ld      e, a
        ld      d, 0
        ld      hl, (lz_bufpos)
        add     hl, de
        ld      (lz_bufpos), hl
        jp      lz_en_lp
lz_en_fin:
        ld      b, 4
lz_en_fl:
        push    bc
        ld      a, (lz_low + 1)
        srl     a
        srl     a
        srl     a
        srl     a
        call    lz_out_nib
        ld      hl, (lz_low)
        add     hl, hl
        add     hl, hl
        add     hl, hl
        add     hl, hl
        ld      (lz_low), hl
        pop     bc
        djnz    lz_en_fl
        ld      a, (lz_nibpend)
        or      a
        ret     z
        xor     a
        ld      (lz_nibpend), a
        ld      a, (lz_nibbuf)
        jp      lz_call_out

; lz_search: profile-0 simple search at (lz_bufpos).
; -> carry set: B = length, C = offset-1.
;    carry clear: literal.
lz_search:
        ld      hl, (lz_bufpos)
        ld      de, lz_buf
        add     hl, de
        ld      (lz_posptr), hl
        ld      hl, (lz_bufpos)
        ld      de, 256
        or      a
        sbc     hl, de
        jr      nc, lz_se_w256
        ld      hl, (lz_bufpos)         ; window = pos
        ld      (lz_scanrem), hl
        ld      hl, lz_buf
        ld      (lz_scanptr), hl
        jr      lz_se_lp
lz_se_w256:
        ld      hl, 256
        ld      (lz_scanrem), hl
        ld      hl, (lz_posptr)
        ld      de, 256
        or      a
        sbc     hl, de
        ld      (lz_scanptr), hl
lz_se_lp:
        ld      hl, (lz_scanrem)
        ld      a, h
        or      l
        jr      z, lz_se_lit
        ld      hl, (lz_scanptr)
        ld      bc, (lz_scanrem)
        ld      de, (lz_posptr)
        ld      a, (de)
        cpir
        jr      nz, lz_se_lit           ; no candidate
        dec     hl
        ld      (lz_candptr), hl
        ; verify match length
        ld      de, (lz_posptr)
        ld      a, (lz_maxlen)
        ld      b, a
        xor     a
        ld      (lz_len), a
lz_se_vf:
        ld      a, (de)
        cp      (hl)
        jr      nz, lz_se_vd
        inc     hl
        inc     de
        ld      a, (lz_len)
        inc     a
        ld      (lz_len), a
        djnz    lz_se_vf
lz_se_vd:
        ld      a, (lz_len)
        cp      3
        jr      nc, lz_se_hit
        ; skip past the verified range + mismatch byte
        ld      hl, (lz_candptr)
        ld      a, (lz_len)
        ld      e, a
        ld      d, 0
        add     hl, de
        inc     hl
        ld      (lz_scanptr), hl
        ld      hl, (lz_posptr)
        ld      de, (lz_scanptr)
        or      a
        sbc     hl, de
        jr      c, lz_se_lit
        jr      z, lz_se_lit
        ld      (lz_scanrem), hl
        jr      lz_se_lp
lz_se_hit:
        ld      hl, (lz_posptr)
        ld      de, (lz_candptr)
        or      a
        sbc     hl, de                  ; offset 1..256
        dec     hl
        ld      c, l                    ; offset-1
        ld      a, (lz_len)
        ld      b, a
        scf
        ret
lz_se_lit:
        or      a
        ret

; --- decoder pull interface ---
; lz_dec_getc: -> A = byte, carry = end / error
lz_dec_getc:
        ld      hl, (lz_remain)
        ld      a, h
        or      l
        jp      z, lz_dg_end
        ld      a, (lz_mleft)
        or      a
        jp      nz, lz_dg_copy
        ; decode a token
        ld      a, (lz_prev)
        ld      e, a
        ld      d, 0
        ld      hl, lz_ctxs
        add     hl, de
        ld      (lz_ctxptr), hl
        ld      a, (hl)
        ld      (lz_prob), a
        call    lz_dec_bit
        or      a
        jp      nz, lz_dg_match
        ld      hl, lz_ctxs + 2
        ld      b, 8
        call    lz_dec_tree
        push    af
        xor     a
        ld      (lz_prev), a
        pop     af
        jr      lz_dg_emit
lz_dg_match:
        call    lz_dec_direct
        or      a
        jp      nz, lz_dg_err           ; length cat != 0
        ld      hl, lz_ctxs + 2 + 255
        ld      b, 4
        call    lz_dec_tree
        add     a, 3
        ld      (lz_mleft), a
        call    lz_dec_direct
        or      a
        jp      nz, lz_dg_err           ; offset cat != 0
        ld      hl, lz_ctxs + 2 + 255 + 15
        ld      b, 8
        call    lz_dec_tree
        ld      (lz_moff), a
        ld      a, 1
        ld      (lz_prev), a
        ; validate: offset <= produced, len <= remain
        ld      a, (lz_moff)
        ld      e, a
        ld      d, 0
        inc     de                      ; offset 1..256
        ld      hl, (lz_prod)
        or      a
        sbc     hl, de
        jp      c, lz_dg_err
        ld      a, (lz_mleft)
        ld      e, a
        ld      d, 0
        ld      hl, (lz_remain)
        or      a
        sbc     hl, de
        jp      c, lz_dg_err
        ld      a, (lz_err)
        or      a
        jp      nz, lz_dg_err
lz_dg_copy:
        ld      a, (lz_mleft)
        dec     a
        ld      (lz_mleft), a
        ld      a, (lz_histpos)
        ld      b, a
        ld      a, (lz_moff)
        inc     a                       ; offset (256 -> 0)
        ld      c, a
        ld      a, b
        sub     c                       ; source index
        ld      e, a
        ld      d, 0
        ld      hl, lz_hist
        add     hl, de
        ld      a, (hl)
lz_dg_emit:
        push    af
        ld      b, a
        ld      a, (lz_histpos)
        ld      e, a
        ld      d, 0
        ld      hl, lz_hist
        add     hl, de
        ld      (hl), b
        ld      a, (lz_histpos)
        inc     a
        ld      (lz_histpos), a
        ld      hl, (lz_prod)
        inc     hl
        ld      (lz_prod), hl
        ld      hl, (lz_remain)
        dec     hl
        ld      (lz_remain), hl
        pop     af
        or      a                       ; carry clear
        ret
lz_dg_err:
        ld      a, 1
        ld      (lz_err), a
        ld      hl, 0
        ld      (lz_remain), hl
lz_dg_end:
        scf
        ret

; --- codec state / work RAM ---
lz_in_fn:       dw      0
lz_out_fn:      dw      0
lz_low:         dw      0
lz_range:       dw      0
lz_code:        dw      0
lz_bound:       dw      0
lz_ctxptr:      dw      0
lz_prob:        db      0
lz_bit:         db      0
lz_prev:        db      0
lz_err:         db      0
lz_carry:       db      0
lz_cnt:         db      0
lz_nibpend:     db      0
lz_nibbuf:      db      0
lz_inpend:      db      0
lz_inbuf:       db      0
lz_tbase:       dw      0
lz_tidx:        dw      0
lz_tbits:       db      0
lz_tbits0:      db      0
lz_tval:        db      0
lz_tval_in:     db      0
lz_mlen:        db      0
lz_moff:        db      0
lz_buflen:      dw      0
lz_bufpos:      dw      0
lz_eof:         db      0
lz_maxlen:      db      0
lz_len:         db      0
lz_posptr:      dw      0
lz_scanptr:     dw      0
lz_scanrem:     dw      0
lz_candptr:     dw      0
lz_remain:      dw      0
lz_prod:        dw      0
lz_mleft:       db      0
lz_histpos:     db      0
lz_ctxs:        ds      527
lz_sqtab:       ds      512
lz_buf:         ds      1024
lz_hist:        ds      256
