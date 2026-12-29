; ybcore.inc - YAHBI executor core: errors, statement loop,
FN_MAX          equ     8
; expression evaluator, variables, strings.
; ---------------------------------------------------------------

; ---- errors ----
; Each entry loads a 2-char code and jumps to error_raise.
err_syntax:
        ld      a, 'S'
        ld      (err_c1), a
        ld      a, 'N'
        jr      err_set2
err_func:
        ld      a, 'F'
        ld      (err_c1), a
        ld      a, 'C'
        jr      err_set2
err_div0:
        ld      a, '/'
        ld      (err_c1), a
        ld      a, '0'
        jr      err_set2
err_overflow:
        ld      a, 'O'
        ld      (err_c1), a
        ld      a, 'V'
        jr      err_set2
err_type:
        ld      a, 'T'
        ld      (err_c1), a
        ld      a, 'M'
        jr      err_set2
err_mem:
        ld      a, 'O'
        ld      (err_c1), a
        ld      a, 'M'
        jr      err_set2
err_undefl:
        ld      a, 'U'
        ld      (err_c1), a
        ld      a, 'L'
        jr      err_set2
err_nodata:
        ld      a, 'O'
        ld      (err_c1), a
        ld      a, 'D'
        jr      err_set2
err_ret:
        ld      a, 'R'
        ld      (err_c1), a
        ld      a, 'G'
        jr      err_set2
err_next:
        ld      a, 'N'
        ld      (err_c1), a
        ld      a, 'F'
        jr      err_set2
err_redim:
        ld      a, 'D'
        ld      (err_c1), a
        ld      a, 'D'
        jr      err_set2
err_subscr:
        ld      a, 'B'
        ld      (err_c1), a
        ld      a, 'S'
        jr      err_set2
err_str:
        ld      a, 'S'
        ld      (err_c1), a
        ld      a, 'T'
        jr      err_set2
err_cont:
        ld      a, 'C'
        ld      (err_c1), a
        ld      a, 'N'
        jr      err_set2
err_disk:
        ld      a, 'D'
        ld      (err_c1), a
        ld      a, 'K'
        jr      err_set2
err_set2:
        ld      (err_c2), a
error_raise:
        ld      sp, (err_sp)
        call    prt_crlf
        ld      a, '?'
        call    prt_a
        ld      a, (err_c1)
        call    prt_a
        ld      a, (err_c2)
        call    prt_a
        ld      hl, msg_error
        call    prt_str
        ld      hl, (cur_line)
        ld      a, h
        or      l
        jr      z, er_done
        ld      hl, msg_in
        call    prt_str
        ld      hl, (cur_line)
        inc     hl
        inc     hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        call    prt_u16de
        call    prt_crlf
er_done:
        xor     a
        ld      (run_flag), a
        jp      repl_prompt
err_c1: db 0
err_c2: db 0
msg_error: db " Error", 13, 10, 0
msg_in: db " in ", 0

; prt_u16de: print DE as unsigned decimal
prt_u16de:
        ld      hl, numbuf + 5
        ld      (pu_ptr), hl
        inc     hl
        xor     a
        ld      (hl), a             ; NUL at numbuf+6
        ld      b, 0
pu16_l:   ld      a, d
        or      e
        jr      z, pu_p
        push    bc
        ld      h, d
        ld      l, e
        ld      de, 10
        call    div16               ; HL = quot, A = rem
        ex      de, hl              ; DE = quotient
        add     a, '0'
        ld      hl, (pu_ptr)
        ld      (hl), a
        dec     hl
        ld      (pu_ptr), hl
        pop     bc
        inc     b
        jr      pu16_l
pu_p:   ld      a, b
        or      a
        jr      nz, pu_go
        ld      a, '0'
        jp      prt_a
pu_go:  ld      hl, (pu_ptr)
        inc     hl
        jp      prt_str
pu_ptr: dw 0
; div16: HL = HL / E (E = divisor, 10 for decimal);
; A = remainder, HL = quotient.
div16:
        ld      b, 16
        xor     a
dv_l:   add     hl, hl
        rla
        cp      e
        jr      c, dv_n
        sub     e
        inc     hl
dv_n:   djnz    dv_l
        ret
numbuf: ds 8

; ===============================================================
; executor core
; ===============================================================
; exec_statements: run from (exec_ptr)/(cur_line) until the
; program ends (END / fall off the last line) or, in
; immediate mode, until the token stream ends.
exec_statements:
        ld      (exec_sp), sp
exec_loop:
        ld      hl, (exec_ptr)
exl_sp: ld      a, (hl)
        cp      ' '
        jr      nz, exl_go
        inc     hl
        jr      exl_sp
exl_go: ld      (exec_ptr), hl
        ld      (stmt_tok_ptr), hl
        ld      a, (hl)
        or      a
        jr      z, ex_next_line
        cp      ':'
        jr      z, ex_colon
        inc     hl
        ld      (exec_ptr), hl
        call    stmt_dispatch
        jr      exec_loop
stmt_tok_ptr: dw 0
ex_colon:
        inc     hl
        ld      (exec_ptr), hl
        jr      exec_loop
ex_next_line:
        ld      hl, (cur_line)
        ld      a, h
        or      l
        jr      z, ex_done          ; immediate: finished
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        dec     hl
        ld      a, d
        or      e
        jr      z, ex_prog_end
        add     hl, de
        ; HL = next record: if it is the end marker (length
        ; 0), the program is finished - do not step into its
        ; "body" (whatever bytes lie beyond the program).
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        dec     hl
        ld      a, d
        or      e
        jr      z, ex_prog_end
        ld      (cur_line), hl
        inc     hl
        inc     hl
        inc     hl
        inc     hl
        ld      (exec_ptr), hl
        jr      exec_loop
ex_prog_end:
ex_done:
        ret
; end_program: unwind to exec_statements' caller.
end_program:
        ld      sp, (exec_sp)
        ret
exec_sp: dw 0

; stmt_dispatch: A = statement token (exec_ptr already past
; it).  Non-token bytes: a letter means implicit LET.
stmt_dispatch:
        cp      080h
        jr      nc, sd_table
        ; implicit LET: rewind exec_ptr by 1
        ld      hl, (exec_ptr)
        dec     hl
        ld      (exec_ptr), hl
        jp      st_let
sd_table:
        sub     080h
        ld      l, a
        ld      h, 0
        add     hl, hl
        ld      de, stmt_table
        add     hl, de
        ld      a, (hl)
        inc     hl
        ld      h, (hl)
        ld      l, a
        jp      (hl)
