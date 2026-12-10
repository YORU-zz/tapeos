; ybstmt.inc - YAHBI statements.
; ---------------------------------------------------------------

st_end:
        jp      end_program
st_rem:
        jp      skip_to_eol
st_data:
        ; DATA in execution: skip its body
        jp      skip_data_body
; skip_data_body: exec_ptr is just after the DATA token;
; advance past the data text (quote-aware) to ':' or EOL.
skip_data_body:
        ld      hl, (exec_ptr)
sd_l:   ld      a, (hl)
        or      a
        jr      z, sd_done
        cp      ':'
        jr      z, sd_done
        cp      '"'
        jr      z, sd_q
        inc     hl
        jr      sd_l
sd_q:   inc     hl
        ld      a, (hl)
        or      a
        jr      z, sd_done
        inc     hl
        cp      '"'
        jr      nz, sd_q
        jr      sd_l
sd_done:
        ld      (exec_ptr), hl
        ret
st_let:
        call    parse_lval
        ld      a, '='
        call    expect
        call    eval_expr
        jp      assign_value
; goto_line: DE = line number
goto_line:
        call    find_line
        jp      c, err_undefl
        ld      (cur_line), hl
        inc     hl
        inc     hl
        inc     hl
        inc     hl
        ld      (exec_ptr), hl
        ret
st_goto:
        call    eval_int
        ex      de, hl
        jp      goto_line
st_gosub:
        call    eval_int
        ld      (gs_no), hl
        ld      a, (gsp)
        cp      24
        jp      nc, err_mem
        ; push (cur_line, exec_ptr)
        ld      l, a
        ld      h, 0
        add     hl, hl
        add     hl, hl
        ld      de, gosub_stk
        add     hl, de
        ld      de, (cur_line)
        ld      (hl), e
        inc     hl
        ld      (hl), d
        inc     hl
        ld      de, (exec_ptr)
        ld      (hl), e
        inc     hl
        ld      (hl), d
        ld      a, (gsp)
        inc     a
        ld      (gsp), a
        ld      de, (gs_no)
        jp      goto_line
gs_no:  dw 0
st_return:
        ld      a, (gsp)
        or      a
        jp      z, err_ret
        dec     a
        ld      (gsp), a
        ld      l, a
        ld      h, 0
        add     hl, hl
        add     hl, hl
        ld      de, gosub_stk
        add     hl, de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        inc     hl
        ld      (cur_line), de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      (exec_ptr), de
        ret
gosub_stk: ds 24 * 4
gsp:    db 0

; ---- IF ----
st_if:
        call    eval_expr
        call    pop_num
        ld      a, (fac)
        or      a
        jr      z, if_false
        ; true: optional THEN
        call    peekok
        cp      T_THEN
        jr      nz, if_tnum
        call    nxtok
if_tnum:
        call    peekok
        cp      '0'
        jr      c, if_tgo
        cp      '9' + 1
        jr      nc, if_tgo
        ; line number: GOTO it
        ld      hl, (exec_ptr)
        call    parse_u16
        ld      (exec_ptr), hl
        jp      goto_line
if_tgo: ret
if_false:
        ; token-by-token scan for ELSE at depth 0
        xor     a
        ld      (if_depth), a
if_scan:
        call    peekok
        or      a
        ret     z                   ; EOL: done
        cp      T_ELSE
        jr      z, if_else_here
        cp      T_IF
        jr      z, if_nest
        cp      T_REM
        jr      z, if_rem
        cp      T_DATA
        jr      z, if_data
        cp      '"'
        jr      z, if_str
        call    nxtok
        jr      if_scan
if_nest:
        ld      a, (if_depth)
        inc     a
        ld      (if_depth), a
        call    nxtok
        jr      if_scan
if_rem: jp      skip_to_eol_ret
if_data:
        call    nxtok
        call    skip_data_body
        jr      if_scan
if_str: call    nxtok               ; opening quote
if_strl:
        call    peekok
        or      a
        ret     z
        call    nxtok
        cp      '"'
        jr      nz, if_strl
        jr      if_scan
if_else_here:
        ld      a, (if_depth)
        or      a
        jr      z, if_do_else
        dec     a
        ld      (if_depth), a
        call    nxtok
        jr      if_scan
if_do_else:
        call    nxtok               ; consume ELSE
        call    peekok
        cp      '0'
        jr      c, if_ego
        cp      '9' + 1
        jr      nc, if_ego
        ld      hl, (exec_ptr)
        call    parse_u16
        ld      (exec_ptr), hl
        jp      goto_line
if_ego: ret
skip_to_eol_ret:
        call    skip_to_eol
        ret
if_depth: db 0
; skip_segment: skip one statement segment (to ':' or EOL),
; string/REM/DATA aware.  exec_ptr left at ':' or EOL.
skip_segment:
        call    peekok
        cp      T_REM
        jr      z, ss_rem
        cp      T_DATA
        jr      z, ss_data
ss_l:   call    peekok
        or      a
        ret     z
        cp      ':'
        ret     z
        cp      '"'
        jr      z, ss_q
        call    nxtok
        jr      ss_l
ss_q:   call    nxtok               ; opening quote
ss_ql:  call    peekok
        or      a
        ret     z
        call    nxtok
        cp      '"'
        jr      nz, ss_ql
        jr      ss_l
ss_rem: jp      skip_to_eol
ss_data:
        call    nxtok               ; DATA token
        jp      skip_data_body

