; kprof.inc - kernel profiler variant (KPROF build only).
; Generated trampoline/target tables: entry order is
; IOCS 0-36, SVC 0-31 (index+37).  The sys_tab
; display/PSG entries are not profiled: the nucleus
; frame cannot fund their trampolines beside the
; cursor-hook seat padding (docs/kprof.md).

kp_t0:
        call    kp_enter
        db      0
kp_t1:
        call    kp_enter
        db      1
kp_t2:
        call    kp_enter
        db      2
kp_t3:
        call    kp_enter
        db      3
kp_t4:
        call    kp_enter
        db      4
kp_t5:
        call    kp_enter
        db      5
kp_t6:
        call    kp_enter
        db      6
kp_t7:
        call    kp_enter
        db      7
kp_t8:
        call    kp_enter
        db      8
kp_t9:
        call    kp_enter
        db      9
kp_t10:
        call    kp_enter
        db      10
kp_t11:
        call    kp_enter
        db      11
kp_t12:
        call    kp_enter
        db      12
kp_t13:
        call    kp_enter
        db      13
kp_t14:
        call    kp_enter
        db      14
kp_t15:
        call    kp_enter
        db      15
kp_t16:
        call    kp_enter
        db      16
kp_t17:
        call    kp_enter
        db      17
kp_t18:
        call    kp_enter
        db      18
kp_t19:
        call    kp_enter
        db      19
kp_t20:
        call    kp_enter
        db      20
kp_t21:
        call    kp_enter
        db      21
kp_t22:
        call    kp_enter
        db      22
kp_t23:
        call    kp_enter
        db      23
kp_t24:
        call    kp_enter
        db      24
kp_t25:
        call    kp_enter
        db      25
kp_t26:
        call    kp_enter
        db      26
kp_t27:
        call    kp_enter
        db      27
kp_t28:
        call    kp_enter
        db      28
kp_t29:
        call    kp_enter
        db      29
kp_t30:
        call    kp_enter
        db      30
kp_t31:
        call    kp_enter
        db      31
kp_t32:
        call    kp_enter
        db      32
kp_t33:
        call    kp_enter
        db      33
kp_t34:
        call    kp_enter
        db      34
kp_t35:
        call    kp_enter
        db      35
kp_t36:
        call    kp_enter
        db      36
kp_t37:
        call    kp_count
        db      37
        jp      svc_exec_addr
kp_t38:
        call    kp_count
        db      38
        jp      svc_fs_load
kp_t39:
        call    kp_enter
        db      39
kp_t40:
        call    kp_enter
        db      40
kp_t41:
        call    kp_enter
        db      41
kp_t42:
        call    kp_enter
        db      42
kp_t43:
        call    kp_enter
        db      43
kp_t44:
        call    kp_enter
        db      44
kp_t45:
        call    kp_enter
        db      45
kp_t46:
        call    kp_enter
        db      46
kp_t47:
        call    kp_enter
        db      47
kp_t48:
        call    kp_enter
        db      48
kp_t49:
        call    kp_enter
        db      49
kp_t50:
        call    kp_enter
        db      50
kp_t51:
        call    kp_enter
        db      51
kp_t52:
        call    kp_count
        db      52
        jp      svc_tp_load
kp_t53:
        call    kp_enter
        db      53
kp_t54:
        call    kp_enter
        db      54
kp_t55:
        call    kp_enter
        db      55
kp_t56:
        call    kp_enter
        db      56
kp_t57:
        call    kp_enter
        db      57
kp_t58:
        call    kp_enter
        db      58
kp_t59:
        call    kp_enter
        db      59
kp_t60:
        call    kp_enter
        db      60
kp_t61:
        call    kp_enter
        db      61
kp_t62:
        call    kp_enter
        db      62
kp_t63:
        call    kp_enter
        db      63
kp_t64:
        call    kp_enter
        db      64
kp_t65:
        call    kp_enter
        db      65
kp_t66:
        call    kp_enter
        db      66
kp_t67:
        call    kp_enter
        db      67
kp_t68:
        call    kp_enter
        db      68

