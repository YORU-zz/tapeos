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
; last line. Follows the current width (roadmap 232): the
; copy runs [width, width*25) -> [0, width*24), then the
; last line [width*24, width*25) is blanked.  Register-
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
        add     hl, hl                  ; 2 * width
        add     hl, de                  ; 3 * width
        add     hl, hl
        add     hl, hl
        add     hl, hl                  ; 24 * width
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
        cp      d                       ; dst == width*24: done
        jr      nz, su_loop
        ex      de, hl                  ; hl = width*24,
                                        ; de = width*25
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