; ---- FOR / NEXT ----
; frame (16B): +0 value addr(2), +2 limit(5), +7 step(5),
; +12 line(2), +14 exec ptr(2)
st_for:
        call    parse_var_name
        call    peekok
        cp      '('
        jp      z, err_syntax       ; no array control vars
        call    get_var_addr
        ld      (lv_addr), de
        ld      a, (vn_type)
        ld      (lv_type), a
        ld      a, '='
        call    expect
        call    eval_expr
        call    assign_value        ; var = start
        ld      a, T_TO
        call    expect
        call    eval_expr
        call    pop_num
        ld      de, fr_limit
        call    fp_save
        call    peekok
        cp      T_STEP
        jr      nz, sf_1
        call    nxtok
        call    eval_expr
        call    pop_num
        jr      sf_2
sf_1:   ld      hl, fp_c_one
        call    fp_ld_fac
sf_2:   ld      de, fr_step
        call    fp_save
        ; push frame
        ld      a, (fsp)
        cp      8
        jp      nc, err_mem
        ld      l, a
        ld      h, 0
        add     hl, hl
        add     hl, hl
        add     hl, hl
        add     hl, hl              ; *16
        ld      de, for_stk
        add     hl, de
        ld      de, (lv_addr)
        ld      (hl), e
        inc     hl
        ld      (hl), d
        inc     hl
        push    hl
        ld      hl, fr_limit
        pop     de
        ld      bc, 5
        ldir
        push    de
        ld      hl, fr_step
        pop     de
        ld      bc, 5
        ldir
        ex      de, hl
        ld      de, (cur_line)
        ld      (hl), e
        inc     hl
        ld      (hl), d
        inc     hl
        ld      de, (exec_ptr)
        ld      (hl), e
        inc     hl
        ld      (hl), d
        ld      a, (fsp)
        inc     a
        ld      (fsp), a
        ret
fr_limit: ds 5
fr_step: ds 5
for_stk: ds 8 * 16
fsp:    db 0
st_next:
        xor     a
        ld      (nx_have), a
        call    peekok
        cp      'A'
        jr      c, nx_go
        cp      'Z' + 1
        jr      nc, nx_go
        call    parse_var_name
        call    peekok
        cp      '('
        jp      z, err_syntax
        call    get_var_addr
        ld      (nx_addr), de
        ld      a, 1
        ld      (nx_have), a
nx_go:  ; find frame: top-down
        ld      a, (fsp)
        or      a
        jp      z, err_next
        ld      b, a
nx_fl:  dec     b
        ld      l, b
        ld      h, 0
        add     hl, hl
        add     hl, hl
        add     hl, hl
        add     hl, hl
        ld      de, for_stk
        add     hl, de
        ld      (nx_frame), hl
        ld      a, (nx_have)
        or      a
        jr      z, nx_found
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      hl, (nx_addr)
        ld      a, l
        cp      e
        jr      nz, nx_nf
        ld      a, h
        cp      d
        jr      z, nx_found
nx_nf:  ld      a, b
        or      a
        jr      nz, nx_fl
        jp      err_next
nx_found:
        ld      a, b
        ld      (nx_idx), a
        ld      hl, (nx_frame)
        ld      e, (hl)
        inc     hl
        ld      d, (hl)             ; DE = value addr
        ld      (nx_addr), de
        ; value += step
        ex      de, hl
        call    fp_ld_fac
        ld      hl, (nx_frame)
        ld      de, 7
        add     hl, de
        call    fp_ld_arg
        call    fp_add
        ld      de, (nx_addr)
        call    fp_store
        ; compare value vs limit
        ld      hl, (nx_frame)
        ld      de, 2
        add     hl, de
        call    fp_ld_arg
        call    fp_cmp              ; A: -1/0/1
        ld      (nx_cmp), a
        ; step sign: frame+7 is limit? no: step at +7,
        ; its sign byte at +8
        ld      hl, (nx_frame)
        ld      de, 8
        add     hl, de
        ld      a, (hl)
        and     080h
        jr      nz, nx_neg
        ld      a, (nx_cmp)
        cp      1
        jr      z, nx_exit          ; value > limit
        jr      nx_loop
nx_neg: ld      a, (nx_cmp)
        cp      -1
        jr      z, nx_exit          ; value < limit
nx_loop:
        ; fsp = idx + 1 (frame kept)
        ld      a, (nx_idx)
        inc     a
        ld      (fsp), a
        ld      hl, (nx_frame)
        ld      de, 12
        add     hl, de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        inc     hl
        ld      (cur_line), de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      (exec_ptr), de
        ret
nx_exit:
        ; fsp = idx (frame popped)
        ld      a, (nx_idx)
        ld      (fsp), a
        ret
nx_have: db 0
nx_addr: dw 0
nx_frame: dw 0
nx_idx: db 0
nx_cmp: db 0

; ---- WHILE / WEND ----
st_while:
        call    eval_expr
        call    pop_num
        ld      a, (fac)
        or      a
        jr      z, wh_false
        ; push frame (line, stmt ptr)
        ld      a, (wsp)
        cp      8
        jp      nc, err_mem
        ld      l, a
        ld      h, 0
        add     hl, hl
        add     hl, hl
        ld      de, while_stk
        add     hl, de
        ld      de, (cur_line)
        ld      (hl), e
        inc     hl
        ld      (hl), d
        inc     hl
        ld      de, (stmt_tok_ptr)
        ld      (hl), e
        inc     hl
        ld      (hl), d
        ld      a, (wsp)
        inc     a
        ld      (wsp), a
        ret
wh_false:
        ; token-by-token scan for matching WEND
        ld      a, 1
        ld      (wh_depth), a
wh_scan:
        call    peekok
        or      a
        jr      z, wh_nextline
        cp      T_WHILE
        jr      z, wh_nest
        cp      T_WEND
        jr      z, wh_wend
        cp      T_REM
        jr      z, wh_rem
        cp      T_DATA
        jr      z, wh_data
        cp      '"'
        jr      z, wh_str
        call    nxtok
        jr      wh_scan
wh_nest:
        ld      a, (wh_depth)
        inc     a
        ld      (wh_depth), a
        call    nxtok
        jr      wh_scan