kp_targets:
        dw      i_inkey        ; 0 IINKEY
        dw      i_keyin        ; 1 IKEYIN
        dw      i_conout        ; 2 ICONOUT
        dw      i_prtmsg        ; 3 IPRTMSG
        dw      i_crlf        ; 4 ICRLF
        dw      i_getlin        ; 5 IGETLIN
        dw      i_clrscr        ; 6 ICLRSCR
        dw      i_locate        ; 7 ILOCATE
        dw      i_hexout        ; 8 IHEXOUT
        dw      i_hex16        ; 9 IHEX16
        dw      i_tinf        ; 10 ITINF
        dw      i_tdat        ; 11 ITDAT
        dw      i_twinf        ; 12 ITWINF
        dw      i_twdat        ; 13 ITWDAT
        dw      i_tctrl        ; 14 ITCTRL
        dw      i_dread        ; 15 IDREAD
        dw      i_dwrite        ; 16 IDWRITE
        dw      i_minit        ; 17 IMINIT
        dw      i_mdir        ; 18 IMDIR
        dw      i_mstore        ; 19 IMSTORE
        dw      i_delay        ; 20 IDELAY
        dw      i_beep        ; 21 IBEEP
        dw      i_rtget        ; 22 IRTGET
        dw      i_break        ; 23 IBREAK
        dw      i_rread        ; 24 IRREAD
        dw      i_rwrite        ; 25 IRWRITE
        dw      i_rinit        ; 26 IRINIT
        dw      i_mfree        ; 27 IMFREE
        dw      i_sin        ; 28 ISIN
        dw      i_sout        ; 29 ISOUT
        dw      i_spoll        ; 30 ISPOLL
        dw      i_minfo        ; 31 IMINFO
        dw      i_argadr        ; 32 IARGADR
        dw      i_shlsvc        ; 33 ISHLSVC
        dw      i_epadr        ; 34 IEPADR
        dw      i_nmadr        ; 35 INMADR
        dw      i_curget        ; 36 ICURGET
        dw      svc_exec_addr        ; 37 SEXEC
        dw      svc_fs_load        ; 38 SFS_LOAD
        dw      fs_begin        ; 39 SFS_BEGIN
        dw      dir_load_n        ; 40 SDIR_LOAD
        dw      fw_write_core        ; 41 SFW_WRITE
        dw      dir_init        ; 42 SDIR_INIT
        dw      fs_begin_fd        ; 43 SFS_BEGIN_FD
        dw      find_entry        ; 44 SFIND_ENTRY
        dw      fe_ptrs        ; 45 SFE_PTRS
        dw      mm_countfree        ; 46 SMM_COUNTFREE
        dw      svc_mm_find        ; 47 SMM_FIND
        dw      mm_blkaddr        ; 48 SMM_BLKADDR
        dw      mm_fatget        ; 49 SMM_FATGET
        dw      i_stub        ; 50 SDBG
        dw      tp_skipdat        ; 51 STP_SKIP
        dw      svc_tp_load        ; 52 STP_LOAD
        dw      sched_entry        ; 53 SSCHED
        dw      fw_alloc_core        ; 54 SFW_ALLOC
        dw      fw_commit_core        ; 55 SFW_COMMIT
        dw      fsm_stub19        ; 56 SFSM19
        dw      fsm_stub20        ; 57 SFSM20
        dw      fsm_stub21        ; 58 SFSM21
        dw      fsm_stub22        ; 59 SFSM22
        dw      fsm_stub23        ; 60 SFSM23
        dw      fsm_stub24        ; 61 SFSM24
        dw      fsm_stub25        ; 62 SFSM25
        dw      fsm_stub26        ; 63 SFSM26
        dw      fsm_stub27        ; 64 SFSM27
        dw      fsm_stub28        ; 65 SFSM28
        dw      fsm_stub29        ; 66 SFSM29
        dw      fsm_stub30        ; 67 SFSM30
        dw      svc_env        ; 68 SENV

; ---------------------------------------------------------------
; kp_enter: trampoline body.  Stack on entry:
;   [return -> index byte][caller]
; Counts the call, stamps the CTC ch3 counter, restores
; every register, and jumps to the real entry with
; kp_exit as the return address.  Inclusive timing:
; nested service calls are counted in both rows.
; ---------------------------------------------------------------
kp_enter:
        push    af
        push    bc
        push    de
        push    hl
        ld      hl, 8
        add     hl, sp
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ex      de, hl                  ; -> index byte
        ld      a, (hl)
        ld      (KPROF_TAB + 5), a
        call    kp_entry_ptr
        push    hl
        call    kp_inc24
        ld      a, (KPROF_TAB + 4)
        cp      32
        jr      nc, kp_enter_deep
        ld      l, a
        ld      h, 0
        add     hl, hl
        add     hl, hl                  ; depth x4
        ld      de, KPROF_FRAMES
        add     hl, de
        pop     de                      ; entry ptr
        ld      (hl), e
        inc     hl
        ld      (hl), d
        inc     hl
        ld      bc, 01fa3h
        in      a, (c)
        ld      (hl), a                 ; start count
        jr      kp_enter_inc
kp_enter_deep:
        pop     hl
kp_enter_inc:
        ld      hl, KPROF_TAB + 4
        inc     (hl)
        ; patch the jump to the real entry
        ld      a, (KPROF_TAB + 5)
        ld      l, a
        ld      h, 0
        add     hl, hl
        ld      de, kp_targets
        add     hl, de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      (kp_jmp + 1), de
        pop     hl
        pop     de
        pop     bc
        pop     af
        inc     sp                      ; discard index
        inc     sp                      ; return address
        push    ix                      ; return = kp_exit,
        ld      ix, kp_exit             ; without touching
        ex      (sp), ix                ; HL/AF/BC: stack now
                                        ; [kp_exit][caller]
