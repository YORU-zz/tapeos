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
; last line [width*24, width*25) is blanked. DE holds the
; copy end across the loop (rd_*/wr_* destroy BC only).
scroll_up:
        ld      a, (scr_w)
        ld      l, a
        ld      h, 0
        ld      (sc_src), hl            ; src = width
        ld      e, l
        ld      d, h
        add     hl, hl                  ; 2 * width
        add     hl, de                  ; 3 * width
        add     hl, hl
        add     hl, hl
        add     hl, hl                  ; 24 * width
        ex      de, hl                  ; de = copy end
        ld      hl, 0
        ld      (sc_dst), hl
su_loop:
        ld      hl, (sc_src)
        call    rd_chr
        ld      (sc_tc), a
        ld      hl, (sc_src)
        call    rd_att
        ld      (sc_ta), a
        ld      hl, (sc_dst)
        ld      a, (sc_tc)
        call    wr_chr2
        ld      hl, (sc_dst)
        ld      a, (sc_ta)
        call    wr_att2
        ld      hl, (sc_src)
        inc     hl
        ld      (sc_src), hl
        ld      hl, (sc_dst)
        inc     hl
        ld      (sc_dst), hl
        ld      a, h
        cp      d
        jr      nz, su_loop
        ld      a, l
        cp      e                       ; dst == width*24: done
        jr      nz, su_loop
        ex      de, hl                  ; hl = width * 24
        ld      a, (scr_w)
        add     a, l
        ld      e, a
        ld      d, h
        jr      nc, su_clr
        inc     d                       ; de = width * 25
su_clr:                         ; fall into clr_range

; clr_range: blank cells [hl, de) with SPACE_CODE / attr 7.
; Shared by scroll_up and CLRSCR (console.inc).
clr_range:
        push    de
        push    hl
        ld      a, SPACE_CODE           ; raw display code of blank
        call    wr_chr2
        pop     hl
        push    hl
        ld      a, 07h
        call    wr_att2
        pop     hl
        pop     de
        inc     hl
        ld      a, h
        cp      d
        jr      nz, clr_range
        ld      a, l
        cp      e
        jr      nz, clr_range
        ret

