; rrel.inc - RREL: RST 18H 16-bit relative jump/call
; executable format (spec 5.9, dd-mmap ep.31 goal (5)).
;
; A program using this format is assembled at org 0 and
; contains no absolute self-references: every internal
; jump/call/data reference goes through RST 18H with an
; inline op byte and a signed 16-bit displacement, so
; the image runs unmodified at any load address (not
; even page aligned) and needs no relocation table.
; The price is overhead: 4 bytes per site and a handler
; run of roughly 210 T-states for an unconditional jump
; and 340 for an unconditional call (conditional and
; RLEA forms cost more; measured 2026-12-19, see
; docs/programs/rrel.md).
;
; Usage (host pasmo; on-machine assemblers write the
; 4-byte form by hand, see docs/programs/rrel.md):
;
;         org     0
;         include "src/rrel.inc"
; rrel_main:
;         ... program body, ends with RET ...
; rrel_heap:
;         ds      64, 0
; rrel_heap_end:
; rrel_end:
;
; The author must define rrel_main, rrel_heap,
; rrel_heap_end and rrel_end.  On entry to rrel_main:
; IX = heap base (heap zeroed by the init stub),
; IY = frame pointer ((IY) = return address, locals at
; negative offsets), stack = caller's stack.  Returning
; from rrel_main restores the previous RST 18H vector
; and returns to the loader; the exit code cell
; ARGBUF+63 is the program's own business (82 form).
;
; Op byte (after RST 18H, then DW displacement relative
; to the byte after the displacement):
;   0x08          RJMP   unconditional jump
;   0x48          RCALL  unconditional call
;   0x00|cc       RJcc   conditional jump
;   0x40|cc       RCcc   conditional call
;                 cc: 0 NZ 1 Z 2 NC 3 C 4 PO 5 PE 6 P 7 M
;   0x80..0x84    RLEA_HL/DE/BC/IX/IY: pair = next+disp
;   anything else reserved: skips the displacement,
;                 returns with carry set (detectable),
;                 all other registers/flags preserved.
; Valid ops preserve AF/BC/DE/HL/IX/IY and flags across
; the transfer itself (RLEA changes only its pair);
; what a called subroutine preserves is the convention
; below, not the handler's.
;
; Register convention (IX/IY, ep.31 goal (5)):
;   IX = heap base, callee-saved.  Heap variables are
;        (IX+d), d in -128..127; larger offsets go
;        through RLEA_HL to a heap label.
;   IY = stack frame pointer, callee-saved.  A framed
;        subroutine starts with RFRAME (push IY; IY=SP)
;        and ends with RLEAVE (SP=IY; pop IY; RET):
;        (IY)=saved IY, (IY+2)=return address,
;        arguments at (IY+4)... upward, locals below.
;   AF/BC/DE/HL are caller-saved scratch.
; The handler is not reentrant: it patches its own tail
; instruction, so an interrupt handler must not use
; RST 18H (the IM1 key handler does not).

; ---- macros (pasmo) ----
rjmp    macro   t
        rst     018h
        db      008h
        dw      t - ($ + 2)
        endm
rcall   macro   t
        rst     018h
        db      048h
        dw      t - ($ + 2)
        endm
rjnz    macro   t
        rst     018h
        db      000h
        dw      t - ($ + 2)
        endm
rjz     macro   t
        rst     018h
        db      001h
        dw      t - ($ + 2)
        endm
rjnc    macro   t
        rst     018h
        db      002h
        dw      t - ($ + 2)
        endm
rjc     macro   t
        rst     018h
        db      003h
        dw      t - ($ + 2)
        endm
rjpo    macro   t
        rst     018h
        db      004h
        dw      t - ($ + 2)
        endm
rjpe    macro   t
        rst     018h
        db      005h
        dw      t - ($ + 2)
        endm
rjp     macro   t
        rst     018h
        db      006h
        dw      t - ($ + 2)
        endm
rjm     macro   t
        rst     018h
        db      007h
        dw      t - ($ + 2)
        endm
rcnz    macro   t
        rst     018h
        db      040h
        dw      t - ($ + 2)
        endm
rcz     macro   t
        rst     018h
        db      041h
        dw      t - ($ + 2)
        endm
rcnc    macro   t
        rst     018h
        db      042h
        dw      t - ($ + 2)
        endm
rcc     macro   t
        rst     018h
        db      043h
        dw      t - ($ + 2)
        endm
rcpo    macro   t
        rst     018h
        db      044h
        dw      t - ($ + 2)
        endm
rcpe    macro   t
        rst     018h
        db      045h
        dw      t - ($ + 2)
        endm
