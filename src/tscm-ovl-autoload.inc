; autoload_big evicted to overlay module 15 (B29:
; cons arena room for the extended .SHBODY).
; autoload_big: 4KB < size <= 16KB.  Stage the file in
; an EMM extent and evaluate it in SCRBUF-sized chunks
; cut at top-level form boundaries (paren scan, string
; and comment aware).  Without EMM it fails honestly.
autoload_big:
        ld      hl, (exec_size)
        ld      de, 16385
        or      a
        sbc     hl, de
        jp      nc, autoload_fail
        call    emm_present
        jp      c, autoload_fail
        ; cfio_eptab set by resident prewarm (seat-safe)
        ld      hl, exec_key
        ld      a, 4
        call    ep_call
        jp      c, autoload_fail
        ld      (exec_slot), a
        inc     a
        ld      hl, 5
        ld      c, 0
        push    af
        ld      a, 6
        ld      (cfio_svc), a
        pop     af
        call    ep_call_a
        jp      c, autoload_uend
        ld      (exec_head), hl
        ld      (auto_head), hl
        call    exec_base_calc
        ld      hl, (exec_base)
        ld      (auto_base), hl
        ld      a, (exec_base + 2)
        ld      (auto_base + 2), a
        ld      a, (exec_slot)
        ld      (auto_slot), a
        ld      hl, (cfio_base)
        ld      (auto_oldbase), hl
        ld      a, (cfio_base + 2)
        ld      (auto_oldbase + 2), a
        call    auto_extent
        ; stage sectors at extent+0
        ld      hl, (exec_size)
        ld      de, 255
        add     hl, de
        ld      a, h
        ld      (exec_sec), a
        ld      hl, 0
        ld      (exec_off), hl
        ld      hl, (exec_start)
        ld      (exec_rec), hl
autoload_stage:
        ld      a, (exec_sec)
        or      a
        jr      z, autoload_stream
        dec     a
        ld      (exec_sec), a
        ld      de, (exec_rec)
        ld      hl, tscm_loadbuf
        ld      a, (fs_drv)
        or      a
        jr      nz, autoload_rd
        call    C_DREAD
        jr      autoload_rdchk
autoload_rd:
        call    C_RREAD
autoload_rdchk:
        jp      c, autoload_bigfail
        ld      hl, tscm_loadbuf
        ld      de, (exec_off)
        ld      bc, 256
        call    emm_write
        ld      hl, (exec_off)
        ld      de, 256
        add     hl, de
        ld      (exec_off), hl
        ld      hl, (exec_rec)
        inc     hl
        ld      (exec_rec), hl
        jr      autoload_stage
autoload_stream:
        ld      hl, 0
        ld      (auto_off), hl
        ld      hl, (exec_size)
        ld      (auto_rem), hl
        xor     a
        ld      (auto_have), a
        ld      (auto_have + 1), a
autoload_fill:
        ld      hl, SCRPSIZE
        ld      de, (auto_have)
        or      a
        sbc     hl, de                  ; want
        ld      (auto_take), hl
        ld      de, (auto_rem)
        or      a
        sbc     hl, de
        jr      c, autoload_have_take   ; want < rem
        ld      hl, (auto_rem)
        ld      (auto_take), hl
autoload_have_take:
        ld      hl, (auto_take)