stmt_table:
        dw st_end, st_rem, st_let, st_print, st_input
        dw st_goto, st_gosub, st_return, st_if, st_for
        dw st_next, st_while, st_wend, st_data, st_read
        dw st_restore, st_dim, st_def, st_on, st_stop
        dw st_cont, st_new, st_list, st_run, st_delete
        dw st_clear, st_load, st_save, st_files, st_cload
        dw st_csave, st_locate, st_cls, st_color, st_beep
        dw st_poke, st_call, st_swap, st_linput, st_bye
        dw st_else, st_then_tok
        ; T_TO/T_STEP/T_FN and operator tokens are not
        ; statements:
        dw err_syntax, err_syntax, err_syntax
        dw err_syntax, err_syntax, err_syntax
        dw err_syntax, err_syntax, err_syntax
        dw err_syntax, err_syntax
        ; 0xb5..0xbb graphics / music (B36), rest unused
        dw st_pset, st_line, st_circle, st_screen
        dw st_play, st_play, st_paint, err_syntax
        dw err_syntax, err_syntax
        ; function tokens in statement position:
        dw err_syntax, err_syntax, err_syntax, err_syntax
        dw err_syntax, err_syntax, err_syntax, err_syntax
        dw err_syntax, err_syntax, err_syntax, err_syntax
        dw err_syntax, err_syntax, err_syntax, err_syntax
        dw err_syntax, err_syntax, err_syntax, err_syntax
        dw err_syntax, err_syntax, err_syntax, err_syntax
        dw err_syntax, err_syntax, err_syntax, err_syntax
        dw err_syntax, err_syntax, err_syntax
st_then_tok:                    ; THEN as a statement start
        ret                     ; (IF handles THEN itself;
                                ; a bare THEN is a no-op)
st_else:                        ; ELSE reached by fall-through
        ; skip to end of line
        jp      skip_to_eol
skip_to_eol:
        ld      hl, (exec_ptr)
        ld      a, (hl)
        or      a
        ret     z
        inc     hl
        ld      (exec_ptr), hl
        jr      skip_to_eol

; token stream helpers
nxtok:                          ; A = next token, advance
        call    skip_sp_tok
        ld      hl, (exec_ptr)
        ld      a, (hl)
        inc     hl
        ld      (exec_ptr), hl
        ret
peekok:                         ; A = next token, no advance
        call    skip_sp_tok
        ld      hl, (exec_ptr)
        ld      a, (hl)
        ret
skip_sp_tok:                    ; spaces are insignificant
        ld      hl, (exec_ptr)  ; in the token stream
spt_l:  ld      a, (hl)
        cp      ' '
        jr      nz, spt_d
        inc     hl
        jr      spt_l
spt_d:  ld      (exec_ptr), hl
        ret
expect:                         ; A = wanted byte
        ld      b, a
        call    nxtok
        cp      b
        jp      nz, err_syntax
        ret
curline_no:                     ; DE = current line number
        ld      hl, (cur_line)      ; (0 if immediate)
        ld      a, h
        or      l
        jr      z, cln_z
        inc     hl
        inc     hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ret
cln_z:  ld      de, 0
        ret

; ===============================================================
; value stack (24 entries x 7 bytes)
; entry: [type][num: 5 bytes FP | str: ptr(2) len(2) pad]
; ===============================================================
push_num:                       ; FAC -> stack
        ld      hl, (vsp)
        ld      de, vstack_end
        ld      a, l
        cp      e
        jr      nz, ps_ok
        ld      a, h
        cp      d
        jp      z, err_mem
ps_ok:  ld      (hl), VT_NUM
        inc     hl
        ex      de, hl
        ld      hl, fac
        ld      bc, 5
        ldir
        ex      de, hl
        inc     hl                  ; pad byte (7-byte entry)
        ld      (vsp), hl
        ret
push_num_hl:                    ; (HL) FP5 -> stack
        ld      de, fac
        ld      bc, 5
        ldir
        jr      push_num
push_str:                       ; HL = ptr, BC = len
        push    hl
        push    bc
        ld      hl, (vsp)
        ld      de, vstack_end
        ld      a, l
        cp      e
        jr      nz, pss_ok
        ld      a, h
        cp      d
        jp      z, err_mem
pss_ok: ld      (hl), VT_STR
        inc     hl
        pop     bc
        pop     de                  ; DE = ptr
        ld      (hl), e
        inc     hl
        ld      (hl), d
        inc     hl
        ld      (hl), c
        inc     hl
        ld      (hl), b
        inc     hl
        inc     hl                  ; pad byte
        inc     hl                  ; pad byte 2 (7-byte entry)
        ld      (vsp), hl
        ret
pop_num:                        ; -> FAC; err_type if string
        ld      hl, (vsp)
        ld      de, -7
        add     hl, de
        ld      (vsp), hl
        ld      a, (hl)
        cp      VT_STR
        jp      z, err_type
        inc     hl
        ld      de, fac
        ld      bc, 5
        ldir
        ret
pop_str:                        ; -> HL = ptr, BC = len
        ld      hl, (vsp)
        ld      de, -7
        add     hl, de
        ld      (vsp), hl
        ld      a, (hl)
        cp      VT_STR
        jp      nz, err_type
        inc     hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        inc     hl
        ld      c, (hl)
        inc     hl
        ld      b, (hl)
        ex      de, hl
        ret
pop_discard:
        ld      hl, (vsp)
        ld      de, -7
        add     hl, de
        ld      (vsp), hl
        ret
peek_type:                      ; A = type of stack top
        ld      hl, (vsp)
        ld      de, -7
        add     hl, de
        ld      a, (hl)
        ret

; ===============================================================
; variables
; ===============================================================
; Entry (16 bytes): +0..7 name (space padded, uppercase),
; +8 type (VT_* | 080h if array), +9 ndims (arrays),
; scalar: +10..14 FP5 / int FP5 / str ptr(2)+len(2)
; array:  +10 dim1 count(2), +12 dim2 count(2),
;         +14 data ptr(2)
clear_vars:
        ld      a, (scm_state)
        cp      1
        ld      hl, 0
        jr      nz, cv_hf
        ld      hl, 0c800h
cv_hf:  ld      (heap_floor), hl
        ld      hl, (txt_top)
        inc     hl
        inc     hl
        ld      (var_base), hl
        ld      (var_top), hl
        ld      hl, (himem)
        ld      (str_top), hl
        ld      hl, vstack
        ld      (vsp), hl
        xor     a
        ld      (gsp), a
        ld      (fsp), a
        ld      (wsp), a
        ld      (fn_depth), a
        ld      hl, fn_table
        ld      b, FN_MAX * 22
cv_z:   ld      (hl), a
        inc     hl
        djnz    cv_z
        call    data_reset
        ret
; find_var: (vname) = 8-char name, A = type byte wanted.
; -> HL = entry.  Creates the entry if missing and
; (var_create) != 0; else carry set when missing.
find_var:
        ld      (fv_type), a
        ld      hl, (var_base)
fv_l:   ld      de, (var_top)
        ld      a, l
        sub     e
        ld      a, h
        sbc     a, d
        jr      nc, fv_new          ; HL >= var_top: end
fv_cmp2:
fv_cmp: push    hl
        ld      de, vname
        ld      b, 8
fv_c:   ld      a, (de)
        cp      (hl)
        jr      nz, fv_nc
        inc     hl
        inc     de
        djnz    fv_c
        ld      a, (fv_type)
        cp      (hl)
        jr      nz, fv_nc
        pop     hl
        or      a
        ret
fv_nc:  pop     hl
        ld      de, 16
        add     hl, de
        jr      fv_l
