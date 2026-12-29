; ybgfx.inc - YAHBI graphics / music / argument face
; (inventory B36).  Hu-BASIC statement names on TapeOS
; services: PSET and SCREEN go through the kernel
; display/graphic layer (SYS_GRF_POINT 71h,
; SYS_DISP_GRAM 60h, SYS_GRF_CLEAR 70h), LINE / CIRCLE
; / POINT through the .GFXDRV graphic extension
; (SYS_GRF_DRAW 72h, installed by GFXSET; absent is
; the defined FC error), PLAY / MUSIC through the
; resident MMLDRV (installed by MMLDRV; absent is FC).
; Colour is the GRF colour bits (bit0 B, bit1 R,
; bit2 G; 0 erases), default 7.  Syntax details the
; published Hu-BASIC references do not fix are the
; reproduction side's reconstruction (docs/programs/
; yahbi.md).  ARGC / ARG$ are a TapeOS extension
; (roadmap 82 consumer): argv[0] is the program name
; YAHBI consumed at startup, ARG$(0) is the first
; program argument.  The standalone form has no shell
; arguments and answers 0 / "".

C_NMADR_Y       equ     IOCS_BASE + 3 * 35

; ---- SCREEN n: 0 hide GRAM, 1 show, 2 clear+show ----
st_screen:
        call    eval_int
        ld      a, l
        cp      3
        jp      nc, err_func
        cp      2
        jr      nz, scr_go
        rst     008h
        db      070h                    ; SYS_GRF_CLEAR
        jp      c, err_func
        ld      a, 1
scr_go:
        rst     008h
        db      060h                    ; SYS_DISP_GRAM
        jp      c, err_func
        ret

; gfx_xy: '(' x ',' y ')' -> gfx_x, gfx_y
gfx_xy:
        ld      a, '('
        call    expect
        call    eval_int
        ld      (gfx_x), hl
        ld      a, ','
        call    expect
        call    eval_int
        ld      (gfx_y), hl
        ld      a, ')'
        jp      expect

; gfx_opt_color: optional ',' colour -> gfx_col
; (preset by caller).  A trailing ',' followed by a
; non-digit start is left for the caller (LINE B/BF).
gfx_opt_color:
        call    peekok
        cp      ','
        ret     nz
        call    nxtok
        ld      a, (gfx_fn)
        dec     a
        jr      nz, goc_eval
        call    peekok
        cp      'B'
        jr      z, goc_back
goc_eval:
        call    eval_int
        ld      a, l
        ld      (gfx_col), a
        ret
goc_back:
        ld      hl, (exec_ptr)
        dec     hl
        ld      (exec_ptr), hl
        ret

; ---- PSET (x,y)[,c] ----
st_pset:
        call    gfx_xy
        xor     a
        ld      (gfx_fn), a
        ld      a, 7
        ld      (gfx_col), a
        call    gfx_opt_color
        ld      hl, (gfx_x)
        ld      de, (gfx_y)
        ld      a, (gfx_col)
        rst     008h
        db      071h                    ; SYS_GRF_POINT
        jp      c, err_func
        ret

gfx_pb:
        ld      (gfx_fn), a
        ld      hl, gfx_x
        ld      de, gfx_block
        ld      bc, 8
        ldir
        ld      a, (gfx_col)
        ld      (de), a
        xor     a
        inc     de
        ld      (de), a
        ld      hl, gfx_block
        ld      a, (gfx_fn)
        rst     008h
        db      072h                    ; SYS_GRF_DRAW
        ret

; ---- LINE (x1,y1)-(x2,y2)[,c][,B|BF] ----
st_line:
        call    gfx_xy
        ld      hl, (gfx_x)
        push    hl
        ld      hl, (gfx_y)
        push    hl
        ld      a, '-'
        call    expect
        call    gfx_xy                  ; second corner
        ld      hl, (gfx_x)
        ld      (gfx_x1), hl
        ld      hl, (gfx_y)
        ld      (gfx_y1), hl
        pop     hl
        ld      (gfx_y), hl
        pop     hl
        ld      (gfx_x), hl
        ld      a, 7
        ld      (gfx_col), a
        ld      a, 1
        ld      (gfx_fn), a              ; fn1 line
        call    gfx_opt_color
        call    peekok
        cp      ','
        jr      nz, ln_go
        call    nxtok
        call    nxtok
        cp      'B'
        jp      nz, err_syntax
        ld      a, 2
        ld      (gfx_fn), a              ; fn2 rectangle
        call    peekok
        cp      'F'
        jr      nz, ln_go
        call    nxtok
        ld      a, 3
        ld      (gfx_fn), a              ; fn3 fill
ln_go:
        ld      a, (gfx_fn)
        call    gfx_pb
        jp      c, err_func
        ret

