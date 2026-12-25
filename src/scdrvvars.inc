; ---------------------------------------------------------------
; Driver variables.  The whole block must stay inside
; the overlay variable window 0xCE60..0xCF00 (the swap
; orchestrator saves/restores it); the layout offsets
; are ABI (scdrvdef.inc DV_*).  Keep this order.
; ---------------------------------------------------------------
drv_vars:
vec_op:         db      0
vec_arg:        dw      0
vec_res:        dw      0
vec_carry:      db      0
text_len:       dw      0
pend_flag:      db      0
pend_name:      ds      11
saved_ix:       dw      0
saved_iy:       dw      0
xdir:           db      0
find_rec:       dw      0
find_size:      dw      0
ff_try:         db      0               ; was dir_nblk (B26)
dir_nblk        equ     ff_try          ; DV ABI name kept
chunk_rec:      dw      0
chunk_left:     dw      0
buf_len:        dw      0
name_buf:       ds      10
targv:          dw      1, 0            ; typed argv tag
find_drv:       db      0               ; was dir_blk (B26)
dir_blk         equ     find_drv        ; DV ABI name kept
ff_begin_fn:    dw      0               ; was read_size (B26)
x_mem:          dw      0
ff_find_fn:     dw      0               ; was spare55 (B26)
rec_off:        db      0               ; chunk record offset
host_saved:     db      0
in_chunk:       db      0