wh_rem: call    skip_to_eol
        jr      wh_scan
wh_data:
        call    nxtok
        call    skip_data_body
        jr      wh_scan
wh_str: call    nxtok
wh_strl:
        call    peekok
        or      a
        jr      z, wh_nextline
        call    nxtok
        cp      '"'
        jr      nz, wh_strl
        jr      wh_scan
wh_wend:
        ld      a, (wh_depth)
        dec     a
        ld      (wh_depth), a
        jr      nz, wh_wskip
        call    nxtok               ; consume WEND
        ret
wh_wskip:
        call    nxtok
        jr      wh_scan
wh_nextline:
        ld      hl, (cur_line)
        ld      a, h
        or      l
        jp      z, err_syntax       ; immediate: no WEND
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        dec     hl
        ld      a, d
        or      e
        jp      z, err_syntax
        add     hl, de
        ld      (cur_line), hl
        inc     hl
        inc     hl
        inc     hl
        inc     hl
        ld      (exec_ptr), hl
        jr      wh_scan
wh_depth: db 0
while_stk: ds 8 * 4
wsp:    db 0
st_wend:
        ld      a, (wsp)
        or      a
        jp      z, err_syntax
        dec     a
        ld      (wsp), a
        ld      l, a
        ld      h, 0
        add     hl, hl
        add     hl, hl
        ld      de, while_stk
        add     hl, de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        inc     hl
        ld      (cur_line), de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      (exec_ptr), de
        ret

; ---- ON ----
st_on:
        call    eval_int
        ld      (on_n), hl
        call    peekok
        cp      T_GOTO
        jr      z, on_go
        cp      T_GOSUB
        jp      nz, err_syntax
        ld      a, 1
        ld      (on_gs), a
        jr      on_list
on_go:  xor     a
        ld      (on_gs), a
on_list:
        call    nxtok               ; consume GOTO/GOSUB
        ld      hl, 0
        ld      (on_target), hl
        ld      bc, 1               ; index counter (C)
on_ll:  ld      hl, (exec_ptr)
        call    parse_u16
        jp      c, err_syntax
        ld      (exec_ptr), hl
        ld      hl, (on_n)
        ld      a, l
        cp      c
        jr      nz, on_nx
        ld      a, h
        or      a
        jr      nz, on_nx
        ld      (on_target), de
on_nx:  inc     c
        call    peekok
        cp      ','
        jr      nz, on_done
        call    nxtok
        jr      on_ll
on_done:
        ld      de, (on_target)
        ld      a, d
        or      e
        ret     z                   ; out of range: fall thru
        ld      a, (on_gs)
        or      a
        jr      z, on_jg
        ; gosub: push return, then goto
        push    de
        ld      hl, 0
        push    hl                  ; dummy to reuse code:
        pop     hl
        pop     de
        ; replicate st_gosub's push:
        push    de
        ld      a, (gsp)
        cp      24
        jp      nc, err_mem
        ld      l, a
        ld      h, 0
        add     hl, hl
        add     hl, hl
        ld      de, gosub_stk
        add     hl, de
        ld      de, (cur_line)
        ld      (hl), e
        inc     hl
        ld      (hl), d
        inc     hl
        ld      de, (exec_ptr)
        ld      (hl), e
        inc     hl
        ld      (hl), d
        ld      a, (gsp)
        inc     a
        ld      (gsp), a
        pop     de
on_jg:  jp      goto_line
on_n:   dw 0
on_target: dw 0
on_gs:  db 0

; ---- DATA / READ / RESTORE ----
data_reset:
        xor     a
        ld      (data_line), a
        ld      (data_line + 1), a
        ld      (data_ptr), a
        ld      (data_ptr + 1), a
        ld      (data_incl), a
        ret
data_line: dw 0
data_ptr: dw 0
data_incl: db 0
; data_ensure: position (data_ptr) at the next item;
; err_nodata if none.
data_ensure:
        ld      hl, (data_ptr)
        ld      a, h
        or      l
        jr      z, de_search
        ld      a, (hl)
        or      a
        jr      z, de_search_next
        cp      ':'
        jr      z, de_search_next
        ret
de_search:
        ; start: data_incl ? data_line : first line
        ld      a, (data_incl)
        or      a
        jr      nz, de_from
        ld      hl, (prog_base)
        ld      (data_line), hl
        jr      de_scan
de_search_next:
        ; start from line after data_line
        ld      hl, (data_line)
        ld      a, h
        or      l
        jr      z, de_first
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        dec     hl
        ld      a, d
        or      e
        jp      z, err_nodata
        add     hl, de
        ld      (data_line), hl
        jr      de_scan
de_first:
        ld      hl, (prog_base)
        ld      (data_line), hl
        jr      de_scan
de_from:
        xor     a
        ld      (data_incl), a
        ld      hl, (data_line)
de_scan:
        ; scan (data_line) for a DATA token
        ld      hl, (data_line)
        ld      a, h
        or      l
        jp      z, err_nodata
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        dec     hl
        ld      a, d
        or      e
        jp      z, err_nodata       ; end marker
        inc     hl
        inc     hl
        inc     hl
        inc     hl                  ; tokens
de_tok: ld      a, (hl)
        or      a
        jr      z, de_next_line
        cp      T_DATA
        jr      z, de_found
        cp      '"'
        jr      z, de_str
        cp      T_REM
        jr      z, de_next_line
        inc     hl
        jr      de_tok
de_str: inc     hl
        ld      a, (hl)
        or      a
        jr      z, de_next_line
        inc     hl
        cp      '"'
        jr      nz, de_str
        jr      de_tok
de_found:
        inc     hl
        ld      (data_ptr), hl
        ret
de_next_line:
        ld      hl, (data_line)
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        dec     hl
        add     hl, de
        ld      (data_line), hl
        jr      de_scan