; ---- CIRCLE (x,y),r[,c] ----
st_circle:
        call    gfx_xy
        ld      a, ','
        call    expect
        call    eval_int
        ld      (gfx_x1), hl
        ld      (gfx_y1), hl
        xor     a
        ld      (gfx_fn), a
        ld      a, 7
        ld      (gfx_col), a
        call    gfx_opt_color
        ld      a, 4                    ; fn4 ellipse
        call    gfx_pb
        jp      c, err_func
        ret

; ---- PAINT: tokenised for LIST round-trip; flood
; fill has no backing service (GFXDRV fill is the
; rectangle, LINE ...,BF), so it is the defined FC
; error rather than a silent no-op (B36 empty cell).
st_paint:
        jp      err_func

; ---- POINT(x,y) -> colour ----
fn_point:
        call    gfx_xy
        ld      a, 0                    ; fn0 point get
        call    gfx_pb
        jp      c, err_func
        ld      a, (gfx_block + 8)
        ld      l, a
        ld      h, 0
        jp      push_int

; ---- PLAY "mml"[,channel] / MUSIC (alias) ----
; Blocking: ticks the driver in polling form until
; the channel stops (the CFIO /DEV/MML shape), so a
; CTC-driven resident also works (tick is harmless).
st_play:
        call    eval_expr
        call    pop_str                 ; HL ptr, BC len
        ld      a, b
        or      a
        jp      nz, err_str
        ld      de, play_buf
        ld      a, c
        or      a
        jr      z, ply_term
        ldir
ply_term:
        xor     a
        ld      (de), a
        xor     a
        ld      (play_ch), a
        call    peekok
        cp      ','
        jr      nz, ply_go
        call    nxtok
        call    eval_int
        ld      a, l
        cp      3
        jp      nc, err_func
        ld      (play_ch), a
ply_go:
        call    mml_base                ; HL = entry
        jp      c, err_func
        ld      (play_entry), hl
        ld      a, 1                    ; play
        ld      b, 0
        ld      a, (play_ch)
        ld      b, a                    ; B = channel
        ld      c, 0                    ; no loop
        ld      a, 1
        ld      hl, play_buf
        call    mml_call
        jp      c, err_func
ply_wait:
        ld      a, (play_ch)
        ld      b, a
        ld      a, 4                    ; status
        call    mml_call
        jp      c, err_func
        bit     0, a                   ; playing?
        ret     z
        ld      a, 3                    ; tick
        call    mml_call
        ld      bc, 2600                ; nominal 1/60 s
ply_spin:
        dec     bc
        ld      a, b
        or      c
        jr      nz, ply_spin
        jr      ply_wait

mml_call:
        ld      hl, (play_entry)
        jp      (hl)

; mml_base: HL = MMLDRV interface entry (base + 32)
; via the NMADR name service; carry = not resident.
mml_base:
        call    C_NMADR_Y               ; HL = table
        ret     c
        inc     hl
        inc     hl                      ; entry 0 = find
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ex      de, hl                  ; HL = find
        ld      (play_entry), hl
        ld      hl, mml_name
        xor     a                       ; kind 0
        call    mml_call
        ret     c
        ld      de, 32
        add     hl, de
        or      a
        ret
mml_name:
        db      "MMLDRV    "

; ---- ARGC / ARG$(n): TapeOS extension (82) ----
fn_argc:
        IF      STANDALONE
        ld      hl, 0
        ELSE
        call    get_argc                ; HL = argc
        ld      a, l
        or      a
        jr      z, fag_go
        dec     hl                      ; minus program name
fag_go:
        ENDIF
        jp      push_int

fn_args:
        ld      a, '('
        call    expect
        call    eval_int
        push    hl
        ld      a, ')'
        call    expect
        pop     hl
        IF      STANDALONE
        ld      hl, play_buf
        ld      bc, 0
        jp      push_str
        ELSE
        ld      a, h
        or      a
        jr      nz, fas_empty
        ld      a, l
        inc     a                       ; argv[n + 1]
        jr      z, fas_empty
        call    arg_nth                 ; HL = string
        jr      c, fas_empty
        push    hl
        ld      bc, 0
fas_len:
        ld      a, (hl)
        or      a
        jr      z, fas_go
        inc     hl
        inc     bc
        jr      fas_len
fas_go:
        pop     hl
        jp      push_str
fas_empty:
        ld      hl, play_buf
        ld      bc, 0
        jp      push_str
        ENDIF

; state cells ride the iobuf scratch (file I/O is not
; concurrent with graphics/music); the MML text copy
; rides strbuf (300B) so it cannot overwrite them.
gfx_block       equ     iobuf + 224
gfx_x           equ     iobuf + 238
gfx_y           equ     iobuf + 240
gfx_x1          equ     iobuf + 242
gfx_y1          equ     iobuf + 244
gfx_col         equ     iobuf + 246
gfx_fn          equ     iobuf + 247
play_ch         equ     iobuf + 248
play_entry      equ     iobuf + 249
play_buf        equ     strbuf