rcp     macro   t
        rst     018h
        db      046h
        dw      t - ($ + 2)
        endm
rcm     macro   t
        rst     018h
        db      047h
        dw      t - ($ + 2)
        endm
rlea_hl macro   t
        rst     018h
        db      080h
        dw      t - ($ + 2)
        endm
rlea_de macro   t
        rst     018h
        db      081h
        dw      t - ($ + 2)
        endm
rlea_bc macro   t
        rst     018h
        db      082h
        dw      t - ($ + 2)
        endm
rlea_ix macro   t
        rst     018h
        db      083h
        dw      t - ($ + 2)
        endm
rlea_iy macro   t
        rst     018h
        db      084h
        dw      t - ($ + 2)
        endm
rframe  macro
        push    iy
        ld      iy, 0
        add     iy, sp
        endm
rleave  macro
        ld      sp, iy
        pop     iy
        ret
        endm

; ---- image header (22 bytes) ----
; +0 JR init / +2 'RREL' / +6 version / +7 flags
; +8 entry offset / +10 heap offset / +12 heap size
; +14 image size / +16 saved RST 18H vector (3 bytes)
; +19 saved base cell (2 bytes) / +21 pad.
; Offsets are from the image base (= org 0
; label values).  A loader that recognises the magic
; validates entry/heap/image sizes and loads the image
; at any address without rewriting a single byte; a
; loader that does not still runs it flat, because the
; entry stub installs the handler itself.
rrel_base:
        jr      rrel_init
        db      "RREL"
        db      1                       ; version
        db      0                       ; flags
        dw      rrel_main
        dw      rrel_heap
        dw      rrel_heap_end - rrel_heap
        dw      rrel_end
        ds      3, 0                    ; saved vector
        dw      0                       ; saved base cell
        db      0                       ; pad

; ---- init stub ----
rrel_init:
        ; Find the image base.  CALL is absolute, so a
        ; position-independent stub cannot call itself;
        ; instead plant a 2-byte trampoline at the RST
        ; 18H vector (POP HL / JP (HL)) and RST into it:
        ; HL comes back holding the return address.
        ; The old vector is parked at 001Dh meanwhile.
        ld      a, (00018h)
        ld      (0001dh), a
        ld      hl, (00019h)
        ld      (0001eh), hl
        ld      a, 0e1h                 ; POP HL
        ld      (00018h), a
        ld      a, 0e9h                 ; JP (HL)
        ld      (00019h), a
        rst     018h
rrel_pc:
        ld      de, 0 - rrel_pc
        add     hl, de                  ; hl = image base
        push    hl
        pop     ix                      ; ix = base
        ; publish the base cell the handler reads, and
        ; save the previous base/vector in the header
        ; (nested RREL programs restore both on exit)
        ld      hl, (0001bh)
        ld      (ix + 19), l
        ld      (ix + 20), h
        push    ix
        pop     hl
        ld      (0001bh), hl
        ld      a, (0001dh)
        ld      (ix + 16), a
        ld      hl, (0001eh)
        ld      (ix + 17), l
        ld      (ix + 18), h
        ; install JP rrel_handler at 0018h
        push    ix
        pop     hl
        ld      de, rrel_handler
        add     hl, de
        ld      a, 0c3h
        ld      (00018h), a
        ld      (00019h), hl
        ; Patch the handler's tail-address immediates
        ; for this load address (table of operand offset
        ; / value offset pairs, 0-terminated).  This is
        ; what lets the fast path skip the base-cell
        ; arithmetic on every transfer; the image format
        ; and the header are unchanged, so old loaders
        ; and old images keep working both ways.
        push    ix
        pop     hl
        ld      de, rrel_patchtab
        add     hl, de
        push    hl
        pop     iy                      ; iy = table ptr
rrel_patch_loop:
        ld      e, (iy + 0)
        ld      d, (iy + 1)             ; de = operand off
        ld      a, d
        or      e
        jr      z, rrel_patch_done
        ld      c, (iy + 2)
        ld      b, (iy + 3)             ; bc = value off
        inc     iy
        inc     iy
        inc     iy
        inc     iy
        push    iy
        push    ix
        pop     hl
        add     hl, de
        ex      de, hl                  ; de = operand addr
        push    ix
        pop     hl
        add     hl, bc                  ; hl = value
        ex      de, hl                  ; hl = operand addr
        ld      (hl), e
        inc     hl
        ld      (hl), d
        pop     iy
        jr      rrel_patch_loop
