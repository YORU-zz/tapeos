; extracted overlay section (segment-backed, seat 0xefa0)
; ===============================================================
; cooperative scheduler primitives (roadmap 161)
; The machine part (task table + counting semaphores) is
; resident in the shell nucleus and reached as shell
; service table entry 16 (SVC_SCHED, table version 3).
; TSCM overwrote the front image, so it registers its own
; table through C_SHLSVC on first use.  A task is a
; 0-argument closure; each call is one step.  Returning
; #f/nil finishes the task, any other value yields to the
; next round.  (yield) ends the step early the same way.
; (sem-wait s) inside a step either acquires at once or
; puts the task to sleep (no spinning) and ends the step;
; when woken, the step is re-entered from its start, so
; tasks keep their state in the captured environment and
; put the wait at a step boundary.  (run-tasks) drives
; until every task is done (#t) or all remaining tasks
; are asleep with nobody to wake them (#f, deadlock).
; ===============================================================
sched_ensure:
        ld      a, (sched_ready)
        or      a
        ret     nz
        ld      hl, tscm_loadbuf
        ld      a, 3                    ; table version 3
        ld      b, 17                   ; entry capacity
        call    C_SHLSVC
        jp      c, throw_tape           ; no scheduler resident
        ld      hl, (tscm_loadbuf + 3 + 3 * 16 + 1)
        ld      (sched_fn), hl
        ld      a, 1
        ld      (sched_ready), a
        ret
sched_dispatch:                         ; A = function,
                                        ; HL = argument
                                        ; (SPAWN closure);
                                        ; preserve HL
        push    hl
        ld      hl, (sched_fn)
        ex      (sp), hl
        ret
sched_maybe_init:
        call    sched_ensure
        ld      a, (sched_inited)
        or      a
        ret     nz
        xor     a                       ; INIT
        call    sched_dispatch
        ld      a, 1
        ld      (sched_inited), a
        ret

; (sched-init) -> #t: clear tasks and semaphores
p_schedinit:
        call    sched_ensure
        xor     a
        call    sched_dispatch
        ld      a, 1
        ld      (sched_inited), a
        ld      hl, 0
        ld      (sched_root), hl
        jp      ret_true

; (spawn closure) -> task id
p_spawn:
        call    pa_arg1
        push    hl
        call    pa_end
        pop     hl
        ld      (sched_clo), hl
        call    sched_maybe_init
        ld      hl, (sched_clo)
        ld      a, 1                    ; SPAWN
        call    sched_dispatch
        jp      c, throw_heap           ; task table full
        ld      (sched_id), a
        ld      hl, (sched_clo)         ; GC root list
        ld      de, (sched_root)
        call    mk_cons
        ld      (sched_root), hl
        ld      a, (sched_id)
        ld      l, a
        ld      h, 0
        jp      fix_from_int

; (yield): end this step; re-entered next round
p_yield:
        ld      a, (sched_active)
        or      a
        jp      z, throw_form
        ld      a, E_YIELD
        jp      err_throw
throw_form:
        ld      a, E_FORM
        jp      err_throw

sched_arg_fix:                          ; one fixnum arg -> hl raw
        call    pa_arg1
        push    hl
        call    pa_end
        pop     hl
        jp      need_fix

; (sem-new n) -> semaphore id (counting, muT-Kernel
; semantics; n = 1 is the mutex special case)
p_semnew:
        call    sched_arg_fix           ; hl = raw n
        ld      b, l
        push    bc
        call    sched_maybe_init
        pop     bc
        ld      a, 4                    ; SEM_NEW
        call    sched_dispatch
        jp      c, throw_heap
        ld      l, a
        ld      h, 0
        jp      fix_from_int

; (sem-wait s) -> #t when acquired; sleeps otherwise
p_semwait:
        call    sched_arg_fix
        ld      b, l
        ld      a, (sched_active)
        or      a
        jp      z, throw_form
        ld      a, (sched_cur)
        ld      c, a
        ld      a, 5                    ; SEM_WAIT
        call    sched_dispatch
        jp      nc, ret_true
        ld      a, E_BLOCK              ; asleep: end step
        jp      err_throw

; (sem-signal s) -> #t: wake longest waiter, else count++
p_semsignal:
        call    sched_arg_fix
        ld      b, l
        push    bc
        call    sched_maybe_init
        pop     bc
        ld      a, 6                    ; SEM_SIG
        call    sched_dispatch
        jp      ret_true

; (task-stats) -> (ready waiting done steps)
p_taskstats:
        call    sched_maybe_init
        ld      a, 7                    ; STATS
        call    sched_dispatch          ; B C D E
        ld      hl, sched_statbuf
        ld      (hl), b
        inc     hl
        ld      (hl), c
        inc     hl
        ld      (hl), d
        inc     hl
        ld      (hl), e
        ld      hl, 0
        ld      b, 4
        ld      de, sched_statbuf + 4
p_taskstats_l:
        dec     de
        ld      a, (de)
        push    bc
        push    de
        push    hl
        ld      l, a
        ld      h, 0
        call    fix_from_int
        pop     de              ; list so far
        call    mk_cons
        pop     de              ; statbuf pointer
        pop     bc
        djnz    p_taskstats_l
        ret

; (run-tasks) -> #t all done / #f deadlock
p_runtasks:
        ld      (sched_sp), sp
        ld      hl, (save_sp)
        ld      (sched_save_sp), hl
        ld      hl, (sched_sp)
        ld      (save_sp), hl
        call    sched_maybe_init
        ld      a, 1
        ld      (sched_active), a
sched_loop:
        ld      a, 2                    ; NEXT
        call    sched_dispatch
        jr      c, sched_none
        ld      (sched_cur), a
        ld      de, 0                   ; no arguments
        call    apply_proc              ; one step
        call    truthy
        ld      c, 1                    ; yielded
        jr      nz, sched_fin
        ld      c, 0                    ; done
sched_fin:
        ld      a, (sched_cur)
        ld      b, a
        ld      a, 3                    ; FINISH
        call    sched_dispatch
        jr      sched_loop
sched_none:
        ld      hl, (sched_save_sp)
        ld      (save_sp), hl
        ld      sp, (sched_sp)
        xor     a
        ld      (sched_active), a
        ld      a, b                    ; waiting count
        or      a
        jp      z, ret_true
        jp      ret_false