fv_new: ld      a, (var_create)
        or      a
        jr      z, fv_miss
        ld      hl, (var_top)
        push    hl
        ex      de, hl              ; DE = entry (dest)
        ld      hl, vname           ; HL = name (source)
        ld      bc, 8
        ldir
        ex      de, hl              ; HL = entry + 8
        ld      a, (fv_type)
        ld      (hl), a
        inc     hl
        xor     a
        ld      b, 7
fv_z:   ld      (hl), a
        inc     hl
        djnz    fv_z
        ld      hl, (var_top)
        ld      de, 16
        add     hl, de
        ld      (var_top), hl
        ; bounds: var_top + 64 < str_top and < var_limit
        ld      de, 64
        add     hl, de
        ld      de, (str_top)
        or      a
        sbc     hl, de
        jp      nc, err_mem
        ld      hl, (var_top)
        ld      de, 64
        add     hl, de
        ld      de, (var_limit)
        or      a
        sbc     hl, de
        jp      nc, err_mem
        pop     hl
        or      a
        ret
fv_miss:
        scf
        ret
fv_type: db 0
var_create: db 1
; alloc_bytes: BC = count -> HL = block at var_top
alloc_bytes:
        ; round BC up to a multiple of 16: variable
        ; entries and data blocks stay on a 16-byte grid
        ; so find_var can walk with a fixed stride.
        ld      a, c
        add     a, 15
        ld      c, a
        ld      a, b
        adc     a, 0
        ld      b, a
        ld      a, c
        and     0f0h
        ld      c, a
        ld      hl, (var_top)
        push    hl
        add     hl, bc
        ld      (var_top), hl
        ld      de, (str_top)
        or      a
        sbc     hl, de
        jp      nc, err_mem
        ld      hl, (var_top)
        ld      de, (var_limit)
        or      a
        sbc     hl, de
        jp      nc, err_mem
        pop     hl
        ret
; parse_var_name: from exec_ptr.  Fills (vname) (8 chars,
; space padded) and (vn_type) from the suffix:
; '%' -> VT_INT, '$' -> VT_STR, '#' -> VT_NUM, none -> NUM.
; Advances exec_ptr past name+suffix.
parse_var_name:
        call    skip_sp_tok
        ld      hl, vname
        ld      b, 8
        ld      a, ' '
pv_fill:
        ld      (hl), a
        inc     hl
        djnz    pv_fill
        ld      hl, (exec_ptr)
        ld      de, vname
        ld      c, 0                ; stored chars
pv_l:   ld      a, (hl)
        call    kw_isalnum
        jr      nc, pv_sfx
        ld      a, c
        cp      8
        jr      nc, pv_skip
        ld      a, (hl)
        ld      (de), a
        inc     de
        inc     c
pv_skip:
        inc     hl
        jr      pv_l
pv_sfx: ld      (exec_ptr), hl
        xor     a
        ld      (vn_type), a        ; VT_NUM
        ld      a, (hl)
        cp      '%'
        jr      z, pv_int
        cp      '$'
        jr      z, pv_str
        cp      '#'
        jr      z, pv_hash
        ret
pv_int: ld      a, VT_INT
        ld      (vn_type), a
        inc     hl
        ld      (exec_ptr), hl
        ret
pv_str: ld      a, VT_STR
        ld      (vn_type), a
        inc     hl
        ld      (exec_ptr), hl
        ret
pv_hash:
        inc     hl
        ld      (exec_ptr), hl
        ret
vn_type: db 0
; get_var_addr: scalar variable (vname)/(vn_type) ->
; HL = entry, DE = value address (entry+10).
get_var_addr:
        ld      a, (vn_type)
        call    find_var
        jp      c, err_syntax       ; cannot happen (create)
        ld      de, 10
        ex      de, hl
        add     hl, de
        ex      de, hl              ; DE = entry+10, HL = entry
        ret
; array element: (vname)/(vn_type), indices on entry to
; this routine are in (idx1),(idx2) with (nidx) count.
; -> HL = element value address.  Auto-DIMs to 10s when
; the array has no data yet.
array_addr:
        ld      a, (vn_type)
        or      080h
        call    find_var
        jp      c, err_syntax
        ld      (arr_entry), hl
        ld      de, 14
        add     hl, de
        ld      a, (hl)
        inc     hl
        or      (hl)
        jp      nz, aa_have
        ; auto-DIM
        ld      hl, (arr_entry)
        ld      a, (nidx)
        ld      de, 9
        add     hl, de
        ld      (hl), a             ; ndims
        inc     hl
        ld      a, 11
        ld      (hl), a             ; dim1 count = 11
        inc     hl
        xor     a
        ld      (hl), a
        inc     hl
        ld      a, (nidx)
        cp      2
        jr      z, aa_d2
        xor     a
        ld      (hl), a
        inc     hl
        ld      (hl), a
        jr      aa_alloc
aa_d2:  ld      a, 11
        ld      (hl), a
        inc     hl
        xor     a
        ld      (hl), a
aa_alloc:
        ; total elements = dim1 * (dim2 or 1)
        ld      hl, (arr_entry)
        ld      de, 10
        add     hl, de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)             ; DE = dim1 count
        inc     hl
        ld      a, (hl)
        inc     hl
        ld      h, (hl)
        ld      l, a                ; HL = dim2 count
        ld      a, h
        or      l
        jr      nz, aa_mul
        ld      hl, 1
aa_mul: call    mul16               ; HL = DE * HL
        ; bytes = elements * elemsize
        ld      a, (vn_type)
        cp      VT_STR
        ld      bc, 4
        jr      z, aa_sz
        ld      bc, 5
aa_sz:  call    mul16b              ; HL = HL * BC
        ld      b, h
        ld      c, l
        call    alloc_bytes         ; HL = data block
        push    hl
        ld      b, h
        ld      c, l
        ; zero the block (BC was size; recompute)
        pop     hl
        push    hl
        ex      de, hl
        ld      hl, (var_top)
        or      a
        sbc     hl, de
        ld      b, h
        ld      c, l                ; BC = size
        pop     hl
        push    hl
        xor     a
aa_zl:  ld      (hl), a
        inc     hl
        dec     bc
        ld      a, b
        or      c
        jr      nz, aa_zl2
        jr      aa_zd
aa_zl2: ld      a, 0
        jr      aa_zl
aa_zd:  pop     hl
        ld      de, (arr_entry)
        ld      a, e
        ; store data ptr at entry+14: need entry-relative
        ex      de, hl
        ld      bc, 14
        add     hl, bc
        ld      (hl), e
        inc     hl
        ld      (hl), d
aa_have:
        ; bounds check + address computation
        ld      hl, (arr_entry)
        ld      de, 9
        add     hl, de
        ld      a, (hl)             ; ndims
        ld      b, a
        ld      a, (nidx)
        cp      b
        jp      nz, err_subscr
        inc     hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)             ; dim1 count
        ld      hl, (idx1)
        or      a
        sbc     hl, de
        jp      nc, err_subscr
        ld      hl, (idx1)
        ld      a, (nidx)
        cp      2
        jr      nz, aa_addr
        ; offset = idx1 + idx2 * dim1count
        ld      hl, (arr_entry)
        ld      de, 12
        add     hl, de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)             ; dim2 count (unused)
        ld      hl, (arr_entry)
        ld      de, 10
        add     hl, de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)             ; dim1 count
        ld      hl, (idx2)
        call    mul16               ; HL = idx2 * dim1
        ld      de, (idx1)
        add     hl, de
