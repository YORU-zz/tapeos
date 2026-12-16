; extracted overlay section (segment-backed, seat 0xefa0)
; ===============================================================
; SEGADR addressing
; ===============================================================
; mk_seg: a = segment, hl = offset (0..0x3FFF) -> seg value
mk_seg:
        ld      (seg_tmp_seg), a
        ld      (seg_tmp_off), hl
        ld      a, T_SEG
        call    obj_new
        ld      de, (obj_addr)
        inc     de
        inc     de
        ld      a, (seg_tmp_seg)
        ld      (de), a
        inc     de
        xor     a
        ld      (de), a
        inc     de
        ld      hl, (seg_tmp_off)
        ex      de, hl
        ld      (hl), e
        inc     hl
        ld      (hl), d
        ld      hl, (obj_addr)
        inc     hl
        inc     hl
        ret

; need_seg: hl = value -> a = segment, hl = offset.
; Throws E_TYPE otherwise.
need_seg:
        push    hl
        call    val_type
        cp      9
        jp      nz, throw_type
        pop     hl
        push    hl
        ld      a, (hl)                 ; segment at value+0
        ld      (seg_tmp_seg), a
        inc     hl
        inc     hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ex      de, hl                  ; hl = offset
        pop     de
        ld      a, (seg_tmp_seg)
        ret

; pv_seg: print a segadr value (printer class 9 hook).
pv_seg:
        push    hl
        ld      hl, str_segpre
        call    con_puts
        pop     hl
        push    hl
        ld      a, (hl)
        call    print_hex8
        ld      a, ':'
        call    con_putc
        pop     hl
        push    hl
        ld      a, (hl)
        cp      4
        jp      c, pv_seg_main
        xor     a
        jp      pv_seg_b
pv_seg_main:
        and     3
        add     a, a
        add     a, a
        add     a, a
        add     a, a
        add     a, a
        add     a, a                   ; seg low bits << 6
pv_seg_b:
        ld      b, a
        pop     hl
        inc     hl
        inc     hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      a, d
        or      b
        ld      d, a
        ex      de, hl
        call    print_hex16
        ld      a, '>'
        jp      con_putc

print_hex8:
        push    af
        rrca
        rrca
        rrca
        rrca
        call    print_hex4
        pop     af
        jp      print_hex4
print_hex16:
        push    hl
        ld      a, h
        call    print_hex8
        pop     hl
        ld      a, l
        jp      print_hex8
print_hex4:
        and     0fh
        add     a, '0'
        cp      '9' + 1
        jp      c, ph4_go
        add     a, 'A' - '9' - 1
ph4_go:
        jp      con_putc

; (segadr seg addr): seg 0..255, addr a fixnum address
; pattern (offset = addr & 0x3FFF).
p_segadr:
        call    pa_arg1
        call    need_fix
        ld      (op_a), hl
        ld      hl, (pa_rest)
        call    pa_arg1
        ld      (op_b), hl
        call    pa_end
        ld      hl, (op_a)
        ld      a, h
        or      a
        jp      nz, throw_type
        ld      a, l
        ld      (seg_tmp_seg), a
        ld      hl, (op_b)
        call    need_fix
        ld      a, h
        and     03fh
        ld      h, a
        ld      a, (seg_tmp_seg)
        jp      mk_seg

; (segadr? x)
p_segadrp:
        call    pa_arg1
        push    hl
        call    pa_end
        pop     hl
        call    val_type
        cp      9
        jp      bool_zt

; (paired-address "SEG:ADDR"): hex string form.
p_pairedaddr:
        call    pa_arg1
        push    hl
        call    pa_end
        pop     hl
        call    need_str
        push    hl
        call    str_obj_addr
        ld      (seg_pptr), hl
        pop     hl
        call    str_obj_len
        ld      (seg_plen), hl
        ld      hl, 0
        ld      (seg_pval), hl
