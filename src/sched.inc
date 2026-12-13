; sched.inc - cooperative task scheduler, machine part
; (roadmap 161, Wished 29). Included last by every shell
; build; the entry is published as shell service table
; entry 16 (SVC_SCHED, table version 3). A consumer that
; overwrote the front (e.g. TSCM at 04000h) re-registers
; its own table through C_SHLSVC to reach it.
;
; Model: a task is a closure (code + captured environment)
; owned by the consumer (TSCM). The machine part never
; calls it and never switches stacks: it only keeps the
; task table (closure value, state, wait link) and the
; counting semaphores, and answers "who runs next". The
; consumer's driver loop invokes one step of the chosen
; closure; the step ends by returning (yield/done) or by
; blocking in sem-wait. State lives in the closure's
; environment, so a step is re-entered from its start on
; the next round (state-machine style tasks).
;
; Semaphores: one kind, counting, muT-Kernel semantics.
; Waiters sleep in the table (state = waiting); there is
; no spinning anywhere. Signal wakes the longest-waiting
; task (FIFO by wait sequence); with no waiter it
; increments the count (saturating at 255). A mutex is
; the count-1 special case. When a waiter is woken the
; resource is handed to it directly (count unchanged).
;
; Entry: A = function, other registers per function.
;   0 INIT      clear task/semaphore tables
;   1 SPAWN     HL = closure value -> A = task id,
;               carry set = table full
;   2 NEXT      -> A = next runnable task id (round
;               robin), HL = its closure value;
;               carry set = none runnable, B = number
;               of waiting tasks (0 = all finished,
;               >0 = deadlock: everyone asleep)
;   3 FINISH    B = task id, C = 0 done / 1 yielded
;   4 SEM_NEW   B = initial count -> A = semaphore id,
;               carry set = table full
;   5 SEM_WAIT  B = semaphore id, C = task id ->
;               carry clear = acquired; carry set =
;               would block, task marked waiting
;   6 SEM_SIG   B = semaphore id (wake one / count++)
;   7 STATS     -> B = runnable, C = waiting,
;               D = done, E = total steps dispatched
;               (low byte; a no-spin witness: NEXT is
;               only called once per dispatched step)
; Unknown function: carry set.
; Preserves nothing except as noted.
; MZ-80K single image: excluded entirely (entry 16 is
; i_stub there) - no scheduler consumer targets the
; 80K and its 8 KB body zone (0x1000-0x2FFF) cannot
; hold it alongside ALLOC/COMMIT; see fs_core.inc.

        IF      NOT DEFINED TARGET_MZ80K
SCHED_MAXTASK   equ     16
SCHED_MAXSEM    equ     8
; task entry: closure(2) state(1) waitsem(1) waitseq(1)
SCHED_TENT      equ     5
; states
SCHED_READY     equ     1
SCHED_WAIT      equ     2
SCHED_DONE      equ     3

sched_entry:
        or      a
        jr      z, sched_init
        dec     a
        jr      z, sched_spawn
        dec     a
        jr      z, sched_next
        dec     a
        jp      z, sched_finish
        dec     a
        jp      z, sched_semnew
        dec     a
        jp      z, sched_semwait
        dec     a
        jp      z, sched_semsig
        dec     a
        jp      z, sched_stats
        scf
        ret

sched_init:
        ld      hl, sched_tasks
        ld      bc, SCHED_MAXTASK * SCHED_TENT + SCHED_MAXSEM * 2 + 3
        xor     a
sched_init_l:
        ld      (hl), a
        inc     hl
        dec     bc
        ld      a, b
        or      c
        ld      a, 0
        jr      nz, sched_init_l
        ret                     ; carry clear (xor above)

; sched_task_ptr: A = id -> HL = entry. Preserves BC/DE.
sched_task_ptr:
        push    bc
        ld      l, a
        ld      h, 0
        ld      b, h
        ld      c, a
        add     hl, hl          ; 2*id
        add     hl, hl          ; 4*id
        add     hl, bc          ; 5*id
        ld      bc, sched_tasks
        add     hl, bc
        pop     bc
        ret

; sched_state_ptr: A = id -> HL = state byte (entry + 2).
; (Roadmap 110 nucleus shrink: call sched_task_ptr /
; inc hl / inc hl at 8 sites, shared.)
sched_state_ptr:
        call    sched_task_ptr
        inc     hl
        inc     hl
        ret

sched_spawn:
        ld      (sched_tmp), hl
        xor     a               ; id scan
sched_spawn_l:
        push    af
        call    sched_state_ptr         ; state byte
        ld      a, (hl)
        or      a
        jr      z, sched_spawn_f
        pop     af
        inc     a
        cp      SCHED_MAXTASK
        jr      c, sched_spawn_l
        scf
        ret
sched_spawn_f:
        ld      (hl), SCHED_READY
        dec     hl
        dec     hl
        ld      de, (sched_tmp)
        ld      (hl), e
        inc     hl
        ld      (hl), d
        pop     af               ; A = id
        or      a               ; carry clear
        ret

sched_next:
        ld      a, (sched_rr)   ; round-robin cursor
        ld      b, SCHED_MAXTASK
sched_next_l:
        push    bc
        push    af
        call    sched_state_ptr
        ld      a, (hl)
        cp      SCHED_READY
        jr      z, sched_next_f
        pop     af
        inc     a
        cp      SCHED_MAXTASK
        jr      c, sched_next_nw
        xor     a
sched_next_nw:
        pop     bc
        djnz    sched_next_l
        ; none runnable: count waiting into B
        call    sched_count     ; B=ready C=wait D=done
        ld      b, c
        scf
        ret