aa_addr:
        ; HL = element index; addr = data + idx * esize
        ld      a, (vn_type)
        cp      VT_STR
        ld      bc, 4
        jr      z, aa_es
        ld      bc, 5
aa_es:  call    mul16b              ; HL = idx * esize
        ld      de, (arr_entry)
        ex      de, hl
        ld      bc, 14
        add     hl, bc
        ld      a, (hl)
        inc     hl
        ld      h, (hl)
        ld      l, a                ; data ptr
        add     hl, de
        ret
arr_entry: dw 0
idx1: dw 0
idx2: dw 0
nidx: db 0
; mul16: HL = HL * DE (16-bit, wraps)
mul16:
        ld      b, h
        ld      c, l                ; BC = HL operand
        ld      hl, 0
        ld      a, 16
m16_l:  add     hl, hl
        ex      de, hl
        add     hl, hl
        ex      de, hl
        jr      nc, m16_n
        add     hl, bc
m16_n:  dec     a
        jr      nz, m16_l
        ret
; mul16b: HL = HL * BC
mul16b:
        ex      de, hl
        ld      h, b
        ld      l, c
        jp      mul16

; ===============================================================
; expression evaluator
; ===============================================================
eval_expr:
        jp      ev_or
ev_or:
        call    ev_and
eo_l:   call    peekok
        cp      T_OR
        ret     nz
        call    nxtok
        call    ev_and
        call    op_or
        jr      eo_l
ev_and:
        call    ev_not
ea_l:   call    peekok
        cp      T_AND
        ret     nz
        call    nxtok
        call    ev_not
        call    op_and
        jr      ea_l
ev_not:
        call    peekok
        cp      T_NOT
        jr      nz, ev_cmp
        call    nxtok
        call    ev_not
        jp      op_not
ev_cmp:
        call    ev_add
        call    peekok
        cp      '='
        jr      z, ec_eq
        cp      '<'
        jr      z, ec_lt
        cp      '>'
        jr      z, ec_gt
        ret
ec_eq:  call    nxtok
        xor     a
        jr      ec_do
ec_lt:  call    nxtok
        call    peekok
        cp      '='
        jr      z, ec_le
        cp      '>'
        jr      z, ec_ne
        ld      a, 1
        jr      ec_do
ec_le:  call    nxtok
        ld      a, 2
        jr      ec_do
ec_ne:  call    nxtok
        ld      a, 5
        jr      ec_do
ec_gt:  call    nxtok
        call    peekok
        cp      '='
        jr      z, ec_ge
        ld      a, 4
        jr      ec_do
ec_ge:  call    nxtok
        ld      a, 3
ec_do:  ld      (cmp_op), a
        call    ev_add
        jp      op_cmp
cmp_op: db 0
ev_add:
        call    ev_mul
ead_l:  call    peekok
        cp      '+'
        jr      z, ead_p
        cp      '-'
        jr      z, ead_m
        ret
ead_p:  call    nxtok
        call    ev_mul
        call    op_add
        jr      ead_l
ead_m:  call    nxtok
        call    ev_mul
        call    op_sub
        jr      ead_l
ev_mul:
        call    ev_pow
emu_l:  call    peekok
        cp      '*'
        jr      z, emu_m
        cp      '/'
        jr      z, emu_d
        cp      T_MOD
        jr      z, emu_mod
        ret
emu_m:  call    nxtok
        call    ev_pow
        call    op_mul
        jr      emu_l
emu_d:  call    nxtok
        call    ev_pow
        call    op_div
        jr      emu_l
emu_mod:
        call    nxtok
        call    ev_pow
        call    op_mod
        jr      emu_l
ev_pow:
        call    ev_unary
        call    peekok
        cp      '^'
        ret     nz
        call    nxtok
        call    ev_pow
        jp      op_pow
ev_unary:
        call    peekok
        cp      '-'
        jr      z, eu_neg
        cp      '+'
        jr      z, eu_pos
        jp      ev_primary
eu_neg: call    nxtok
        call    ev_unary
        jp      op_neg
eu_pos: call    nxtok
        jr      ev_unary
ev_primary:
        call    nxtok
        cp      '"'
        jr      z, ep_str
        cp      '('
        jr      z, ep_paren
        cp      T_FN
        jp      z, ep_fn
        cp      0c0h
        jp      nc, ep_func
        cp      '0'
        jr      c, ep_nn
        cp      '9' + 1
        jr      c, ep_num
ep_nn:  cp      '.'
        jr      z, ep_num
        cp      'A'
        jp      c, err_syntax
        cp      'Z' + 1
        jp      nc, err_syntax
        ld      hl, (exec_ptr)
        dec     hl
        ld      (exec_ptr), hl
        jp      ep_var
ep_str:
        ld      hl, (exec_ptr)
        ld      (ep_sptr), hl
        ld      bc, 0
ep_sl:  ld      a, (hl)
        or      a
        jr      z, ep_sd
        cp      '"'
        jr      z, ep_sd
        inc     hl
        inc     bc
        jr      ep_sl
ep_sd:  ld      a, (hl)
        or      a
        jr      z, ep_s2
        inc     hl
ep_s2:  ld      (exec_ptr), hl
        ld      a, b
        or      a
        jp      nz, err_str
        ld      hl, (ep_sptr)
        jp      push_str
ep_sptr: dw 0
ep_paren:
        call    eval_expr
        ld      a, ')'
        jp      expect
ep_num:
        ld      hl, (exec_ptr)
        dec     hl
        call    fp_parse
        jp      c, err_syntax
        ld      (exec_ptr), hl
        jp      push_num
ep_var:
        call    parse_var_name
        call    peekok
        cp      '('
        jr      z, ep_array
        call    get_var_addr        ; HL=entry, DE=addr
        ld      a, (vn_type)
        cp      VT_STR
        jr      z, ep_vstr
        ex      de, hl
        jp      push_num_hl
ep_vstr:
        ex      de, hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        inc     hl
        ld      c, (hl)
        inc     hl
        ld      b, (hl)
        ex      de, hl
        jp      push_str
ep_array:
        call    parse_indices
        call    array_addr
        ld      a, (vn_type)
        cp      VT_STR
        jr      z, ep_astr
        jp      push_num_hl
ep_astr:
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        inc     hl
        ld      c, (hl)
        inc     hl
        ld      b, (hl)
        ex      de, hl
        jp      push_str
; parse_indices: '(' already peeked; consumes through ')'.
parse_indices:
        ld      hl, vname
        ld      b, 4
pi_sv:  ld      e, (hl)
        inc     hl
        ld      d, (hl)
        inc     hl
        push    de
        djnz    pi_sv
        ld      a, (vn_type)
        push    af
        call    nxtok               ; '('
        xor     a
        ld      (nidx), a