ppa_seg:
        ld      hl, (seg_plen)
        ld      a, h
        or      l
        jp      z, throw_type
        dec     hl
        ld      (seg_plen), hl
        ld      hl, (seg_pptr)
        ld      a, (hl)
        inc     hl
        ld      (seg_pptr), hl
        cp      ':'
        jp      z, ppa_addr0
        call    hex_digit
        jp      c, throw_type
        ld      hl, (seg_pval)
        add     hl, hl
        add     hl, hl
        add     hl, hl
        add     hl, hl
        ld      e, a
        ld      d, 0
        add     hl, de
        ld      (seg_pval), hl
        jp      ppa_seg
ppa_addr0:
        ld      hl, (seg_pval)
        ld      a, h
        or      a
        jp      nz, throw_type
        ld      a, l
        ld      (seg_tmp_seg), a
        ld      hl, 0
        ld      (seg_pval), hl
ppa_addr:
        ld      hl, (seg_plen)
        ld      a, h
        or      l
        jp      z, ppa_done
        dec     hl
        ld      (seg_plen), hl
        ld      hl, (seg_pptr)
        ld      a, (hl)
        inc     hl
        ld      (seg_pptr), hl
        call    hex_digit
        jp      c, throw_type
        ld      hl, (seg_pval)
        add     hl, hl
        add     hl, hl
        add     hl, hl
        add     hl, hl
        ld      e, a
        ld      d, 0
        add     hl, de
        ld      (seg_pval), hl
        jp      ppa_addr
ppa_done:
        ld      hl, (seg_pval)
        ld      a, h
        and     03fh
        ld      h, a
        ld      a, (seg_tmp_seg)
        jp      mk_seg

; hex_digit: a = char -> a = 0..15, carry = not hex
hex_digit:
        cp      '0'
        jp      c, hd_bad
        cp      '9' + 1
        jp      c, hd_num
        cp      'A'
        jp      c, hd_bad
        cp      'F' + 1
        jp      c, hd_up
        cp      'a'
        jp      c, hd_bad
        cp      'f' + 1
        jp      nc, hd_bad
        sub     'a' - 10
        ret
hd_num:
        sub     '0'
        ret
hd_up:
        sub     'A' - 10
        ret
hd_bad:
        scf
        ret

; (seg+ segadr n): byte addition with segment carry.
p_segplus:
        call    pa_arg1
        ld      (op_a), hl
        ld      hl, (pa_rest)
        call    pa_arg1
        ld      (op_b), hl
        call    pa_end
        ld      hl, (op_a)
        call    need_seg                ; a = seg, hl = off
        ld      (seg_tmp_seg), a
        ld      de, (op_b)
        push    hl
        ex      de, hl
        call    need_fix
        ex      de, hl
        pop     hl
        add     hl, de                  ; off + n (signed)
        ; normalize into segment carries of 0x4000
psp_norm:
        bit     7, h
        jp      nz, psp_neg
        ld      a, h
        cp      040h
        jp      c, psp_done
        ld      de, 04000h
        or      a
        sbc     hl, de
        ld      a, (seg_tmp_seg)
        inc     a
        ld      (seg_tmp_seg), a
        jp      psp_norm
psp_neg:
        ld      de, 04000h
        add     hl, de
        ld      a, (seg_tmp_seg)
        dec     a
        ld      (seg_tmp_seg), a
        jp      psp_norm
psp_done:
        ld      a, (seg_tmp_seg)
        jp      mk_seg

; (seg-peek segadr) -> byte fixnum
p_segpeek:
        call    pa_arg1
        push    hl
        call    pa_end
        pop     hl
        call    need_seg
        cp      4
        jp      nc, pspk_emm
        ; main memory: addr = seg*0x4000 + offset
        add     a, a
        add     a, a
        add     a, a
        add     a, a
        add     a, a
        add     a, a
        or      h
        ld      h, a
        ld      a, (hl)
        jp      pspk_ret
pspk_emm:
        push    af
        push    hl
        call    emm_present
        jp      c, throw_tape
        pop     hl
        pop     af
        call    seg_seek_emm
        ld      bc, 00d03h
        in      a, (c)
pspk_ret:
        ld      l, a
        ld      h, 0
        add     hl, hl
        inc     hl
        ret

