; gram_x1.inc - X1 GVRAM clear at boot (M3 dash fix).
; ---------------------------------------------------------------
; clear_gram: zero GVRAM bank 0 (the bytes the text/graphics
; mixer reads: offsets 8..31 of every 32-byte cell block).
;
; Why: on the X1 the graphic plane is composited UNDER the text
; plane, so any garbage in GVRAM shines through blank text cells.
; The compatible IPL leaves bytes in GVRAM (in the xmil core its
; text writes partially leak into GVRAM through the one-shot
; GVRAM write latch: PPI port C bit5 falling edge sets
; iocore.s.mode, and following port OUTs are redirected to
; gram2_o until the next IN). The leaked attribute byte (0x07)
; and character byte (0x20) show up as the infamous dash/dot
; pattern on every blank cell. An OS must clear GVRAM at boot;
; that is what this does. Port for block offset j of cell c is
; (j << 11) + c, j = 8..31 (see tools/mkd88 / README M3 notes).
; That set is exactly the consecutive port range 4000h..0ffffh:
; j=8 starts at 4000h and j=31, cell 2047 ends at 0ffffh, with
; no gaps.  Walk the port number itself instead of recomputing
; the high byte from (cell, j) for every one of the 49,152
; bytes (boot path and SYS_GRF_CLEAR both use this).
; ---------------------------------------------------------------
clear_gram:
        ld      bc, 04000h              ; first port (j=8, cell 0)
        xor     a
cg_lp:
        out     (c), a
        inc     c
        jr      nz, cg_lp
        inc     b
        jr      nz, cg_lp               ; through 0ffffh, then wrap
        ret