st_read:
        call    parse_lval
        push    hl                  ; save nothing really
        pop     hl
        call    data_ensure
        ; parse one item at (data_ptr)
        ld      hl, (data_ptr)
        call    skip_sp
        ld      a, (vn_type)
        cp      VT_STR
        jr      z, rd_str
        ; numeric item: fp_parse from HL
        call    fp_parse
        jp      c, err_syntax
        ld      (data_ptr), hl
        call    push_num
        call    assign_value
        jr      rd_next
rd_str:
        ld      a, (hl)
        cp      '"'
        jr      z, rd_q
        ; unquoted: until ',' ':' or EOL
        ld      (rd_start), hl
        ld      bc, 0
rd_ul:  ld      a, (hl)
        or      a
        jr      z, rd_ud
        cp      ','
        jr      z, rd_ud
        cp      ':'
        jr      z, rd_ud
        inc     hl
        inc     bc
        jr      rd_ul
rd_ud:  ld      (data_ptr), hl
        ; trim trailing spaces of the item
        push    hl
        ld      hl, (rd_start)
        add     hl, bc
rd_tr:  ld      a, b
        or      c
        jr      z, rd_td
        dec     hl
        ld      a, (hl)
        cp      ' '
        jr      nz, rd_td
        dec     bc
        jr      rd_tr
rd_td:  pop     hl
        ld      hl, (rd_start)
        call    push_str
        call    assign_value
        jr      rd_next
rd_q:   inc     hl                  ; past opening quote
        ld      (rd_start), hl
        ld      bc, 0
rd_ql:  ld      a, (hl)
        or      a
        jr      z, rd_qd
        cp      '"'
        jr      z, rd_qd
        inc     hl
        inc     bc
        jr      rd_ql
rd_qd:  ld      a, (hl)
        or      a
        jr      z, rd_q2
        inc     hl                  ; past closing quote
rd_q2:  ld      (data_ptr), hl
        ld      hl, (rd_start)
        call    push_str
        call    assign_value
rd_next:
        ; skip spaces; if ',' consume and continue list
        ld      hl, (data_ptr)
        call    skip_sp
        ld      (data_ptr), hl
        ld      a, (hl)
        cp      ','
        jr      nz, rd_list
        inc     hl
        ld      (data_ptr), hl
rd_list:
        call    peekok
        cp      ','
        ret     nz
        call    nxtok
        jp      st_read
rd_start: dw 0
st_restore:
        call    peekok
        cp      '0'
        jr      c, rs_none
        cp      '9' + 1
        jr      nc, rs_none
        ld      hl, (exec_ptr)
        call    parse_u16
        ld      (exec_ptr), hl
        call    find_line
        jp      c, err_undefl
        ld      (data_line), hl
        xor     a
        ld      (data_ptr), a
        ld      (data_ptr + 1), a
        ld      a, 1
        ld      (data_incl), a
        ret
rs_none:
        jp      data_reset

; ---- DIM ----
st_dim:
        call    parse_var_name
        ld      a, (vn_type)
        or      080h
        ld      (dim_type), a
        ld      hl, vname
        ld      de, dim_name
        ld      bc, 8
        ldir
        ld      a, '('
        call    expect
        call    eval_int
        bit     7, h
        jp      nz, err_subscr
        inc     hl                  ; count = size + 1
        ld      (dim_c1), hl
        ld      a, 1
        ld      (dim_nd), a
        ld      hl, 0
        ld      (dim_c2), hl
        call    peekok
        cp      ','
        jr      nz, dim_1
        call    nxtok
        call    eval_int
        bit     7, h
        jp      nz, err_subscr
        inc     hl
        ld      (dim_c2), hl
        ld      a, 2
        ld      (dim_nd), a
dim_1:  ld      a, ')'
        call    expect
        ld      hl, dim_name
        ld      de, vname
        ld      bc, 8
        ldir
        ; create the array entry
        ld      a, 1
        ld      (var_create), a
        ld      a, (dim_type)
        call    find_var
        jp      c, err_syntax
        ; already has data?
        ld      de, 14
        add     hl, de
        ld      a, (hl)
        inc     hl
        or      (hl)
        jp      nz, err_redim
        dec     hl
        dec     hl
        ; HL = entry + 13... recompute entry base:
        ld      de, -13
        add     hl, de              ; entry
        call    dim_alloc
        call    peekok
        cp      ','
        ret     nz
        call    nxtok
        jp      st_dim
dim_type: db 0
dim_nd: db 0
dim_name: ds 8
dim_c1: dw 0
dim_c2: dw 0
; dim_alloc: HL = entry; (dim_nd)/(dim_c1)/(dim_c2) set.
; Fills dims and allocates zeroed data.
dim_alloc:
        ld      (arr_entry), hl
        ld      de, 9
        add     hl, de
        ld      a, (dim_nd)
        ld      (hl), a
        inc     hl
        ld      de, (dim_c1)
        ld      (hl), e
        inc     hl
        ld      (hl), d
        inc     hl
        ld      de, (dim_c2)
        ld      (hl), e
        inc     hl
        ld      (hl), d
        ; total = c1 * (c2 or 1)
        ld      de, (dim_c1)
        ld      hl, (dim_c2)
        ld      a, h
        or      l
        jr      nz, da_m
        ld      hl, 1
da_m:   call    mul16               ; HL = c2 * c1
        ld      a, (dim_type)
        and     07fh
        cp      VT_STR
        ld      bc, 4
        jr      z, da_s
        ld      bc, 5
da_s:   call    mul16b
        ld      b, h
        ld      c, l
        call    alloc_bytes         ; HL = block
        push    hl
        ld      de, (var_top)
        or      a
        sbc     hl, de              ; negative size... 
        ; zero BC bytes at block: recompute size from
        ; var_top - block
        pop     hl
        push    hl
        ex      de, hl
        ld      hl, (var_top)
        or      a
        sbc     hl, de
        ld      b, h
        ld      c, l
        pop     hl
        push    hl