; (seg-poke segadr byte) -> #t
p_segpoke:
        call    pa_arg1
        ld      (op_a), hl
        ld      hl, (pa_rest)
        call    pa_arg1
        ld      (op_b), hl
        call    pa_end
        ld      hl, (op_b)
        call    need_fix
        ld      a, l
        ld      (seg_pbyte), a
        ld      hl, (op_a)
        call    need_seg
        cp      4
        jp      nc, pspo_emm
        add     a, a
        add     a, a
        add     a, a
        add     a, a
        add     a, a
        add     a, a
        or      h
        ld      h, a
        ld      a, (seg_pbyte)
        ld      (hl), a
        jp      ret_true
pspo_emm:
        push    af
        push    hl
        call    emm_present
        jp      c, throw_tape
        pop     hl
        pop     af
        call    seg_seek_emm
        ld      bc, 00d03h
        ld      a, (seg_pbyte)
        out     (c), a
        jp      ret_true

; ===============================================================
; primitive registration ABI
; ===============================================================
; abi_table holds up to 32 registered body addresses.  A
; registered primitive is a T_PRIM object with index
; 128+slot; the generated core's prim_apply sends those
; indexes to abi_dispatch.  The body convention is the
; core primitive convention: HL = argument list on entry
; (also in (pa_args)), HL = value on return, errors via
; err_throw.  Helper addresses are published in the ABI
; header block at image+3.
abi_dispatch:
        sub     128
        ld      e, a
        ld      d, 0
        ld      hl, abi_table
        add     hl, de
        add     hl, de
        ld      a, (hl)
        inc     hl
        ld      h, (hl)
        ld      l, a
        push    hl
        ld      hl, (pa_args)
        ret

; abi_register: hl = body address -> hl = procedure value.
; Throws E_HEAP when the table is full.
abi_register:
        ld      (abi_addr), hl
        ld      a, (abi_count)
        cp      32
        jp      nc, throw_heap
        ld      e, a
        ld      d, 0
        ld      hl, abi_table
        add     hl, de
        add     hl, de
        ld      de, (abi_addr)
        ld      (hl), e
        inc     hl
        ld      (hl), d
        ld      a, (abi_count)
        add     a, 128
        ld      (abi_index), a
        ld      a, (abi_count)
        inc     a
        ld      (abi_count), a
        ld      a, T_PRIM
        call    obj_new
        ld      de, (obj_addr)
        inc     de
        inc     de
        ld      a, (abi_index)
        ld      (de), a
        inc     de
        xor     a
        ld      (de), a
        ld      hl, (obj_addr)
        inc     hl
        inc     hl
        ret

; (primitive '(seg addr)) / (primitive "SEG:ADDR") /
; (primitive addr): register machine code as a procedure.
; Only main-memory segments (0..3) can hold code.
p_primitive:
        call    pa_arg1
        push    hl
        call    pa_end
        pop     hl
        push    hl
        call    val_type
        cp      3
        jp      z, ppr_list
        cp      5
        jp      z, ppr_str
        cp      1
        jp      z, ppr_fix
        jp      throw_type
ppr_fix:
        pop     hl
        call    need_fix
        jp      abi_register
ppr_str:
        pop     hl
        ; reuse the paired-address parser on a 1-arg list
        ld      de, 0
        call    mk_cons
        call    p_pairedaddr
        jp      ppr_segval
ppr_list:
        pop     hl
        ; '(seg addr): build a segadr then register
        push    hl
        call    car_hl
        call    need_fix
        ld      (op_a), hl
        pop     hl
        call    cdr_hl
        call    car_hl
        call    need_fix
        ld      a, h
        and     03fh
        ld      h, a
        ld      (seg_tmp_off), hl
        ld      hl, (op_a)
        ld      a, h
        or      a
        jp      nz, throw_type
        ld      a, l
        ld      hl, (seg_tmp_off)
        call    mk_seg
ppr_segval:
        call    need_seg
        cp      4
        jp      nc, throw_type          ; code must be in RAM
        add     a, a
        add     a, a
        add     a, a
        add     a, a
        add     a, a
        add     a, a
        or      h
        ld      h, a
        jp      abi_register