kp_jmp:
        jp      0                       ; patched per call

; kp_exit: the real entry returns here.  Accumulate the
; elapsed CTC ticks into the frame's entry, restore the
; return registers exactly, and return to the caller.
kp_exit:
        push    af
        push    bc
        push    de
        push    hl
        ld      hl, KPROF_TAB + 4       ; depth
        dec     (hl)
        ld      a, (hl)
        cp      32
        jr      nc, kp_exit_done        ; overflow frame
        ld      l, a
        ld      h, 0
        add     hl, hl
        add     hl, hl                  ; depth x4
        ld      de, KPROF_FRAMES
        add     hl, de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)                 ; de = entry ptr
        inc     hl
        ld      a, (hl)                 ; start count
        ld      bc, 01fa3h              ; CTC ch3
        in      b, (c)                  ; now (down counter)
        sub     b                       ; delta ticks
        ld      l, a
        ld      h, 0
        ex      de, hl                  ; hl = entry, de =
        inc     hl                      ; delta
        inc     hl
        inc     hl                      ; -> ticks field
        ld      a, (hl)
        add     a, e
        ld      (hl), a
        inc     hl
        ld      a, (hl)
        adc     a, 0
        ld      (hl), a
        inc     hl
        jr      nc, kp_exit_done
        inc     (hl)
kp_exit_done:
        pop     hl
        pop     de
        pop     bc
        pop     af
        ret

; kp_count: count-only trampoline body for entries that
; do not return through the stack (SVC EXEC / FS_LOAD /
; TP_LOAD launch veneers).  Same stack shape as kp_enter;
; returns to the JP after the index byte.
kp_count:
        push    af
        push    bc
        push    de
        push    hl
        ld      hl, 8
        add     hl, sp
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ex      de, hl
        ld      a, (hl)
        ld      (KPROF_TAB + 5), a
        call    kp_entry_ptr            ; hl = entry
        call    kp_inc24
        pop     hl
        pop     de
        pop     bc
        pop     af
        ret                             ; to JP after index

; kp_entry_ptr: hl = KPROF_ENT + kp_idx * 6.
; Destroys af/de.
kp_entry_ptr:
        ld      a, (KPROF_TAB + 5)
        ld      l, a
        ld      h, 0
        ld      d, h
        ld      e, l
        add     hl, hl                  ; x2
        add     hl, de                  ; x3
        add     hl, hl                  ; x6
        ld      de, KPROF_ENT
        add     hl, de
        ret

; kp_inc24: increment the 24-bit counter at hl.
kp_inc24:
        ld      b, 3
kp_inc24_lp:
        inc     (hl)
        ret     nz
        inc     hl
        djnz    kp_inc24_lp
        ret

; kp_init: clear the table, start CTC ch3 as a
; free-running timer (prescaler 256, TC 0: one tick =
; 256 CPU cycles, period 65536 cycles), detect its
; presence, and calibrate the trampoline overhead with
; 1024 dummy calls.  Called from boot before the first
; IOCS use.  On a stock X1 (no CTC) the counter reads
; back constant: counts still work, ticks stay zero and
; the header flag says so.
kp_init:
        ld      hl, KPROF_TAB
        ld      de, KPROF_TAB + 1
        ld      bc, 0707fh - KPROF_TAB
        ld      (hl), 0
        ldir
        ld      hl, 0504bh              ; "KP"
        ld      (KPROF_TAB), hl
        ld      bc, 01fa3h
        ld      a, 025h                 ; timer, /256, TC
        out     (c), a                  ; follows
        xor     a
        out     (c), a                  ; TC 0 = 256
        in      a, (c)
        ld      e, a
        ld      hl, 1000                ; ~26000 cycles
        call    i_delay
        ld      bc, 01fa3h
        in      a, (c)
        cp      e
        jr      z, kp_init_done         ; constant: absent
        ld      (KPROF_TAB + 3), a      ; nonzero = present
        ld      b, 0                    ; 256 calls
kp_init_cal:
        push    bc
        ld      hl, 1                   ; DELAY 1 iteration:
        call    kp_t20                  ; trampoline overhead
        pop     bc
        djnz    kp_init_cal
        ; overhead = DELAY entry ticks -> header +6,
        ; then clear that entry (boot starts clean; no
        ; other entry was touched during calibration)
        ld      hl, (KPROF_ENT + 20 * 6 + 3)
        ld      (KPROF_TAB + 6), hl     ; < 65536 ticks
        ld      hl, KPROF_ENT + 20 * 6
        ld      b, 6
        call    clrz
kp_init_done:
        ret