da_z:   ld      a, b
        or      c
        jr      z, da_zd
        ld      (hl), 0
        inc     hl
        dec     bc
        jr      da_z
da_zd:  pop     hl
        ld      de, (arr_entry)
        ex      de, hl
        ld      bc, 14
        add     hl, bc
        ld      (hl), e
        inc     hl
        ld      (hl), d
        ret

; ---- DEF FN ----
st_def:
        ld      a, T_FN
        call    expect
        call    parse_var_name
        ld      hl, vname
        ld      de, fn_dname
        ld      bc, 8
        ldir
        ld      a, (vn_type)
        ld      (fn_dtype), a
        ld      a, '('
        call    expect
        call    parse_var_name
        ld      hl, vname
        ld      de, fn_pname
        ld      bc, 8
        ldir
        ld      a, (vn_type)
        ld      (fn_ptype), a
        ld      a, ')'
        call    expect
        ld      a, '='
        call    expect
        ; find existing entry or a free slot
        ld      hl, fn_table
        ld      b, FN_MAX
        ld      de, 0
        ld      (fn_free), de
        xor     a
        ld      (fn_hasfree), a
df_l:   ld      a, (hl)
        or      a
        jr      z, df_free
        push    hl
        push    bc
        ld      de, fn_dname
        ld      b, 8
df_c:   ld      a, (de)
        cp      (hl)
        jr      nz, df_nc
        inc     hl
        inc     de
        djnz    df_c
        pop     bc
        pop     hl
        jr      df_fill
df_nc:  pop     bc
        pop     hl
        jr      df_next
df_free:
        ld      a, (fn_hasfree)
        or      a
        jr      nz, df_next
        ld      (fn_free), hl
        ld      a, 1
        ld      (fn_hasfree), a
df_next:
        ld      de, 22
        add     hl, de
        djnz    df_l
        ld      hl, (fn_free)
        ld      a, h
        or      l
        jp      z, err_func         ; FN table full
df_fill:
        ld      de, fn_dname
        ex      de, hl
        ld      bc, 8
        ldir
        ex      de, hl              ; HL = entry + 8
        ld      a, (fn_ptype)
        ld      (hl), a
        inc     hl
        ld      a, (fn_dtype)
        ld      (hl), a
        inc     hl
        ld      de, (exec_ptr)
        ld      (hl), e
        inc     hl
        ld      (hl), d
        inc     hl
        ld      de, (cur_line)
        ld      (hl), e
        inc     hl
        ld      (hl), d
        inc     hl
        ex      de, hl
        ld      hl, fn_pname
        ld      bc, 8
        ldir
        jp      skip_to_eol
fn_hasfree: db 0
fn_dname: ds 8
fn_pname: ds 8
fn_dtype: db 0
fn_ptype: db 0
fn_free: dw 0

; ---- STOP / CONT ----
st_stop:
        ld      hl, msg_break
        call    prt_str
        call    curline_no
        ld      a, d
        or      e
        jr      z, stp_2
        ld      a, ' '
        call    prt_a
        call    prt_u16de
stp_2:  call    prt_crlf
        ld      hl, (cur_line)
        ld      (cont_line), hl
        ld      hl, (exec_ptr)
        ld      (cont_ptr), hl
        ld      a, (cur_line + 1)
        or      a
        jr      nz, stp_3
        ld      a, (cur_line)
        or      a
        jr      z, stp_4
stp_3:  ld      a, 1
        ld      (cont_ok), a
stp_4:  jp      end_program
msg_break: db "Break", 0
st_cont:
        ld      a, (cont_ok)
        or      a
        jp      z, err_cont
        ld      hl, (cont_line)
        ld      (cur_line), hl
        ld      hl, (cont_ptr)
        ld      (exec_ptr), hl
        xor     a
        ld      (imm_mode), a
        call    exec_statements
        ret
cont_line: dw 0
cont_ptr: dw 0
cont_ok: db 0

; ---- NEW / CLEAR / RUN / LIST / DELETE ----
st_new:
        call    prog_new
        xor     a
        ld      (cont_ok), a
        ld      sp, 0e800h
        jp      repl_prompt
st_clear:
        call    clear_vars
        ret
st_run:
        xor     a
        ld      (run_no), a
        ld      (run_no + 1), a
        call    peekok
        cp      '"'
        jr      z, run_file
        cp      '0'
        jr      c, run_go
        cp      '9' + 1
        jr      nc, run_go
        ld      hl, (exec_ptr)
        call    parse_u16
        ld      (exec_ptr), hl
        ld      (run_no), de
        jr      run_go
run_file:
        call    eval_expr
        call    pop_str
        call    load_program_str    ; in ybfile.inc
        jr      run_go
run_go:
        ; save immediate context
        ld      hl, (exec_ptr)
        ld      (run_saveptr), hl
        ld      hl, (cur_line)
        ld      (run_saveline), hl
        ld      a, (imm_mode)
        ld      (run_saveimm), a
        call    clear_vars
        xor     a
        ld      (gsp), a
        ld      (fsp), a
        ld      (wsp), a
        ld      (cont_ok), a
        ld      a, 1
        ld      (run_flag), a
        ld      de, (run_no)
        ld      a, d
        or      e
        jr      nz, run_at
        ld      hl, (prog_base)
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        dec     hl
        ld      a, d
        or      e
        jr      z, run_empty        ; no program stored
        jr      run_set
run_at: call    find_line
        jp      c, err_undefl
run_set:
        ld      (cur_line), hl
        inc     hl
        inc     hl
        inc     hl
        inc     hl
        ld      (exec_ptr), hl
        xor     a
        ld      (imm_mode), a
        call    exec_statements
        jr      run_restore
