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
; run of roughly 60-110 T-states per transfer.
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
; Stack on entry: [op address].  Everything is saved,
; the tail instruction at rrel_tail is patched for the
; requested transfer, registers/flags are restored and
; control falls into the tail: JP target (jump/call),
; LD pair,target + RET (RLEA), RET (condition false),
; SCF + RET (reserved op).  For a call the stack top
; at the tail is the return address (byte after the
; displacement); for a jump it is discarded first.
rrel_handler:
        push    af
        push    bc
        push    de
        push    hl
        push    ix
        ld      hl, (0001bh)            ; image base cell
        ld      de, rrel_tail
        add     hl, de
        push    hl
        pop     ix                      ; ix = &rrel_tail
        ; stack: ix0 hl2 de4 bc6 af8 ret10
        ld      hl, 10
        add     hl, sp
        ld      e, (hl)
        inc     hl
        ld      d, (hl)                 ; de = op address
        ld      a, (de)
        ld      c, a                    ; c = op
        inc     de
        ld      a, (de)
        ld      l, a
        inc     de
        ld      a, (de)
        ld      h, a                    ; hl = displacement
        inc     de                      ; de = next
        add     hl, de                  ; hl = target
        ; write next into the return slot
        push    hl
        ld      hl, 12
        add     hl, sp
        ld      (hl), e
        inc     hl
        ld      (hl), d
        pop     hl                      ; hl = target
        ld      a, c
        bit     7, a
        jr      nz, rrel_lea
        and     030h
        jr      nz, rrel_reserved
        bit     3, c
        jr      nz, rrel_taken          ; unconditional
        ; conditional: test the saved flags (F at sp+8)
        push    hl
        ld      hl, 10
        add     hl, sp
        ld      a, (hl)                 ; a = saved F
        pop     hl
        ld      b, a
        ld      a, c
        and     006h
        jr      z, rrel_cc_z
        cp      2
        jr      z, rrel_cc_c
        cp      4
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
        jr      rrel_taken
rrel_flag1:
        bit     0, c                    ; flag 1: taken
        jr      z, rrel_notaken         ; only for odd cc
rrel_taken:
        ld      (ix + 0), 0c3h          ; JP target
        ld      (ix + 1), l
        ld      (ix + 2), h
        bit     6, c
        jr      nz, rrel_done_keep      ; call
        jr      rrel_done_jump          ; jump
rrel_notaken:
        ld      (ix + 0), 0c9h          ; RET
        jr      rrel_done_keep
rrel_reserved:
        ld      (ix + 0), 037h          ; SCF
        ld      (ix + 1), 0c9h          ; RET
        jr      rrel_done_keep
rrel_lea:
        ld      a, c
        and     0f8h
        cp      080h
        jr      nz, rrel_reserved
        ld      a, c
        and     007h
        cp      5
        jr      nc, rrel_reserved
        cp      3
        jr      c, rrel_lea16
        cp      4
        ld      a, 0fdh                 ; IY prefix
        jr      z, rrel_lea_ixiy
        ld      a, 0ddh                 ; IX prefix
rrel_lea_ixiy:
        ld      (ix + 0), a
        ld      (ix + 1), 021h          ; LD IX/IY,nn
        ld      (ix + 2), l
        ld      (ix + 3), h
        ld      (ix + 4), 0
        jr      rrel_done_keep
rrel_lea16:
        ; opcode = 21h - reg*10h (HL/DE/BC)
        ld      a, c
        and     007h
        add     a, a
        add     a, a
        add     a, a
        add     a, a
        ld      b, a
        ld      a, 021h
        sub     b
        ld      (ix + 0), a
        ld      (ix + 1), l
        ld      (ix + 2), h
        ld      (ix + 3), 0
        ld      (ix + 4), 0
rrel_done_keep:
        pop     ix
        pop     hl
        pop     de
        pop     bc
        pop     af
        jr      rrel_tail
rrel_done_jump:
        pop     ix
        pop     hl
        pop     de
        pop     bc
        pop     af
        inc     sp                      ; discard next
        inc     sp
        jr      rrel_tail
rrel_tail:
        db      0c3h, 0, 0, 0, 0        ; patched tail
        ret