autoload_take:
        ld      (auto_take), hl
        ld      a, h
        or      l
        jp      z, autoload_evalall
        ld      hl, SCRBUF
        ld      de, (auto_have)
        add     hl, de
        ld      de, (auto_off)
        ld      bc, (auto_take)
        call    emm_read
        ld      hl, (auto_off)
        ld      de, (auto_take)
        add     hl, de
        ld      (auto_off), hl
        ld      hl, (auto_rem)
        ld      de, (auto_take)
        or      a
        sbc     hl, de
        ld      (auto_rem), hl
        ld      hl, (auto_have)
        ld      de, (auto_take)
        add     hl, de
        ld      (auto_have), hl
        ld      hl, (auto_rem)
        ld      a, h
        or      l
        jr      z, autoload_evalall
        call    auto_scan               ; hl = cut or 0
        ld      a, h
        or      l
        jr      nz, autoload_havecut
        ; No form boundary in a full buffer.  A comment
        ; longer than SCRPSIZE is not a form at all:
        ; evaluate all but the last byte (the reader
        ; stops at the buffer end inside the comment),
        ; and the shift below rewrites the one remainder
        ; byte to ';' so the comment continues into the
        ; next chunk instead of its tail being read as a
        ; symbol.  A single form/atom/string longer than
        ; SCRPSIZE still fails honestly.  (B40: a
        ; 512-byte script whose tail was one long comment
        ; printed its output, then reported NO FILE.)
        ld      a, (auto_state)
        cp      2
        jr      nz, autoload_formlong
        ld      a, (auto_depth)
        or      a
        jr      z, autoload_comcont
autoload_formlong:
        ; one form/atom/string over SCRPSIZE: mark
        ; it so the caller does not report NO FILE
        ; for a file that exists (B40)
        ld      a, 3
        ld      (auto_state), a
        jp      autoload_bigfail
autoload_comcont:
        ld      hl, (auto_have)
        dec     hl
autoload_havecut:
        ld      (auto_cut), hl
        call    auto_user
        ld      hl, SCRBUF
        ld      de, (auto_cut)
        call    auto_eval
        call    auto_extent
        ; shift the remainder to the buffer head
        ld      hl, (auto_have)
        ld      de, (auto_cut)
        or      a
        sbc     hl, de
        ld      (auto_have), hl
        ld      b, h
        ld      c, l
        ld      hl, SCRBUF
        ld      de, (auto_cut)
        add     hl, de
        ld      de, SCRBUF
        ld      a, b
        or      c
        jp      z, autoload_fill
        ldir
        ; long-comment continuation (above): the sole
        ; remainder byte becomes the comment opener
        ld      hl, (auto_have)
        dec     hl
        ld      a, h
        or      l
        jp      nz, autoload_fill
        ld      a, (auto_state)
        cp      2
        jp      nz, autoload_fill
        ld      a, ';'
        ld      (SCRBUF), a
        jp      autoload_fill
autoload_evalall:
        call    auto_user
        ld      hl, SCRBUF
        ld      de, (auto_have)
        call    auto_eval
        call    autoload_free
        jp      autoload_ok
autoload_bigfail:
        call    autoload_free
        jp      autoload_fail
; auto_user/auto_extent: cfio_base switch between the
; user's CFIO base and the autoload staging extent.
; Evaluation runs with the user base so file primitives
; (and exec-program, which has its own exec_* state)
; behave normally while streaming.
auto_user:
        ld      hl, (auto_oldbase)
        ld      (cfio_base), hl
        ld      a, (auto_oldbase + 2)
        ld      (cfio_base + 2), a
        ret
auto_extent:
        ld      hl, (auto_base)
        ld      (cfio_base), hl
        ld      a, (auto_base + 2)
        ld      (cfio_base + 2), a
        ret
autoload_free:
        call    auto_user
        xor     a
        ld      hl, (auto_head)
        push    af
        ld      a, 7
        ld      (cfio_svc), a
        pop     af
        call    ep_call_a
autoload_uend:
        ld      a, (auto_slot)
        push    af
        ld      a, 5
        ld      (cfio_svc), a
        pop     af
        jp      ep_call_a
; auto_scan: last top-level form boundary in
; SCRBUF[0..auto_have) -> hl = cut length or 0.
auto_scan:
        ld      hl, SCRBUF
        ld      (auto_ptr), hl
        ld      hl, 0
        ld      (auto_cut), hl
        xor     a
        ld      (auto_depth), a
        ld      (auto_state), a         ; 0 code 1 str 2 comment
        ld      hl, (auto_have)
        ld      (auto_left), hl