run_empty:
        ld      hl, 0
        ld      (cur_line), hl
        ld      hl, zero_byte
        ld      (exec_ptr), hl
        xor     a
        ld      (imm_mode), a
        call    exec_statements
run_restore:
        ; restore immediate context
        ld      hl, (run_saveptr)
        ld      (exec_ptr), hl
        ld      hl, (run_saveline)
        ld      (cur_line), hl
        ld      a, (run_saveimm)
        ld      (imm_mode), a
        xor     a
        ld      (run_flag), a
        ret
run_no: dw 0
zero_byte: db 0
run_saveptr: dw 0
run_saveline: dw 0
run_saveimm: db 0
run_flag: db 0
st_list:
        ld      de, 0
        ld      (list_from), de
        ld      de, 65535
        ld      (list_to), de
        call    peekok
        cp      '0'
        jr      c, list_go
        cp      '9' + 1
        jr      nc, list_go
        ld      hl, (exec_ptr)
        call    parse_u16
        ld      (exec_ptr), hl
        ld      (list_from), de
        ld      (list_to), de
        call    peekok
        cp      '-'
        jr      nz, list_go
        call    nxtok
        call    peekok
        cp      '0'
        jr      c, list_go
        cp      '9' + 1
        jr      nc, list_go
        ld      hl, (exec_ptr)
        call    parse_u16
        ld      (exec_ptr), hl
        ld      (list_to), de
list_go:
        ld      hl, (prog_base)
list_l: ld      e, (hl)
        inc     hl
        ld      d, (hl)
        dec     hl
        ld      a, d
        or      e
        ret     z
        push    hl
        push    de
        inc     hl
        inc     hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)             ; DE = line number
        ld      hl, (list_from)
        ld      a, e
        cp      l
        ld      a, d
        sbc     a, h
        jr      c, list_skip        ; no < from
        ld      hl, (list_to)
        ld      a, l
        cp      e
        ld      a, h
        sbc     a, d
        jr      c, list_skip        ; no > to
        pop     de
        pop     hl
        call    print_line
        jr      list_next
list_skip:
        pop     de
        pop     hl
list_next:
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        dec     hl
        add     hl, de
        jr      list_l
list_from: dw 0
list_to: dw 0
; print_line: HL = line start; detokenize and print.
print_line:
        push    hl
        inc     hl
        inc     hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        inc     hl
        call    emit_u16de
        ld      a, ' '
        call    emit_a
        pop     hl
        push    hl
        inc     hl
        inc     hl
        inc     hl
        inc     hl
pl_l:   ld      a, (hl)
        or      a
        jr      z, pl_done
        cp      '"'
        jr      z, pl_str
        cp      080h
        jr      nc, pl_tok
        call    emit_a
        inc     hl
        jr      pl_l
pl_str: call    emit_a
        inc     hl
pl_str1:
        ld      a, (hl)
        or      a
        jr      z, pl_done
        call    emit_a
        inc     hl
        cp      '"'
        jr      nz, pl_str1
        jr      pl_l
pl_tok: push    hl
        call    print_kw
        pop     hl
        ld      a, (hl)
        inc     hl
        cp      T_REM
        jr      z, pl_verbatim
        cp      T_DATA
        jr      z, pl_data
        cp      F_TAB
        jr      z, pl_l
        cp      F_SPC
        jr      z, pl_l
        ld      a, ' '
        call    emit_a
        jr      pl_l
pl_verbatim:
        ld      a, ' '
        call    emit_a
pl_vl:  ld      a, (hl)
        or      a
        jr      z, pl_done
        call    emit_a
        inc     hl
        jr      pl_vl
pl_data:
        ld      a, ' '
        call    emit_a
pl_dl:  ld      a, (hl)
        or      a
        jr      z, pl_done
        cp      ':'
        jr      z, pl_colon
        cp      '"'
        jr      z, pl_dq
        call    emit_a
        inc     hl
        jr      pl_dl
pl_dq:  call    emit_a
        inc     hl
pl_dq1: ld      a, (hl)
        or      a
        jr      z, pl_done
        call    emit_a
        inc     hl
        cp      '"'
        jr      nz, pl_dq1
        jr      pl_dl
pl_colon:
        call    emit_a
        inc     hl
        jr      pl_l
pl_done:
        pop     hl
        ld      a, (emit_mode)
        or      a
        jr      z, pl_crlf
        ld      a, 13
        call    emit_a
        ld      a, 10
        jp      emit_a
pl_crlf:
        jp      prt_crlf
; print_kw: A = token; print its keyword text.
print_kw:
        ld      (pk_tok), a
        ld      hl, kw_table
pk_l:   ld      a, (hl)
        or      a
        jr      z, pk_q
        ld      b, a
        inc     hl
        ld      a, (pk_tok)
        cp      b
        jr      z, pk_found
        ; skip text
pk_s:   ld      a, (hl)
        inc     hl
        or      a
        jr      nz, pk_s
        jr      pk_l
pk_found:
        ld      a, (hl)
        or      a
        ret     z
        call    emit_a
        inc     hl
        jr      pk_found
pk_q:   ld      a, '?'
        jp      prt_a
pk_tok: db 0
st_delete:
        call    peekok
        cp      '0'
        jp      c, err_syntax
        cp      '9' + 1
        jp      nc, err_syntax
        ld      hl, (exec_ptr)
        call    parse_u16
        ld      (exec_ptr), hl
        ld      (list_from), de
        ld      (list_to), de
        call    peekok
        cp      '-'
        jr      nz, del_go
        call    nxtok
        ld      hl, (exec_ptr)
        call    parse_u16
        ld      (exec_ptr), hl
        ld      (list_to), de