pi_l:   call    eval_expr
        call    pop_num
        call    fp_trunc2
        call    fp_to_i16
        jp      c, err_subscr
        bit     7, h
        jp      nz, err_subscr
        ld      a, (nidx)
        or      a
        jr      z, pi_1
        ld      (idx2), hl
        jr      pi_2
pi_1:   ld      (idx1), hl
pi_2:   ld      a, (nidx)
        inc     a
        ld      (nidx), a
        cp      3
        jp      nc, err_subscr
        call    nxtok
        cp      ','
        jr      z, pi_l
        cp      ')'
        jp      nz, err_syntax
        pop     af
        ld      (vn_type), a
        ld      hl, vname + 8
        ld      b, 4
pi_rs:  pop     de
        dec     hl
        ld      (hl), d
        dec     hl
        ld      (hl), e
        djnz    pi_rs
        ret

; ---- binary / unary operators ----
pop_int:                        ; -> HL (trunc, checked)
        call    pop_num
        call    fp_trunc2
        call    fp_to_i16
        jp      c, err_func
        ret
push_int:                       ; HL ->
        call    fp_from_i16
        jp      push_num
pop2_num:                       ; right -> op_tmp, left -> FAC,
                                ; farg = op_tmp
        call    pop_num
        ld      de, op_tmp
        call    fp_save
        call    pop_num
        ld      hl, op_tmp
        jp      fp_ld_arg
op_add:
        call    peek_type
        cp      VT_STR
        jr      z, oa_str
        call    pop2_num
        call    fp_add
        jp      c, err_overflow
        jp      push_num
oa_str:
        call    pop_str
        ld      (op_rptr), hl
        ld      (op_rlen), bc
        call    pop_str
        ld      (op_lptr), hl
        ld      (op_llen), bc
        ld      hl, (op_llen)
        ld      de, (op_rlen)
        add     hl, de
        ld      a, h
        or      a
        jp      nz, err_str
        ld      b, h
        ld      c, l
        call    str_alloc           ; HL = new block
        push    hl
        ex      de, hl
        ld      hl, (op_lptr)
        ld      bc, (op_llen)
        ld      a, b
        or      c
        jr      z, oa_2
        ldir
oa_2:   ld      hl, (op_rptr)
        ld      bc, (op_rlen)
        ld      a, b
        or      c
        jr      z, oa_3
        ldir
oa_3:   pop     hl                  ; block
        push    hl
        ld      hl, (op_llen)
        ld      de, (op_rlen)
        add     hl, de
        ld      b, h
        ld      c, l
        pop     hl
        jp      push_str
op_rptr: dw 0
op_rlen: dw 0
op_lptr: dw 0
op_llen: dw 0
op_sub:
        call    pop2_num
        call    fp_sub
        jp      c, err_overflow
        jp      push_num
op_mul:
        call    pop2_num
        call    fp_mul
        jp      c, err_overflow
        jp      push_num
op_div:
        call    pop2_num
        call    fp_div
        jp      c, err_overflow
        jp      push_num
op_pow:
        call    pop2_num
        call    fp_pow
        jp      push_num
op_mod:
        call    pop_int
        ld      (op_r), hl
        call    pop_int             ; HL = left
        ld      de, (op_r)
        ld      a, d
        or      e
        jp      z, err_div0
        call    imod
        jp      push_int
op_r:   dw 0
; imod: HL = HL mod DE (sign follows dividend)
imod:
        ld      a, h
        ld      (im_sign), a
        bit     7, h
        jr      z, im_p1
        ld      a, l
        cpl
        ld      l, a
        ld      a, h
        cpl
        ld      h, a
        inc     hl
im_p1:  bit     7, d
        jr      z, im_p2
        ld      a, e
        cpl
        ld      e, a
        ld      a, d
        cpl
        ld      d, a
        inc     de
im_p2:  ; HL = HL mod DE (unsigned)
        ld      b, 16
        xor     a
        ld      (im_rem), a
        ld      (im_rem + 1), a
im_l:   add     hl, hl
        ld      a, (im_rem)
        rla
        ld      (im_rem), a
        ld      a, (im_rem + 1)
        rla
        ld      (im_rem + 1), a
        push    hl
        ld      hl, (im_rem)
        or      a
        sbc     hl, de
        jr      c, im_n
        ld      (im_rem), hl
im_n:   pop     hl
        djnz    im_l
        ld      hl, (im_rem)
        ld      a, (im_sign)
        and     080h
        ret     z
        ld      a, l
        cpl
        ld      l, a
        ld      a, h
        cpl
        ld      h, a
        inc     hl
        ret
im_rem: dw 0
im_sign: db 0
op_and:
        call    pop_int
        ld      (op_r), hl
        call    pop_int
        ld      de, (op_r)
        ld      a, l
        and     e
        ld      l, a
        ld      a, h
        and     d
        ld      h, a
        jp      push_int
op_or:
        call    pop_int
        ld      (op_r), hl
        call    pop_int
        ld      de, (op_r)
        ld      a, l
        or      e
        ld      l, a
        ld      a, h
        or      d
        ld      h, a
        jp      push_int
op_xor:
        call    pop_int
        ld      (op_r), hl
        call    pop_int
        ld      de, (op_r)
        ld      a, l
        xor     e
        ld      l, a
        ld      a, h
        xor     d
        ld      h, a
        jp      push_int
op_not:
        call    pop_int
        ld      a, l
        cpl
        ld      l, a
        ld      a, h
        cpl
        ld      h, a
        jp      push_int
op_neg:
        call    pop_num
        call    fp_neg
        jp      push_num
op_cmp:
        call    peek_type
        cp      VT_STR
        jr      z, oc_str
        call    pop2_num
        call    fp_cmp              ; A = -1/0/1
        jr      oc_eval
oc_str:
        call    pop_str
        ld      (op_rptr), hl
        ld      (op_rlen), bc
        call    pop_str
        ld      (op_lptr), hl
        ld      (op_llen), bc
        call    str_cmp             ; A = -1/0/1
oc_eval:
        ld      (oc_r), a
        ld      a, (cmp_op)
        or      a
        jr      z, oc_eq
        dec     a
        jr      z, oc_lt
        dec     a
        jr      z, oc_le
        dec     a
        jr      z, oc_ge
        dec     a
        jr      z, oc_gt
        ; NE
        ld      a, (oc_r)
        or      a
        jr      nz, oc_true
        jr      oc_false
oc_eq:  ld      a, (oc_r)
        or      a
        jr      z, oc_true
        jr      oc_false
oc_lt:  ld      a, (oc_r)
        cp      -1
        jr      z, oc_true
        jr      oc_false
oc_le:  ld      a, (oc_r)
        cp      1
        jr      z, oc_false
        jr      oc_true
oc_ge:  ld      a, (oc_r)
        cp      -1
        jr      z, oc_false
        jr      oc_true
oc_gt:  ld      a, (oc_r)
        cp      1
        jr      z, oc_true
        jr      oc_false