rrel_patch_done:
        ; zero the heap (fresh state on every run)
        ld      e, (ix + 10)
        ld      d, (ix + 11)
        push    ix
        pop     hl
        add     hl, de                  ; hl = heap base
        ld      c, (ix + 12)
        ld      b, (ix + 13)
        ld      a, b
        or      c
        jr      z, rrel_noheap
rrel_zero:
        ld      (hl), 0
        inc     hl
        dec     bc
        ld      a, b
        or      c
        jr      nz, rrel_zero
rrel_noheap:
        ; ix = heap base, iy = frame pointer for main
        ld      e, (ix + 10)
        ld      d, (ix + 11)
        push    ix
        pop     hl
        add     hl, de
        push    hl
        pop     ix
        ld      iy, -2
        add     iy, sp                  ; (iy) will be
                                        ; main's return
        rcall   rrel_main
        ; restore the saved vector and base cell; the
        ; base cell still holds this image's base
        ld      hl, (0001bh)
        push    hl
        pop     ix                      ; ix = base
        ld      a, (ix + 16)
        ld      (00018h), a
        ld      l, (ix + 17)
        ld      h, (ix + 18)
        ld      (00019h), hl
        ld      l, (ix + 19)
        ld      h, (ix + 20)
        ld      (0001bh), hl
        ret

; ---- RST 18H handler ----
; Fast path (2026-12-19): unconditional jump/call are
; recognised directly at entry, conditional forms are
; separated after them, and only AF/BC are saved (DE,
; IX and IY are never touched by the jump/call paths).
; The tail addresses are immediates patched by the
; init stub for the load address, so no base-cell
; arithmetic runs per transfer.  Each tail keeps its
; opcode bytes invariant (only operands are written):
;   tail_jc   JP target
;   tail_call LD HL,old HL / JP target (the return
;             address is left on the stack top)
;   tail_lea  LD pair,target / RET
; Entry stack: [op address].  EX (SP),HL swaps it for
; the caller's HL, so HL is the op pointer and the
; saved HL sits in the return slot until a finish
; path consumes or replaces it.  The handler is not
; reentrant (tail patching), as before.
rrel_handler:
        ex      (sp), hl                ; hl = op addr
        push    af
        ld      a, (hl)
        cp      008h
        jr      z, rrel_fast_jump
        cp      048h
        jr      z, rrel_fast_call
        and     0bfh                    ; strip call bit
        cp      009h
        jr      c, rrel_cond            ; 00-07 / 40-47
        jr      rrel_slow               ; RLEA / reserved
rrel_fast_jump:
        push    bc
        inc     hl
        ld      c, (hl)
        inc     hl
        ld      b, (hl)                 ; bc = disp
        inc     hl                      ; hl = next
        jr      rrel_jump_finish
rrel_fast_call:
        push    bc
        inc     hl
        ld      c, (hl)
        inc     hl
        ld      b, (hl)
        inc     hl
        jr      rrel_call_finish
; Conditional jump/call: stack bc, af, old hl.
; The saved flags byte F is at sp+4 once the op
; address is pushed for the fetch.
rrel_cond:
        push    bc
        ld      a, (hl)                 ; a = op
        push    hl
        ld      hl, 0004h
        add     hl, sp
        ld      b, (hl)                 ; b = saved F
        pop     hl                      ; hl = op addr
        ld      c, a                    ; c = op
        and     006h
        jr      z, rrel_cc_z
        cp      002h
        jr      z, rrel_cc_c
        cp      004h
        jr      z, rrel_cc_pv
        bit     7, b                    ; S flag (P/M)
        jr      rrel_cc_done
rrel_cc_z:
        bit     6, b
        jr      rrel_cc_done
rrel_cc_c:
        bit     0, b
        jr      rrel_cc_done
rrel_cc_pv:
        bit     2, b
rrel_cc_done:
        jr      nz, rrel_flag1
        bit     0, c                    ; flag 0: taken
        jr      nz, rrel_notaken        ; only for even cc
        jr      rrel_cond_taken
rrel_flag1:
        bit     0, c                    ; flag 1: taken
        jr      z, rrel_notaken         ; only for odd cc
rrel_cond_taken:
        ld      a, c                    ; a = op
        inc     hl
        ld      c, (hl)
        inc     hl
        ld      b, (hl)                 ; bc = disp
        inc     hl                      ; hl = next
        bit     6, a
        jr      nz, rrel_call_finish
        jr      rrel_jump_finish
rrel_notaken:
        inc     hl
        inc     hl
        inc     hl                      ; hl = next
        pop     bc
        pop     af
        ex      (sp), hl                ; hl = old hl,
                                        ; (sp) = next
        ret
; Jump finish: hl = next, bc = disp,
; stack bc, af, old hl.  Restores everything and
; falls into tail_jc with the caller's stack.
rrel_jump_finish:
        add     hl, bc                  ; hl = target
