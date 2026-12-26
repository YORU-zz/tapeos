; scroll.inc - cursor offset + screen scroll (common
; layer, built on the machine display primitives).
; cur_offset: -> hl = cur_y * width + cur_x (destroys a, de).
; Width is the console state scr_w (40 or 80, roadmap 232):
; y * 40 is computed as before and doubled in 80 mode, so
; the 40-mode offsets are unchanged.
cur_offset:
        ld      a, (cur_y)
        ld      l, a
        ld      h, 0
        add     hl, hl
        add     hl, hl
        add     hl, hl                  ; y * 8
        ld      e, l
        ld      d, h
        add     hl, hl
        add     hl, hl                  ; y * 32
        add     hl, de                  ; y * 40
        ld      a, (scr_w)
        cp      41
        jr      c, co_w40
        add     hl, hl                  ; y * 80
co_w40:
        ld      a, (cur_x)
        ld      e, a
        ld      d, 0
        add     hl, de
        ret

; scroll_up: shift the whole screen one line up, clear the
; last line. Follows the current width (roadmap 232) and
; row count (scr_h, spec 13.6): the copy runs
; [width, width*rows) -> [0, width*(rows-1)), then the
; last line is blanked.  Register-
; resident loop (2026-12-24, KPROF measurement: the old
; memory-cell loop cost ~450 cycles/cell): HL = source,
; DE = destination, the copy end (width*24) in sc_dst.
; rd_*/wr_* preserve HL/DE on every machine (X1 destroys
; BC only; MZ/PC-8801 push/pop), so the pointers stay in
; registers across the four cell accesses.
scroll_up:
        ld      a, (scr_w)
        ld      l, a
        ld      h, 0
        push    hl                      ; src = width
        ld      e, l
        ld      d, h
        ld      a, (scr_h)              ; hl = width*(rows-1)
        dec     a
        ld      b, a
su_mul:
        dec     b
        jr      z, su_muld
        add     hl, de
        jr      su_mul
su_muld:
        ld      (sc_dst), hl            ; copy end
        pop     hl                      ; src
        ld      de, 0                   ; dst
su_loop:
        call    rd_chr
        ex      de, hl
        call    wr_chr2
        ex      de, hl
        call    rd_att
        ex      de, hl
        call    wr_att2
        ex      de, hl
        inc     hl
        inc     de
        ld      a, (sc_dst)
        cp      e
        jr      nz, su_loop
        ld      a, (sc_dst + 1)
        cp      d                       ; dst == copy end: done
        jr      nz, su_loop
        ex      de, hl                  ; hl = width*(rows-1),
                                        ; de = width*rows
        ; fall into clr_range

; clr_range: blank cells [hl, de) with SPACE_CODE / attr 7.
; Shared by scroll_up and CLRSCR (console.inc).  HL/DE are
; preserved by wr_* (see scroll_up), so no stack traffic.
clr_range:
        ld      a, SPACE_CODE           ; raw display code of blank
        call    wr_chr2
        ld      a, 07h
        call    wr_att2
        inc     hl
        ld      a, h
        cp      d
        jr      nz, clr_range
        ld      a, l
        cp      e
        jr      nz, clr_range
        ret