oc_false:
        ld      hl, 0
        jp      push_int
oc_true:
        ld      hl, -1
        jp      push_int
oc_r:   db 0
; str_cmp: (op_lptr/llen) vs (op_rptr/rlen) -> A = -1/0/1
str_cmp:
        ld      hl, (op_llen)
        ld      de, (op_rlen)
        ; BC = min(len)
        ld      a, l
        cp      e
        ld      a, h
        sbc     a, d
        jr      c, sc_m1
        ld      b, d
        ld      c, e
        jr      sc_go
sc_m1:  ld      b, h
        ld      c, l
sc_go:  ld      hl, (op_lptr)
        ld      de, (op_rptr)
        ld      a, b
        or      c
        jr      z, sc_len
sc_l:   ld      a, (de)
        cp      (hl)
        jr      nz, sc_dif
        inc     hl
        inc     de
        dec     bc
        ld      a, b
        or      c
        jr      nz, sc_l
sc_len: ld      hl, (op_llen)
        ld      de, (op_rlen)
        ld      a, l
        cp      e
        jr      nz, sc_ld
        ld      a, h
        cp      d
        jr      nz, sc_ld
        xor     a
        ret
sc_ld:  jr      c, sc_less
        ld      a, 1
        ret
sc_less:
        ld      a, -1
        ret
sc_dif: jr      c, sc_less
        ld      a, 1
        ret

; ===============================================================
; string heap
; ===============================================================
; str_alloc: BC = len -> HL = block (heap grows down)
str_alloc:
        ld      a, b
        or      a
        jp      nz, err_str         ; > 255
        ld      hl, (str_top)
        ld      e, c
        ld      d, 0
        or      a
        sbc     hl, de
        ld      (str_top), hl
        push    hl
        ; floor = max(var_top, heap_floor)
        ld      de, (var_top)
        ld      hl, (heap_floor)
        or      a
        sbc     hl, de
        jr      nc, sa_fl           ; heap_floor >= var_top
        ld      h, d
        ld      l, e                ; floor = var_top
        jr      sa_ck
sa_fl:  ld      hl, (heap_floor)
sa_ck:  ex      de, hl              ; DE = floor
        pop     hl
        push    hl
        or      a
        sbc     hl, de
        jp      c, err_mem
        pop     hl
        ret
; heap_copy_push: HL = src, BC = len -> copy to heap, push
heap_copy_push:
        push    hl
        push    bc
        call    str_alloc
        ex      de, hl
        pop     bc
        pop     hl
        push    de
        ld      a, b
        or      c
        jr      z, hcp_2
        push    bc                  ; ldir clobbers BC
        ldir
        pop     bc
hcp_2:  pop     hl
        jp      push_str
; assign helpers
parse_lval:
        call    parse_var_name
        call    peekok
        cp      '('
        jr      z, pl_arr
        call    get_var_addr
        ld      (lv_addr), de
        jr      pl_type
pl_arr: call    parse_indices
        call    array_addr
        ld      (lv_addr), hl
pl_type:
        ld      a, (vn_type)
        ld      (lv_type), a
        ret
lv_addr: dw 0
lv_type: db 0
; assign_value: value on vstack -> (lv_addr), type (vn_type)
assign_value:
        ld      a, (lv_type)
        cp      VT_STR
        jr      z, av_str
        call    pop_num
        ld      a, (lv_type)
        cp      VT_INT
        jr      nz, av_num
        call    fp_trunc2
        call    fp_to_i16
        jp      c, err_overflow
        call    fp_from_i16
av_num: ld      de, (lv_addr)
        jp      fp_store
av_str: call    pop_str             ; HL = ptr, BC = len
        push    hl
        push    bc
        call    str_alloc
        ex      de, hl              ; DE = heap block
        pop     bc
        pop     hl
        push    de
        ld      a, b
        or      c
        jr      z, av_s2
        push    bc                  ; ldir clobbers BC
        ldir
        pop     bc
av_s2:  pop     hl                  ; heap block
        ld      de, (lv_addr)
        ld      a, l
        ld      (de), a
        inc     de
        ld      a, h
        ld      (de), a
        inc     de
        ld      a, c
        ld      (de), a
        inc     de
        ld      a, b
        ld      (de), a
        ret
; eval_num: expression -> FAC
eval_num:
        call    eval_expr
        jp      pop_num
; eval_int: expression -> HL (trunc, range-checked)
eval_int:
        call    eval_expr
        jp      pop_int

; ===============================================================
; built-in functions (ep_func: token in A, 0xc0..0xe0)
; ===============================================================
ep_func:
        sub     0c0h
        ld      l, a
        ld      h, 0
        add     hl, hl
        ld      de, func_table
        add     hl, de
        ld      a, (hl)
        inc     hl
        ld      h, (hl)
        ld      l, a
        jp      (hl)