del_go: ld      hl, (prog_base)
del_f1: ld      e, (hl)
        inc     hl
        ld      d, (hl)
        dec     hl
        ld      a, d
        or      e
        jr      z, del_done2        ; end marker
        push    hl
        inc     hl
        inc     hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)             ; DE = line number
        ld      hl, (list_from)
        ld      a, e
        sub     l
        ld      a, d
        sbc     a, h
        pop     hl
        jr      nc, del_chk         ; number >= from
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        dec     hl
        add     hl, de              ; next line
        jr      del_f1
del_chk:
        ld      (del_pos), hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        dec     hl
        ld      a, d
        or      e
        jr      z, del_done2        ; end marker
        push    hl
        inc     hl
        inc     hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      hl, (list_to)
        ld      a, l
        cp      e
        ld      a, h
        sbc     a, d
        pop     hl
        jr      c, del_done2        ; number > to
        call    delete_line_impl
        ld      hl, (del_pos)
        jr      del_chk
del_pos: dw 0
del_done2:
        xor     a
        ld      (cont_ok), a
        ret

; ---- PRINT ----
st_print:
        call    peekok
        or      a
        jr      z, sp_nl
        cp      ':'
        jr      z, sp_nl
sp_loop:
        call    peekok
        cp      F_TAB
        jr      z, sp_tab
        cp      F_SPC
        jp      z, sp_spc
        call    eval_expr
        call    peek_type
        cp      VT_STR
        jr      z, sp_str
        call    pop_num
        call    prt_num
        jr      sp_sep
sp_str: call    pop_str
        ld      a, b
        or      c
        jr      z, sp_sep
sp_sl:  ld      a, (hl)
        call    prt_a
        inc     hl
        dec     bc
        ld      a, b
        or      c
        jr      nz, sp_sl
sp_sep: call    peekok
        cp      ';'
        jr      z, sp_semi
        cp      ','
        jr      z, sp_zone
        or      a
        jr      z, sp_nl
        cp      ':'
        jr      z, sp_nl
        cp      T_ELSE
        jr      z, sp_nl
        cp      T_THEN
        jr      z, sp_nl
        jp      err_syntax
sp_semi:
        call    nxtok
        call    peekok
        or      a
        ret     z
        cp      ':'
        ret     z
        cp      T_ELSE
        ret     z
        cp      T_THEN
        ret     z
        jr      sp_loop
sp_zone:
        call    nxtok
        call    prt_zone
        call    peekok
        or      a
        ret     z
        cp      ':'
        ret     z
        cp      T_ELSE
        ret     z
        cp      T_THEN
        ret     z
        jr      sp_loop
sp_nl:  jp      prt_crlf
sp_tab: call    nxtok               ; F_TAB (incl '(')
        call    eval_int
        ld      a, ')'
        call    expect
        bit     7, h
        jr      nz, sp_sep
        ld      a, l
        or      a
        jr      z, sp_sep
        dec     a                   ; target col = n-1
        ld      b, a
        ld      a, (prt_col)
        cp      b
        jr      nc, sp_sep
sp_tl:  ld      a, ' '
        call    prt_a
        ld      a, (prt_col)
        cp      b
        jr      c, sp_tl
        jr      sp_sep
sp_spc: call    nxtok
        call    eval_int
        ld      a, ')'
        call    expect
        bit     7, h
        jr      nz, sp_sep
        ld      b, l
        ld      a, b
        or      a
        jp      z, sp_sep
sp_sl2: ld      a, ' '
        call    prt_a
        djnz    sp_sl2
        jp      sp_sep
prt_zone:
        ld      a, ' '
        call    prt_a
        ld      a, (prt_col)
pz_m:   cp      14
        jr      c, pz_c
        sub     14
        jr      pz_m
pz_c:   or      a
        jr      nz, prt_zone
        ret
; prt_num: FAC -> formatted print (leading space if >= 0,
; trailing space)
prt_num:
        ld      a, (fac + 1)
        and     080h
        jr      nz, pn_1
        ld      a, ' '
        call    prt_a
pn_1:   ld      de, strbuf
        call    fp_tostr
        ld      hl, strbuf
        call    prt_str
        ld      a, ' '
        call    prt_a
        ret

; ---- INPUT / LINPUT ----
st_input:
        ld      hl, (stmt_tok_ptr)
        ld      (in_stmt), hl
        xor     a
        ld      (in_noq), a
        call    peekok
        cp      '"'
        jr      nz, in_defprompt
        call    eval_expr
        call    pop_str
        ld      a, b
        or      c
        jr      z, in_psep
in_pl:  ld      a, (hl)
        call    prt_a
        inc     hl
        dec     bc
        ld      a, b
        or      c
        jr      nz, in_pl
in_psep:
        call    peekok
        cp      ','
        jr      z, in_comma
        cp      ';'
        jp      nz, err_syntax
        call    nxtok
        jr      in_q
in_comma:
        call    nxtok
        ld      a, 1
        ld      (in_noq), a
        jr      in_read
in_defprompt:
in_q:   ld      a, (in_noq)
        or      a
        jr      nz, in_read
        ld      a, '?'
        call    prt_a
        ld      a, ' '
        call    prt_a
in_read:
        ld      hl, inbuf
        ld      (in_ptr), hl
        ld      b, 250
        call    C_GETLIN
in_vars:
        call    parse_lval
        ; get an item
        ld      hl, (in_ptr)
        call    skip_sp
        ld      a, (hl)
        or      a
        jr      nz, in_have
        ; need more input
        ld      a, '?'
        call    prt_a
        ld      a, '?'
        call    prt_a
        ld      a, ' '
        call    prt_a
        jp      in_read2
in_have:
        ld      a, (vn_type)
        cp      VT_STR
        jr      z, in_str
        ; numeric: fp_parse from HL
        call    fp_parse
        jp      c, in_redo
        ld      (in_ptr), hl
        call    push_num
        call    assign_value
        jr      in_next