rrel_jc_op:
        ld      bc, 0000h               ; patched:
                                        ; &tail_jc + 1
        ld      a, l
        ld      (bc), a
        inc     bc
        ld      a, h
        ld      (bc), a
        pop     bc
        pop     af
        pop     hl
        jr      rrel_tail_jc
; Call finish: hl = next, bc = disp,
; stack bc, af, old hl.  Leaves next on the stack
; top as the return address; tail_call restores HL
; from its patched operand before jumping.
rrel_call_finish:
        push    hl                      ; next
        add     hl, bc                  ; hl = target
rrel_call_tgt_op:
        ld      bc, 0000h               ; patched:
                                        ; &tail_call + 4
        ld      a, l
        ld      (bc), a
        inc     bc
        ld      a, h
        ld      (bc), a
        ; old HL is at sp+6 (next, bc, af, old hl)
        ld      hl, 0006h
        add     hl, sp
        ld      c, (hl)
        inc     hl
        ld      b, (hl)                 ; bc = old hl
rrel_call_old_op:
        ld      hl, 0000h               ; patched:
                                        ; &tail_call + 1
        ld      (hl), c
        inc     hl
        ld      (hl), b
        pop     hl                      ; hl = next
        pop     bc
        pop     af
        ex      (sp), hl                ; (sp) = next
        jr      rrel_tail_call
; Slow path: RLEA (80-84) and reserved ops.
; hl = op addr, stack af, old hl; BC/DE/IX/IY are
; still untouched here.
rrel_slow:
        ld      a, (hl)
        and     0f8h
        cp      080h
        jr      nz, rrel_reserved
        ld      a, (hl)
        and     007h
        cp      005h
        jr      nc, rrel_reserved
        ; RLEA: a = pair (0 HL 1 DE 2 BC 3 IX 4 IY)
        push    bc
        push    de
        ld      c, a                    ; c = pair
        inc     hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)                 ; de = disp
        inc     hl                      ; hl = next
        push    hl                      ; next
        add     hl, de
        ex      de, hl                  ; de = target
        ld      a, c
        cp      003h
        jr      c, rrel_lea16
        cp      004h
        ld      a, 0fdh                 ; IY prefix
        jr      z, rrel_lea_ixiy
        ld      a, 0ddh                 ; IX prefix
rrel_lea_ixiy:
        ld      c, 021h                 ; LD IX/IY,nn
        jr      rrel_lea_write
rrel_lea16:
        ; opcode = 21h - pair*10h (HL/DE/BC); the tail
        ; form is opcode, lo, hi, pad, so rotate the
        ; target bytes into c/e and pad with 00h in d
        ld      a, c
        add     a, a
        add     a, a
        add     a, a
        add     a, a
        ld      c, a
        ld      a, 021h
        sub     c
        ld      c, e                    ; lo
        ld      e, d                    ; hi
        ld      d, 000h                 ; pad
rrel_lea_write:
        ; a/c = tail bytes 0/1, de = target,
        ; stack next, de, bc, af, old hl
rrel_lea_op:
        ld      hl, 0000h               ; patched:
                                        ; &tail_lea
        ld      (hl), a
        inc     hl
        ld      (hl), c
        inc     hl
        ld      (hl), e
        inc     hl
        ld      (hl), d
        pop     hl                      ; hl = next
        pop     de
        pop     bc
        pop     af
        ex      (sp), hl                ; hl = old hl,
                                        ; (sp) = next
        jr      rrel_tail_lea
rrel_reserved:
        inc     hl
        inc     hl
        inc     hl                      ; hl = next
        pop     af
        ex      (sp), hl                ; hl = old hl,
                                        ; (sp) = next
        scf                             ; carry set,
                                        ; rest preserved
        ret
; Tails: opcode bytes are invariant, only the
; operand bytes are written by the handler.
rrel_tail_jc:
        db      0c3h, 0, 0              ; JP target
rrel_tail_call:
        db      021h, 0, 0              ; LD HL,old HL
        db      0c3h, 0, 0              ; JP target
rrel_tail_lea:
        db      0, 0, 0, 0, 0c9h        ; LD pair,target
                                        ; / RET
; Init patch table: operand offset, value offset.
rrel_patchtab:
        dw      rrel_jc_op + 1, rrel_tail_jc + 1
        dw      rrel_call_tgt_op + 1, rrel_tail_call + 4
        dw      rrel_call_old_op + 1, rrel_tail_call + 1
        dw      rrel_lea_op + 1, rrel_tail_lea
        dw      0