sched_next_f:
        pop     af               ; A = id
        pop     bc
        push    af
        inc     a
        cp      SCHED_MAXTASK
        jr      c, sched_next_rr
        xor     a
sched_next_rr:
        ld      (sched_rr), a
        ld      hl, sched_steps
        inc     (hl)
        pop     af
        push    af
        call    sched_task_ptr
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ex      de, hl           ; HL = closure
        pop     af               ; A = id
        or      a
        ret

sched_finish:
        ld      a, b
        call    sched_state_ptr
        ld      a, c
        or      a
        ld      a, SCHED_DONE
        jr      z, sched_fin_w
        ld      a, SCHED_READY
sched_fin_w:
        ld      (hl), a
        or      a
        ret

; semaphore entry: count(1) used(1)
sched_sem_ptr:                  ; B = id -> HL = entry
        ld      a, b
        add     a, a
        ld      l, a
        ld      h, 0
        ld      de, sched_sems
        add     hl, de
        ret

sched_semnew:
        ld      c, b            ; initial count
        xor     a
sched_semnew_l:
        push    af
        ld      b, a
        call    sched_sem_ptr
        inc     hl
        ld      a, (hl)
        or      a
        jr      z, sched_semnew_f
        pop     af
        inc     a
        cp      SCHED_MAXSEM
        jr      c, sched_semnew_l
        scf
        ret
sched_semnew_f:
        ld      (hl), 1         ; used
        dec     hl
        ld      (hl), c
        pop     af
        or      a
        ret

sched_semwait:
        call    sched_sem_ptr   ; B = sem id
        ld      a, (hl)
        or      a
        jr      nz, sched_semwait_acq
        ; count 0: a task woken by SEM_SIG re-enters
        ; from its start (state-machine steps) and
        ; calls SEM_WAIT again; the resource was handed
        ; over directly, so that call must acquire.
        ; Witness: state READY, waitsem = B, waitseq
        ; nonzero (set when it blocked; cleared here).
        ld      a, c            ; task id
        call    sched_state_ptr
        ld      a, (hl)
        cp      SCHED_READY
        jr      nz, sched_semwait_block
        inc     hl
        ld      a, (hl)
        cp      b
        jr      nz, sched_semwait_block
        inc     hl
        ld      a, (hl)
        or      a
        jr      z, sched_semwait_block
        dec     hl
        ld      (hl), 0         ; waitsem cleared
        inc     hl
        ld      (hl), 0         ; waitseq cleared
        or      a               ; carry clear: acquired
        ret
sched_semwait_acq:
        call    sched_sem_ptr   ; B = sem id
        dec     (hl)            ; acquire
        or      a               ; carry clear
        ret
sched_semwait_block:
        ld      a, c            ; task id
        call    sched_state_ptr
        ld      (hl), SCHED_WAIT
        inc     hl
        ld      (hl), b         ; waitsem
        inc     hl
        ld      a, (sched_seq)
        inc     a
        ld      (sched_seq), a
        ld      (hl), a         ; waitseq (FIFO order)
        scf
        ret

sched_semsig:
        ; find waiter on B with smallest waitseq
        xor     a               ; id
        ld      c, 0FFh         ; best seq
        ld      d, 0FFh         ; best id (FF = none)
sched_semsig_l:
        push    af
        call    sched_state_ptr
        ld      a, (hl)
        cp      SCHED_WAIT
        jr      nz, sched_semsig_n
        inc     hl
        ld      a, (hl)
        cp      b
        jr      nz, sched_semsig_n
        inc     hl
        ld      a, (hl)         ; waitseq
        cp      c
        jr      nc, sched_semsig_n
        ld      c, a
        pop     af
        push    af
        ld      d, a            ; best id
sched_semsig_n:
        pop     af
        inc     a
        cp      SCHED_MAXTASK
        jr      c, sched_semsig_l
        ld      a, d
        cp      0FFh
        jr      z, sched_semsig_inc
        call    sched_state_ptr         ; wake it: resource handed
                                        ; over directly, count
                                        ; unchanged
        ld      (hl), SCHED_READY
        or      a
        ret
sched_semsig_inc:
        call    sched_sem_ptr
        ld      a, (hl)
        inc     a
        jr      z, sched_semsig_sat
        ld      (hl), a
sched_semsig_sat:
        or      a
        ret

; sched_count: -> B = ready, C = waiting, D = done
sched_count:
        ld      bc, 0
        ld      d, 0
        xor     a
sched_count_l:
        push    af
        push    bc
        push    de
        call    sched_state_ptr
        ld      a, (hl)
        pop     de
        pop     bc
        cp      SCHED_READY
        jr      nz, sched_count_w
        inc     b
        jr      sched_count_n
sched_count_w:
        cp      SCHED_WAIT
        jr      nz, sched_count_d
        inc     c
        jr      sched_count_n
sched_count_d:
        cp      SCHED_DONE
        jr      nz, sched_count_n
        inc     d
sched_count_n:
        pop     af
        inc     a
        cp      SCHED_MAXTASK
        jr      c, sched_count_l
        ret

sched_stats:
        call    sched_count
        ld      a, (sched_steps)
        ld      e, a
        or      a
        ret

sched_tasks:    ds      SCHED_MAXTASK * SCHED_TENT
sched_sems:     ds      SCHED_MAXSEM * 2
sched_rr:       db      0
sched_seq:       db      0
sched_steps:    db      0
sched_tmp:      dw      0
        ENDIF