auto_scan_l:
        ld      hl, (auto_left)
        ld      a, h
        or      l
        jp      z, auto_scan_done
        dec     hl
        ld      (auto_left), hl
        ld      hl, (auto_ptr)
        ld      a, (hl)
        inc     hl
        ld      (auto_ptr), hl
        ld      b, a
        ld      a, (auto_state)
        cp      1
        jr      z, auto_in_str
        cp      2
        jr      z, auto_in_com
        ld      a, b
        cp      '"'
        jr      z, auto_to_str
        cp      ';'
        jr      z, auto_to_com
        cp      '('
        jr      z, auto_open
        cp      ')'
        jr      z, auto_close
        cp      ' '
        jr      z, auto_maybe
        cp      10
        jr      z, auto_maybe
        cp      13
        jr      z, auto_maybe
        cp      9
        jr      z, auto_maybe
        jr      auto_scan_l
auto_to_str:
        ld      a, 1
        ld      (auto_state), a
        jr      auto_scan_l
auto_to_com:
        ld      a, 2
        ld      (auto_state), a
        jr      auto_scan_l
auto_in_str:
        ld      a, b
        cp      '"'
        jr      nz, auto_scan_l
        xor     a
        ld      (auto_state), a
        jr      auto_scan_l
auto_in_com:
        ld      a, b
        cp      10
        jr      nz, auto_scan_l
        xor     a
        ld      (auto_state), a
        jr      auto_maybe
auto_open:
        ld      a, (auto_depth)
        inc     a
        ld      (auto_depth), a
        jr      auto_scan_l
auto_close:
        ld      a, (auto_depth)
        or      a
        jr      z, auto_scan_l
        dec     a
        ld      (auto_depth), a
        jr      auto_scan_l
auto_maybe:
        ld      a, (auto_depth)
        or      a
        jp      nz, auto_scan_l
        ld      hl, (auto_ptr)
        ld      de, SCRBUF
        or      a
        sbc     hl, de
        ld      (auto_cut), hl
        jp      auto_scan_l
auto_scan_done:
        ld      hl, (auto_cut)
        ret

tscm_repl:
        ld      hl, msg_banner
        call    con_puts
tscm_repl_l:
        ; top-level boundary: clear the transient GC root
        ; segment (evaluator/primitive temporaries) and the
        ; stale packaging value slots, so the previous
        ; form's graph is not retained by accident into the
        ; next collection (2026-12-19).  err_land reports
        ; (lk_sym included) before landing here.
        ld      hl, gc_glob_b
        ld      de, gc_glob_b + 1
        ld      bc, gc_trans_end - gc_glob_b - 1
        ld      (hl), 0
        ldir
        ld      hl, 0
        ld      (ai_list), hl
        ld      (guard_fn), hl
        ld      (dl_list), hl
        ld      (mod_root), hl
        ld      hl, msg_prompt
        call    con_puts
        call    getline                 ; a = length
        or      a
        jp      z, tscm_exit            ; empty line: return
        ld      e, a
        ld      d, 0
        ld      hl, linebuf
        call    run_source_print
        jp      tscm_repl_l



; run_source_print: hl = text, de = length.  Evaluate each
; top-level form and print its value (write mode).
run_source_print:
        call    rd_init
rsp_l:
        call    read_expr
        cp      1
        ret     z
        or      a
        jp      nz, throw_read
        ld      de, (genv)
        call    eval
        ld      a, 1
        call    print_val
        call    con_crlf
        jr      rsp_l


; getline: one line into linebuf (max 127), a = length.
getline:
        push    bc
        push    de
        push    hl
        ld      hl, linebuf
        ld      b, 127
        call    C_GETLIN
        pop     hl
        pop     de
        pop     bc
        ret