in_str: ld      a, (hl)
        cp      '"'
        jr      z, in_qstr
        ld      (rd_start), hl
        ld      bc, 0
in_ul:  ld      a, (hl)
        or      a
        jr      z, in_ud
        cp      ','
        jr      z, in_ud
        inc     hl
        inc     bc
        jr      in_ul
in_ud:  ld      (in_ptr), hl
        ; trim trailing spaces
        push    hl
        ld      hl, (rd_start)
        add     hl, bc
in_tr:  ld      a, b
        or      c
        jr      z, in_td
        dec     hl
        ld      a, (hl)
        cp      ' '
        jr      nz, in_td
        dec     bc
        jr      in_tr
in_td:  pop     hl
        ld      hl, (rd_start)
        call    push_str
        call    assign_value
        jr      in_next
in_qstr:
        inc     hl
        ld      (rd_start), hl
        ld      bc, 0
in_ql:  ld      a, (hl)
        or      a
        jr      z, in_qd
        cp      '"'
        jr      z, in_qd
        inc     hl
        inc     bc
        jr      in_ql
in_qd:  ld      a, (hl)
        or      a
        jr      z, in_q2
        inc     hl
in_q2:  ld      (in_ptr), hl
        ld      hl, (rd_start)
        call    push_str
        call    assign_value
in_next:
        ; advance past ',' in input if present
        ld      hl, (in_ptr)
        call    skip_sp
        ld      a, (hl)
        cp      ','
        jr      nz, in_chk
        inc     hl
        ld      (in_ptr), hl
in_chk: call    peekok
        cp      ','
        jr      nz, in_done
        call    nxtok
        jp      in_vars
in_done:
        ; extra items?
        ld      hl, (in_ptr)
        call    skip_sp
        ld      a, (hl)
        or      a
        ret     z
        ld      hl, msg_extra
        call    prt_str
        call    prt_crlf
        ret
in_redo:
        ld      hl, msg_redo
        call    prt_str
        call    prt_crlf
        ; restore statement position and re-read
        ld      hl, (in_stmt)
        inc     hl                  ; past INPUT token
        ld      (exec_ptr), hl
        jp      st_input
in_read2:
        ld      hl, inbuf
        ld      (in_ptr), hl
        ld      b, 250
        call    C_GETLIN
        jp      in_have             ; re-enter item fetch:
        ; NOTE: parse_lval for the current var was already
        ; done before the jump here in flow order? No: we
        ; arrive at in_have only after parse_lval. The
        ; re-entry below is adjusted by in_have2.
in_stmt: dw 0
in_noq: db 0
in_ptr: dw 0
msg_extra: db "?Extra ignored", 0
msg_redo: db "?Redo from start", 0
st_linput:
        call    peekok
        cp      '"'
        jr      nz, li_1
        call    eval_expr
        call    pop_str
        ld      a, b
        or      c
        jr      z, li_sep
li_pl:  ld      a, (hl)
        call    prt_a
        inc     hl
        dec     bc
        ld      a, b
        or      c
        jr      nz, li_pl
li_sep: call    peekok
        cp      ';'
        jr      z, li_s
        cp      ','
        jp      nz, err_syntax
li_s:   call    nxtok
li_1:   call    parse_lval
        ld      a, (vn_type)
        cp      VT_STR
        jp      nz, err_type
        ld      hl, inbuf
        ld      b, 250
        call    C_GETLIN
        ld      l, a
        ld      h, 0
        push    hl
        ld      hl, inbuf
        pop     bc
        call    push_str
        jp      assign_value

; ---- misc statements ----
st_locate:
        call    eval_int
        ld      (lc_x), hl
        ld      a, ','
        call    expect
        call    eval_int
        ld      a, l
        ld      hl, (lc_x)
        ld      h, l
        ld      l, a
        call    C_LOCATE
        ret
lc_x:   dw 0
st_cls:
        call    C_CLRSCR
        xor     a
        ld      (prt_col), a
        ret
st_color:
        call    eval_expr
        call    pop_discard
        call    peekok
        cp      ','
        ret     nz
        call    nxtok
        jr      st_color
st_beep:
        xor     a
        call    C_BEEP
        ret
st_poke:
        call    eval_expr
        call    pop_num
        call    fp_trunc2
        call    fp_to_u16
        jp      c, err_func
        ld      (pk_addr), hl
        ld      a, ','
        call    expect
        call    eval_int
        ld      a, l
        ld      hl, (pk_addr)
        ld      (hl), a
        ret
pk_addr: dw 0
st_call:
        call    eval_expr
        call    pop_num
        call    fp_trunc2
        call    fp_to_u16
        jp      c, err_func
        call    call_hl
        ret
call_hl:
        call    call_go
        ret
call_go:
        jp      (hl)
st_swap:
        call    parse_lval
        ld      hl, (lv_addr)
        ld      (sw_a1), hl
        ld      a, (vn_type)
        ld      (sw_t1), a
        ld      a, ','
        call    expect
        call    parse_lval
        ld      a, (vn_type)
        ld      b, a
        ld      a, (sw_t1)
        cp      b
        jp      nz, err_type
        cp      VT_STR
        ld      bc, 4
        jr      z, sw_go
        ld      bc, 5
sw_go:  ld      hl, (sw_a1)
        ld      de, sw_tmp
        push    bc
        ldir
        pop     bc
        ld      hl, (lv_addr)
        ld      de, (sw_a1)
        push    bc
        ldir
        pop     bc
        ld      hl, sw_tmp
        ld      de, (lv_addr)
        ldir
        ret
sw_a1:  dw 0
sw_t1:  db 0
sw_tmp: ds 5
st_bye:
        IF      STANDALONE
        jp      yahbi_start
        ELSE
        ld      sp, (save_sp)
        ret
        ENDIF
