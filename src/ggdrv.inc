; ggdrv.inc - GGDRV: game graphics driver library
; (queue q-20261217-093010-071, 2026-12-17).
;
; A consumer-side library a game includes in its own
; binary (additional form: no resident module, the
; nucleus and SYSVER are untouched).  It gives the
; PCG text screen a double buffer with differential
; redraw, in the shape the novel describes:
;
;   - ep.20 (vertical-scroll experiment): 320x200
;     mode with a double buffer, left 240x200 game
;     area, right 80x200 score area, PCG patterns
;     shifted one dot at a time for the background,
;     scrolling one dot every three frames.  In
;     text cells that is a 30x25 game area plus a
;     10x25 score area on the 40x25 screen; gg_init
;     takes the rectangle, so both areas (or the
;     whole screen) are just parameters.  The
;     one-dot-shifted PCG pattern set itself is
;     defined through gg_pcg_def when a definition
;     path exists.
;   - ep.8 (display-list PCG drawing routine):
;     a display list of 7-byte entries
;     X, Y, width N, height M, reserved, PCG
;     pattern start address (lo, hi), terminated
;     by 0xFF, with 0xFE = skip.  gg_dlist
;     interprets that form into the back buffer.
;     Two interpretation choices are ours (taste,
;     labelled in docs/programs/ggdrv.md): the
;     reserved byte carries the cell attribute,
;     and 0xFE in the X position skips one whole
;     7-byte entry.
;
; Buffers are allocated by the consumer: gg_init
; takes a base address for 4*w*h bytes - the back
; buffer (w*h cells, char+attribute interleaved)
; followed by the displayed shadow in the same
; layout.  gg_flip compares back against shadow
; and writes only the differing cells to text
; VRAM (char port 0x3000+off, attribute port
; 0x2000+off, 40-column stride, as match3.z80's
; put_cell), updating the shadow as it goes.
; It returns the number of cells rewritten, so a
; game can budget its frame.
;
; Attribute byte: bits 0-2 colour, bit 3 reverse,
; bit 5 (0x20) PCG (match3's convention).  The
; library does not interpret attributes.
;
; The screen is assumed to be in 40-column mode
; (320x200); the consumer switches with DISP_MODE
; (RST 08H 62H) if needed, as MATCH3 does.  In
; 80-column mode the stride differs and this
; library must not be used.
;
; Register conventions per entry below.  Unless
; stated, AF/BC/DE/HL are clobbered and IX/IY are
; preserved.  One instance only (state is static);
; a game with two areas re-inits or keeps two
; buffers and re-points with gg_init, accepting a
; full redraw (the shadow is invalidated).

GG_SYS_PCG_DEF  equ     090h
GG_SYS_PCG_INFO equ     091h
GG_ATTR_PCG     equ     020h
GG_ATTR_DEF     equ     007h            ; white
GG_VSYNC_N      equ     2560            ; see gg_vsync

; ---------------------------------------------------------------
; gg_init: B = width (1..40), C = height (1..25),
; D = origin x, E = origin y (origin+size must fit
; the 40x25 screen), HL = buffer base (4*w*h bytes
; of consumer RAM).  Clears the back buffer to
; space/GG_ATTR_DEF and invalidates the shadow, so
; the first gg_flip draws every cell.  Carry set
; (nothing changed) on bad dimensions.
; ---------------------------------------------------------------
gg_init:
        ld      a, b
        or      a
        jp      z, gg_bad
        cp      41
        jp      nc, gg_bad
        ld      a, c
        or      a
        jp      z, gg_bad
        cp      26
        jp      nc, gg_bad
        ld      a, d
        add     a, b
        cp      41
        jp      nc, gg_bad
        ld      a, e
        add     a, c
        cp      26
        jp      nc, gg_bad
        ld      a, b
        ld      (gg_w), a
        ld      a, c
        ld      (gg_h), a
        ld      a, d
        ld      (gg_ox), a
        ld      a, e
        ld      (gg_oy), a
        ld      (gg_back), hl
        ; cells = w*h, bytes = cells*2
        ld      a, b
        ld      b, c                    ; b = h (loop)
        ld      hl, 0
        ld      e, a
        ld      d, 0
gg_init_mul:
        add     hl, de
        djnz    gg_init_mul
        ld      (gg_cells), hl
        add     hl, hl                  ; bytes per buffer
        ld      (gg_bytes), hl
        ld      de, (gg_back)
        add     hl, de
        ld      (gg_shadow), hl
        ld      a, ' '
        ld      c, GG_ATTR_DEF
        call    gg_clear
        call    gg_invalidate
        or      a                       ; carry clear
        ret
gg_bad:
        scf
        ret

; ---------------------------------------------------------------
; gg_invalidate: mark the shadow as not matching
; the screen; the next gg_flip redraws every cell
; (except a back cell that is literally FF/FF).
; Use after something else wrote the text screen.
; ---------------------------------------------------------------
gg_invalidate:
        ld      hl, (gg_shadow)
        ld      bc, (gg_bytes)
        ld      a, b
        or      c
        ret     z
gg_inv_loop:
        ld      (hl), 0ffh
        inc     hl
        dec     bc
        ld      a, b
        or      c
        jp      nz, gg_inv_loop
        ret

; ---------------------------------------------------------------
; gg_clear: fill the back buffer with A = char,
; C = attribute.  Does not touch the screen;
; gg_flip shows it (differentially).
; ---------------------------------------------------------------
gg_clear:
        ld      (gg_tmp_ch), a
        ld      a, c
        ld      (gg_tmp_at), a
        ld      hl, (gg_back)
        ld      bc, (gg_cells)
        ld      a, b
        or      c
        ret     z
gg_clr_loop:
        ld      a, (gg_tmp_ch)
        ld      (hl), a
        inc     hl
        ld      a, (gg_tmp_at)
        ld      (hl), a
        inc     hl
        dec     bc
        ld      a, b
        or      c
        jp      nz, gg_clr_loop
        ret

; gg_cell_ptr: D = x, E = y (buffer-relative) ->
; HL = back-buffer cell address, carry set if
; outside.  Preserves BC/DE.
gg_cell_ptr:
        ld      a, d
        ld      hl, gg_w
        cp      (hl)
        jp      nc, gg_bad
        ld      a, e
        ld      hl, gg_h
        cp      (hl)
        jp      nc, gg_bad
        push    bc
        push    de
        ld      a, (gg_w)
        ld      c, a
        ld      b, 0
        ld      hl, 0
        ld      a, e
        or      a
        jp      z, gg_cp_x
gg_cp_y:
        add     hl, bc
        dec     a
        jp      nz, gg_cp_y
gg_cp_x:
        ld      e, d
        ld      d, 0
        add     hl, de                  ; cell index
        add     hl, hl                  ; byte offset
        ld      de, (gg_back)
        add     hl, de
        pop     de
        pop     bc
        or      a
        ret

; ---------------------------------------------------------------
; gg_put: D = x, E = y, A = char, C = attribute.
; Writes the back buffer only.  Carry set (no
; write) when (x,y) is outside the rectangle.
; ---------------------------------------------------------------
gg_put:
        ld      (gg_tmp_ch), a
        ld      a, c
        ld      (gg_tmp_at), a
        call    gg_cell_ptr
        ret     c
        ld      a, (gg_tmp_ch)
        ld      (hl), a
        inc     hl
        ld      a, (gg_tmp_at)
        ld      (hl), a
        or      a
        ret

; ---------------------------------------------------------------
; gg_fill: D = x, E = y, B = width, C = height,
; L = char, H = attribute.  Fills a rectangle of
; the back buffer, clipped to the buffer bounds.
; Carry set (no write) when the rectangle is empty
; or lies wholly outside.
; ---------------------------------------------------------------
gg_fill:
        ld      a, l
        ld      (gg_tmp_ch), a
        ld      a, h
        ld      (gg_tmp_at), a
        ld      a, b
        or      a
        jp      z, gg_bad
        ld      a, c
        or      a
        jp      z, gg_bad
        ld      a, d
        ld      (gg_f_x), a
        ld      a, e
        ld      (gg_f_y), a
        ; clip width: w = min(w, gg_w - x)
        ld      a, (gg_w)
        sub     d
        jp      c, gg_bad               ; x > gg_w
        jp      z, gg_bad              ; x == gg_w
        cp      b
        jp      nc, gg_fill_w_ok
        ld      b, a
gg_fill_w_ok:
        ld      a, b
        ld      (gg_f_w), a
        ld      a, (gg_h)
        sub     e
        jp      c, gg_bad
        jp      z, gg_bad
        cp      c
        jp      nc, gg_fill_h_ok
        ld      c, a
gg_fill_h_ok:
        ld      a, c
        ld      (gg_f_h), a
gg_fill_row:
        ld      a, (gg_f_x)
        ld      d, a
        ld      a, (gg_f_y)
        ld      e, a
        call    gg_cell_ptr             ; in bounds
        ld      a, (gg_f_w)
        ld      b, a
gg_fill_col:
        ld      a, (gg_tmp_ch)
        ld      (hl), a
        inc     hl
        ld      a, (gg_tmp_at)
        ld      (hl), a
        inc     hl
        djnz    gg_fill_col
        ld      hl, gg_f_y
        inc     (hl)
        ld      hl, gg_f_h
        dec     (hl)
        jp      nz, gg_fill_row
        or      a
        ret

; ---------------------------------------------------------------
; gg_text: D = x, E = y, C = attribute, HL =
; NUL-terminated string.  Writes into the back
; buffer left to right; stops at the NUL (carry
; clear) or at the rectangle edge (carry set,
; the rest is not written).
; ---------------------------------------------------------------
gg_text:
        ld      (gg_t_ptr), hl
        ld      a, c
        ld      (gg_t_at), a
        ld      a, d
        ld      (gg_t_x), a
        ld      a, e
        ld      (gg_t_y), a
gg_text_loop:
        ld      hl, (gg_t_ptr)
        ld      a, (hl)
        or      a
        ret     z
        inc     hl
        ld      (gg_t_ptr), hl
        ld      (gg_tmp_ch), a          ; save char
        ld      a, (gg_t_x)
        ld      d, a
        ld      a, (gg_t_y)
        ld      e, a
        ld      a, (gg_t_at)
        ld      c, a
        ld      a, (gg_tmp_ch)
        call    gg_put
        ret     c
        ld      hl, gg_t_x
        inc     (hl)
        jp      gg_text_loop

; ---------------------------------------------------------------
; gg_flip: write every back-buffer cell that
; differs from the shadow to text VRAM and update
; the shadow.  Returns HL = cells rewritten
; (0 when nothing changed), carry clear.
; ---------------------------------------------------------------
gg_flip:
        ld      hl, 0
        ld      (gg_flip_n), hl
        ld      hl, (gg_back)
        ld      (gg_p_back), hl
        ld      hl, (gg_shadow)
        ld      (gg_p_shad), hl
        xor     a
        ld      (gg_cur_x), a
        ld      (gg_cur_y), a
        ld      bc, (gg_cells)
        ld      a, b
        or      c
        jp      z, gg_flip_done
gg_flip_loop:
        push    bc
        ld      hl, (gg_p_back)
        ld      a, (hl)                 ; back char
        ld      (gg_tmp_ch), a
        inc     hl
        ld      a, (hl)                 ; back attr
        ld      (gg_tmp_at), a
        inc     hl
        ld      (gg_p_back), hl
        ld      hl, (gg_p_shad)
        ld      a, (gg_tmp_ch)
        cp      (hl)
        jp      nz, gg_flip_write
        inc     hl
        ld      a, (gg_tmp_at)
        cp      (hl)
        jp      z, gg_flip_next         ; unchanged
gg_flip_write:
        ; shadow = back
        ld      hl, (gg_p_shad)
        ld      a, (gg_tmp_ch)
        ld      (hl), a
        inc     hl
        ld      a, (gg_tmp_at)
        ld      (hl), a
        ; offset = (oy+y)*40 + ox+x
        ld      a, (gg_oy)
        ld      hl, gg_cur_y
        add     a, (hl)
        ld      l, a
        ld      h, 0
        add     hl, hl                  ; 2
        add     hl, hl                  ; 4
        add     hl, hl                  ; 8
        push    hl
        add     hl, hl                  ; 16
        add     hl, hl                  ; 32
        pop     de
        add     hl, de                  ; 40*(oy+y)
        ld      a, (gg_ox)
        ld      e, a
        ld      a, (gg_cur_x)
        add     a, e
        ld      e, a
        ld      d, 0
        add     hl, de                  ; offset
        ld      a, h
        add     a, 030h
        ld      b, a
        ld      c, l
        ld      a, (gg_tmp_ch)
        out     (c), a                  ; char port
        ld      a, h
        add     a, 020h
        ld      b, a
        ld      a, (gg_tmp_at)
        out     (c), a                  ; attribute port
        ld      hl, (gg_flip_n)
        inc     hl
        ld      (gg_flip_n), hl
gg_flip_next:
        ld      hl, (gg_p_shad)
        inc     hl
        inc     hl
        ld      (gg_p_shad), hl
        ld      hl, gg_cur_x
        inc     (hl)
        ld      a, (gg_w)
        cp      (hl)
        jp      nz, gg_flip_adv
        ld      (hl), 0
        ld      hl, gg_cur_y
        inc     (hl)
gg_flip_adv:
        pop     bc
        dec     bc
        ld      a, b
        or      c
        jp      nz, gg_flip_loop
gg_flip_done:
        ld      hl, (gg_flip_n)
        or      a
        ret

; ---------------------------------------------------------------
; gg_dlist: HL = display list in the novel's
; ep.8 form.  Each entry is 7 bytes:
;   X, Y, width N, height M, reserved (= cell
;   attribute, our use), pattern address lo, hi.
; The pattern is N*M char codes in row-major
; order, expanded into the back buffer at (X,Y)
; (clipped cell by cell).  0xFF in the X position
; ends the list; 0xFE skips one 7-byte entry.
; Entries with N=0 or M=0 place nothing.
; Returns HL = cells placed, carry clear; carry
; set (HL = cells placed so far) if more than
; 256 entries are seen without a terminator.
; ---------------------------------------------------------------
gg_dlist:
        ld      (gg_dl_ptr), hl
        ld      hl, 0
        ld      (gg_dl_n), hl
        xor     a
        ld      (gg_dl_ent), a
gg_dl_loop:
        ld      hl, (gg_dl_ptr)
        ld      a, (hl)
        cp      0ffh
        jp      z, gg_dl_done
        ld      a, (gg_dl_ent)
        inc     a
        ld      (gg_dl_ent), a
        jp      z, gg_dl_over           ; wrapped past 255
        ld      hl, (gg_dl_ptr)
        ld      a, (hl)
        cp      0feh
        jp      z, gg_dl_skip
        ld      (gg_dl_x), a
        inc     hl
        ld      a, (hl)
        ld      (gg_dl_y), a
        inc     hl
        ld      a, (hl)
        ld      (gg_dl_w), a
        inc     hl
        ld      a, (hl)
        ld      (gg_dl_h), a
        inc     hl
        ld      a, (hl)
        ld      (gg_dl_at), a
        inc     hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        inc     hl
        ld      (gg_dl_ptr), hl
        ex      de, hl
        ld      (gg_dl_pat), hl
        ld      a, (gg_dl_w)
        or      a
        jp      z, gg_dl_loop
        ld      a, (gg_dl_h)
        or      a
        jp      z, gg_dl_loop
        xor     a
        ld      (gg_dl_row), a
gg_dl_rows:
        xor     a
        ld      (gg_dl_col), a
gg_dl_cols:
        ld      hl, (gg_dl_pat)
        ld      a, (hl)
        inc     hl
        ld      (gg_dl_pat), hl
        ld      c, a                    ; char saved in c
        ld      a, (gg_dl_x)
        ld      hl, gg_dl_col
        add     a, (hl)
        ld      d, a
        ld      a, (gg_dl_y)
        ld      hl, gg_dl_row
        add     a, (hl)
        ld      e, a
        ld      a, (gg_dl_at)
        ld      b, a
        ld      a, c
        ld      c, b
        call    gg_put
        jp      c, gg_dl_clipped
        ld      hl, (gg_dl_n)
        inc     hl
        ld      (gg_dl_n), hl
gg_dl_clipped:
        ld      hl, gg_dl_col
        inc     (hl)
        ld      a, (gg_dl_w)
        cp      (hl)
        jp      nz, gg_dl_cols
        ld      hl, gg_dl_row
        inc     (hl)
        ld      a, (gg_dl_h)
        cp      (hl)
        jp      nz, gg_dl_rows
        jp      gg_dl_loop
gg_dl_skip:
        ld      de, 7
        add     hl, de
        ld      (gg_dl_ptr), hl
        jp      gg_dl_loop
gg_dl_done:
        ld      hl, (gg_dl_n)
        or      a
        ret
gg_dl_over:
        ld      hl, (gg_dl_n)
        scf
        ret

; ---------------------------------------------------------------
; gg_pcg_def: A = char code, HL = 8-byte glyph
; (row 0 first, bit 7 = leftmost).  Goes through
; the PCG core-service layer (PCG_DEF, RST 08H
; 90H, spec 14.2).  Carry set is the defined
; failure (no definition path on this machine -
; the stock X1 today), propagated honestly; the
; caller falls back to built-in glyphs, as
; MATCH3 does.  A/BC/DE/HL per the service.
; gg_pcg_info: PCG_INFO (91H) passthrough:
; A = flags (bit0 PCG present, bit1 PCG_DEF
; usable), B = max code, C = glyph height,
; D = colour planes.
; ---------------------------------------------------------------
gg_pcg_def:
        rst     008h
        db      GG_SYS_PCG_DEF
        ret
gg_pcg_info:
        rst     008h
        db      GG_SYS_PCG_INFO
        ret

; ---------------------------------------------------------------
; gg_vsync: frame pacing wait, about 1/60 s.
; The stock X1 exposes no guest-readable V-Sync
; signal (in the novel, wiring the CRTC V-Sync
; into a Z80 CTC is the protagonist's hardware
; mod; mmllib.inc and clib/tblib x_vsync record
; the same finding), so this is the calibrated
; busy wait the existing consumers use
; (VSYNC_N = 2560 in clib.z80/tblib.z80, tuned
; against the emulator frame clock).  It paces a
; frame loop; it does not phase-lock to the
; raster, so a flip right after it can still
; tear on real hardware.  Preserves BC/DE/HL.
; ---------------------------------------------------------------
gg_vsync:
        push    bc
        ld      bc, GG_VSYNC_N
gg_vs_loop:
        dec     bc
        ld      a, b
        or      c
        jp      nz, gg_vs_loop
        pop     bc
        ret

; state
gg_w:           db      0
gg_h:           db      0
gg_ox:          db      0
gg_oy:          db      0
gg_back:        dw      0
gg_shadow:      dw      0
gg_cells:       dw      0
gg_bytes:       dw      0
gg_tmp_ch:      db      0
gg_tmp_at:      db      0
gg_f_x:         db      0
gg_f_y:         db      0
gg_f_w:         db      0
gg_f_h:         db      0
gg_t_ptr:       dw      0
gg_t_at:        db      0
gg_t_x:         db      0
gg_t_y:         db      0
gg_flip_n:      dw      0
gg_p_back:      dw      0
gg_p_shad:      dw      0
gg_cur_x:       db      0
gg_cur_y:       db      0
gg_dl_ptr:      dw      0
gg_dl_pat:      dw      0
gg_dl_n:        dw      0
gg_dl_ent:      db      0
gg_dl_x:        db      0
gg_dl_y:        db      0
gg_dl_w:        db      0
gg_dl_h:        db      0
gg_dl_at:       db      0
gg_dl_row:      db      0
gg_dl_col:      db      0