func_table:
        dw fn_abs, fn_sgn, fn_int, fn_sqr, fn_sin
        dw fn_cos, fn_tan, fn_atn, fn_exp, fn_log
        dw fn_rnd, fn_peek, fn_len, fn_asc, fn_chr
        dw fn_str, fn_val, fn_left, fn_right, fn_mid
        dw fn_string, fn_hex, fn_inkey, fn_fre, fn_pai
        dw err_syntax, err_syntax     ; TAB( / SPC( are
                                      ; PRINT-only
        dw fn_seval, fn_scall, fn_inputs, fn_scmerr
        dw fn_sevals, fn_scalls
        dw fn_point, fn_argc, fn_args
; fn_arg1: '(' expr ')' then pop_num -> FAC
fn_arg1:
        ld      a, '('
        call    expect
        call    eval_expr
        ld      a, ')'
        call    expect
        jp      pop_num
fn_abs:
        call    fn_arg1
        call    fp_abs
        jp      push_num
fn_sgn:
        call    fn_arg1
        call    fp_sign
        ld      l, a
        rla
        sbc     a, a
        ld      h, a
        jp      push_int
fn_int:
        call    fn_arg1
        call    fp_fint
        jp      push_num
fn_sqr:
        call    fn_arg1
        call    fp_sqr
        jp      push_num
fn_sin:
        call    fn_arg1
        call    fp_sin
        jp      push_num
fn_cos:
        call    fn_arg1
        call    fp_cos
        jp      push_num
fn_tan:
        call    fn_arg1
        call    fp_tan
        jp      push_num
fn_atn:
        call    fn_arg1
        call    fp_atn
        jp      push_num
fn_exp:
        call    fn_arg1
        call    fp_exp
        jp      push_num
fn_log:
        call    fn_arg1
        call    fp_log
        jp      push_num
fn_peek:
        call    fn_arg1
        call    fp_trunc2
        call    fp_to_u16
        jp      c, err_func
        ld      a, (hl)
        ld      l, a
        ld      h, 0
        jp      push_int
fn_fre:
        call    fn_arg1
        call    pop_discard
        ld      hl, (str_top)
        ld      de, (var_top)
        or      a
        sbc     hl, de
        jp      push_int
fn_pai:
        ld      hl, fp_c_pi
        jp      push_num_hl
fn_scmerr:
        ld      a, (scm_err)
        ld      l, a
        ld      h, 0
        jp      push_int
fn_rnd:
        call    peekok
        cp      '('
        jr      nz, rnd_next
        call    nxtok
        call    eval_expr
        ld      a, ')'
        call    expect
        call    pop_num
        call    fp_sign
        or      a
        jr      z, rnd_lastv
        jp      m, rnd_seed
        jr      rnd_next
rnd_seed:
        call    fp_trunc2
        call    fp_to_i16
        jr      c, rnd_next
        call    fp_randomize
rnd_next:
        call    fp_rnd
        ld      de, rnd_last
        call    fp_save
        jp      push_num
rnd_lastv:
        ld      hl, rnd_last
        jp      push_num_hl
rnd_last: db 080h, 0, 0, 0, 0
fn_len:
        ld      a, '('
        call    expect
        call    eval_expr
        ld      a, ')'
        call    expect
        call    pop_str
        ld      h, b
        ld      l, c
        jp      push_int
fn_asc:
        ld      a, '('
        call    expect
        call    eval_expr
        ld      a, ')'
        call    expect
        call    pop_str
        ld      a, b
        or      c
        jr      z, fa_z
        ld      a, (hl)
        ld      l, a
        ld      h, 0
        jp      push_int
fa_z:   ld      hl, 0
        jp      push_int
fn_chr:
        call    fn_arg1
        call    fp_trunc2
        call    fp_to_i16
        jp      c, err_func
        ld      a, h
        or      a
        jp      nz, err_func
        ld      a, l
        ld      (tmpbuf1), a
        ld      hl, tmpbuf1
        ld      bc, 1
        jp      heap_copy_push
tmpbuf1: db 0
fn_str:
        call    fn_arg1
        ld      de, strbuf
        call    fp_tostr            ; DE -> NUL after text
        ; length = scan
        ld      hl, strbuf
        ld      bc, 0
fs_l:   ld      a, (hl)
        or      a
        jr      z, fs_done
        inc     hl
        inc     bc
        jr      fs_l
fs_done:
        ld      a, (strbuf)
        cp      '-'
        jr      z, fs_push
        ; insert leading space (positive numbers)
        ld      hl, strbuf
        add     hl, bc              ; end
        ld      de, strbuf + 1
        ex      de, hl
        ; shift right by 1: from end backwards
        push    bc
        ld      b, h
        ld      c, l
        ; HL = strbuf+1+len (dest), DE = strbuf+len (src)
        ; recompute cleanly:
        pop     bc
        ld      hl, strbuf
        add     hl, bc
        ld      d, h
        ld      e, l                ; DE = src end (at NUL)
        inc     hl                  ; HL = dest end
        push    bc
        inc     bc                  ; include NUL
        lddr
        pop     bc
        ld      a, ' '
        ld      (strbuf), a
        inc     bc
fs_push:
        ld      hl, strbuf
        jp      heap_copy_push
fn_val:
        ld      a, '('
        call    expect
        call    eval_expr
        ld      a, ')'
        call    expect
        call    pop_str             ; HL = ptr, BC = len
        ld      de, valbuf
        ld      a, b
        or      c
        jr      z, fv_2
        ldir
fv_2:   xor     a
        ld      (de), a
        ld      hl, valbuf
        call    fp_parse
        jr      c, fv_zero
        jp      push_num
fv_zero:
        call    fp_zero
        jp      push_num
fn_hex:
        call    fn_arg1
        call    fp_trunc2
        call    fp_to_u16
        jp      c, err_func
        ld      de, strbuf
        ld      b, 4
        ld      c, 0                ; started flag
fh_l:   ld      a, h
        rrca
        rrca
        rrca
        rrca
        and     0fh
        jr      nz, fh_d
        ld      a, c
        or      a
        jr      nz, fh_d2
        ld      a, b
        cp      1
        jr      nz, fh_skip
fh_d:   ld      c, 1
fh_d2:  and     0fh
        cp      10
        jr      c, fh_num
        add     a, 'A' - 10
        jr      fh_out
fh_num: add     a, '0'
fh_out: ld      (de), a
        inc     de
fh_skip:
        add     hl, hl
        add     hl, hl
        add     hl, hl
        add     hl, hl
        djnz    fh_l
        xor     a
        ld      (de), a
        ld      hl, strbuf
        ex      de, hl
        or      a
        sbc     hl, de
        ld      b, h
        ld      c, l
        ex      de, hl
        jp      heap_copy_push
fn_left:
        ld      a, '('
        call    expect
        call    eval_expr
        ld      a, ','
        call    expect
        call    eval_int            ; HL = n
        ld      (fn_n), hl
        ld      a, ')'
        call    expect
        call    pop_str
        ld      de, (fn_n)
        ; if n > len: n = len; if n < 0: error
        bit     7, d
        jp      nz, err_func
        ld      a, l
        cp      e
        ld      a, h
        sbc     a, d
        jr      c, fl_2
        ld      b, d
        ld      c, e
fl_2:   jp      heap_copy_push
fn_n:   dw 0
fn_right:
        ld      a, '('
        call    expect
        call    eval_expr
        ld      a, ','
        call    expect
        call    eval_int
        ld      (fn_n), hl
        ld      a, ')'
        call    expect
        call    pop_str             ; HL = ptr, BC = len
        ld      de, (fn_n)
        bit     7, d
        jp      nz, err_func
        ld      a, c
        cp      e
        ld      a, b
        sbc     a, d
        jr      c, fr_all           ; len < n: whole string
        push    hl
        ld      h, b
        ld      l, c
        or      a
        sbc     hl, de              ; len - n
        ex      de, hl
        pop     hl
        add     hl, de              ; ptr + (len - n)
        ld      bc, (fn_n)
        jp      heap_copy_push
fr_all: jp      heap_copy_push
fn_mid:
        ld      a, '('
        call    expect
        call    eval_expr
        ld      a, ','
        call    expect
        call    eval_int
        ld      (fn_n), hl          ; start (1-based)
        xor     a
        ld      (fn_m), a
        call    peekok
        cp      ','
        jr      nz, fm_1
        call    nxtok
        call    eval_int
        ld      (fn_n2), hl
        ld      a, 1
        ld      (fn_m), a
fm_1:   ld      a, ')'
        call    expect
        call    pop_str             ; HL = ptr, BC = len
        ld      de, (fn_n)
        bit     7, d
        jp      nz, err_func
        ld      a, d
        or      e
        jp      z, err_func         ; start < 1
        dec     de                  ; 0-based offset
        ; if offset >= len: empty
        ld      a, l
        cp      e
        ld      a, h
        sbc     a, d
        jr      c, fm_empty
        add     hl, de              ; ptr + offset
        ; remaining = len - offset
        push    hl
        ld      h, b
        ld      l, c
        or      a
        sbc     hl, de
        ld      b, h
        ld      c, l                ; BC = remaining
        pop     hl
        ld      a, (fn_m)
        or      a
        jr      z, fm_push
        ld      de, (fn_n2)
        bit     7, d
        jp      nz, err_func
        ld      a, c
        cp      e
        ld      a, b
        sbc     a, d
        jr      c, fm_push
        ld      b, d
        ld      c, e
fm_push:
        jp      heap_copy_push
fm_empty:
        ld      bc, 0
        jp      heap_copy_push
fn_m:   db 0
fn_n2:  dw 0
fn_string:
        ld      a, '('
        call    expect
        call    eval_int
        ld      (fn_n), hl          ; count
        ld      a, ','
        call    expect
        call    eval_expr
        call    peek_type
        cp      VT_STR
        jr      z, fst_s
        call    pop_int
        ld      a, l
        jr      fst_go
fst_s:  call    pop_str
        ld      a, b
        or      c
        jr      z, fst_e
        ld      a, (hl)
        jr      fst_go
fst_e:  xor     a
fst_go: ld      (fn_ch), a
        ld      a, ')'
        call    expect
        ld      hl, (fn_n)
        bit     7, h
        jp      nz, err_func
        ld      a, h
        or      a
        jp      nz, err_str
        ld      b, l
        ld      c, l
        ld      hl, strbuf
        ld      a, (fn_ch)
        ld      d, a
        ld      a, b
        or      a
        jr      z, fst_2
fst_l:  ld      (hl), d
        inc     hl
        djnz    fst_l
fst_2:  ld      hl, strbuf
        ld      b, 0
        jp      heap_copy_push
fn_ch:  db 0
fn_inkey:
        call    C_INKEY
        or      a
        jr      z, fi_e
        ld      (tmpbuf1), a
        ld      hl, tmpbuf1
        ld      bc, 1
        jp      heap_copy_push
fi_e:   ld      hl, tmpbuf1
        ld      bc, 0
        jp      heap_copy_push
fn_inputs:
        ld      a, '('
        call    expect
        call    eval_int
        push    hl                  ; expect clobbers HL
        ld      a, ')'
        call    expect
        pop     hl
        bit     7, h
        jp      nz, err_func
        ld      a, h
        or      a
        jp      nz, err_func
        ld      (fin_cnt), hl
        ld      b, l
        ld      hl, inpbuf
        ld      a, b
        or      a
        jr      z, fin_2
fin_l:  push    bc
        push    hl
        call    C_KEYIN
        pop     hl
        ld      (hl), a
        inc     hl
        pop     bc
        djnz    fin_l
fin_2:  ld      bc, (fin_cnt)
        ld      hl, inpbuf
        jp      heap_copy_push
fin_cnt: dw 0
; fp_to_u16: FAC -> HL (unsigned); carry if out of range
fp_to_u16:
        ld      a, (fac)
        or      a
        jr      z, tu_z
        ld      a, (fac + 1)
        and     080h
        jr      nz, tu_big
        call    unpack_fac
        ld      a, (fexp)
        sub     128
        jr      c, tu_z
        cp      16
        jr      nc, tu_big
        ld      b, a
        ld      a, 39
        sub     b
        ld      c, a
tu_sh:  call    fman_shr
        dec     c
        jr      nz, tu_sh
        ld      a, (fman + 3)
        ld      h, a
        ld      a, (fman + 4)
        ld      l, a
        or      a
        ret
tu_z:   ld      hl, 0
        or      a
        ret
tu_big: scf
        ret

; ===============================================================
; DEF FN call
; ===============================================================
; fn_table entry (22 bytes): +0..7 name, +8 param type,
; +9 return type, +10 body ptr(2), +12 line ptr(2),
; +14..21 param name.
ep_fn:
        call    parse_var_name
        ld      hl, fn_table
        ld      b, FN_MAX
ef_l:   ld      a, (hl)
        or      a
        jr      z, ef_next
        push    hl
        push    bc
        ld      de, vname
        ld      b, 8
ef_c:   ld      a, (de)
        cp      (hl)
        jr      nz, ef_nc
        inc     hl
        inc     de
        djnz    ef_c
        pop     bc
        pop     hl
        jr      ef_found
ef_nc:  pop     bc
        pop     hl
ef_next:
        ld      de, 22
        add     hl, de
        djnz    ef_l
        jp      err_func
ef_found:
        ld      (fn_entry), hl
        ld      a, (fn_depth)
        cp      FN_MAX
        jp      nc, err_func
        ; evaluate the argument first
        ld      a, '('
        call    expect
        call    eval_expr
        ld      a, ')'
        call    expect
        ; save return context on the machine stack
        ld      hl, (exec_ptr)
        push    hl
        ld      hl, (cur_line)
        push    hl
        ; param var setup
        ld      hl, (fn_entry)
        ld      de, 14
        add     hl, de
        ld      de, vname
        ld      bc, 8
        ldir
        ld      hl, (fn_entry)
        ld      de, 8
        add     hl, de
        ld      a, (hl)             ; param type
        ld      (vn_type), a
        call    get_var_addr        ; HL = entry, DE = addr
        ld      (lv_addr), de
        ; save old param value (5 bytes) to fn_savstk
        ld      hl, (lv_addr)
        ld      de, fn_savstk
        ld      a, (fn_depth)
        ld      b, a
        ld      a, 5
        ; compute slot = fn_savstk + depth*5
        push    hl
        ld      l, b
        ld      h, 0
        add     hl, hl
        add     hl, hl
        add     hl, bc              ; bc is stale; redo below
        pop     hl
        ; simpler: depth-indexed save via fn_savptr var
        ld      de, (fn_savptr)
        ld      bc, 5
        ldir
        ld      hl, (fn_savptr)
        ld      de, 5
        add     hl, de
        ld      (fn_savptr), hl
        ld      hl, (lv_addr)
        ld      (fn_savaddr), hl    ; single-level save is
        ; not enough for recursion of the same FN with the
        ; same param: fn_savaddr is also stacked:
        ld      hl, (fn_savaddr)
        push    hl
        ; assign the argument
        call    assign_value
        ; switch context
        ld      hl, (fn_entry)
        ld      de, 10
        add     hl, de
        ld      a, (hl)
        inc     hl
        ld      h, (hl)
        ld      l, a
        ld      (exec_ptr), hl
        ld      hl, (fn_entry)
        ld      de, 12
        add     hl, de
        ld      a, (hl)
        inc     hl
        ld      h, (hl)
        ld      l, a
        ld      (cur_line), hl
        ld      a, (fn_depth)
        inc     a
        ld      (fn_depth), a
        call    eval_expr           ; result on vstack
        ld      a, (fn_depth)
        dec     a
        ld      (fn_depth), a
        ; restore param value
        pop     hl
        ld      (fn_raddr), hl
        ld      hl, (fn_savptr)
        ld      de, -5
        add     hl, de
        ld      (fn_savptr), hl
        ld      de, (fn_raddr)
        ld      bc, 5
        ldir
        ; restore context
        pop     hl
        ld      (cur_line), hl
        pop     hl
        ld      (exec_ptr), hl
        ret
fn_entry: dw 0
fn_savptr: dw fn_savstk
fn_savaddr: dw 0
fn_raddr: dw 0
fn_savstk: ds FN_MAX * 5
