; ---------------------------------------------------------------
; scdrvaux.inc - the auxiliary half of the Scheme
; front-end driver (roadmap 158): session setup, split
; loading and teardown.  Assembled as the separate file
; SCIOVL5 at capstk (0xD000) because the driver overlay
; page cannot hold the whole driver; the overlay
; reloads this image from disk whenever it is needed
; (entry, each split-load, quit), since capstk is
; borrowed by the compiler and the swap orchestrator
; while the front end runs.  The image is stateless:
; all state lives in the overlay variable window.
; Entry table (host glue): +0 setup, +3 chunk, +6
; teardown, +9 back path.
; Addresses in the
; overlay come from
; scdrvbase.inc, generated from the overlay symbols.
; ---------------------------------------------------------------

        include "scdrvdef.inc"

CHUNK_BUF       equ     0d300h          ; 512 bytes; the macro
CHUNK_CAP       equ     512             ; table page, saved and
                                        ; restored around a load

; aux_setup: pool, core, host save, context, binds,
; resident chunk (name in pend_name).  Carry set with
; A = stage (1 pool, 2 core, 3 chunk, 4 context/bind);
; (host_saved) says whether the host overlap region
; was already swapped out (teardown then required).
; Stage 1 is retryable: the overlay resurrects the
; EPOOL image (it cannot be done from here -- the
; EPOOL seat is this image's own seat) and calls
; setup again.
aux_setup:
        xor     a
        ld      (host_saved), a
        call    pool_check
        jr      c, as_pool
        call    core_ensure
        jr      c, as_core
        xor     a
        ld      (xdir), a               ; memory -> EMM
        ld      hl, PART_BASE
        ld      de, EMM_HOST_LO
        ld      a, EMM_SWAP_HI
        ld      bc, HOST_OVL_SIZE
        call    drv_xfer
        ld      a, 1
        ld      (host_saved), a
        ld      hl, PART_BASE
        call    SCM_BASE + G_CTX_SETUP
        jr      c, as_ctx
        ld      a, 1
        call    SCM_BASE + G_CTX_SELECT
        jr      c, as_ctx
        call    bind_all
        jr      c, as_ctx
        ld      hl, drv_conout
        ld      (SCM_BASE + G_CONOUT), hl
        ld      hl, 0
        ld      (text_len), hl
        xor     a
        ld      (FRAGBUF), a
        ld      (pend_flag), a
        ld      hl, pend_name
        call    aux_chunk_body
        jr      c, as_chunk
        or      a
        ret
as_pool:
        ld      a, 1
        db      001h                    ; skip next ld a,n
as_core:
        ld      a, 2
        db      001h
as_chunk:
        ld      a, 3
        db      001h
as_ctx:
        ld      a, 4
        scf
        ret

; aux_chunk: split-load the chunk named in pend_name.
aux_chunk:
        ld      hl, pend_name
        ; fall through

; aux_chunk_body: HL = chunk name.  Saves the macro
; table page (the chunk buffer) in the EMM spare area
; around the load.
aux_chunk_body:
        push    hl
        xor     a
        call    ac_xfer                 ; memory -> EMM
        pop     hl
        call    chunk_load
        push    af
        ld      a, 1
        call    ac_xfer                 ; EMM -> memory
        pop     af
        ret
ac_xfer:
        ld      (xdir), a
        ld      hl, CHUNK_BUF
        ld      de, EMM_SPARE_LO
        ld      a, EMM_SPARE_HI
        ld      bc, CHUNK_CAP
        jp      drv_xfer

; aux_teardown: unbind the services and return to the
; module context.  The overlay restores the host image
; afterwards.
aux_teardown:
        call    unbind_all
        xor     a
        jp      SCM_BASE + G_CTX_SELECT

; ---------------------------------------------------------------
; EMM pool: the SCDRV reservation must be registered.
; The pool is cold-initialised on the first EPADR call,
; but by the time the driver runs the host has borrowed
; the EPOOL code page (0xD000) for scratch, so when the
; pool is not yet initialised the driver briefly
; resurrects the EPOOL image from disk (saving the
; borrowed page in the swap area), initialises through
; EPADR and puts the page back.
; ---------------------------------------------------------------
; pool_check: carry set unless the pool is initialised,
; capacity covers the reservation, and extent slot 3 is
; the SCDRV reservation (start 29, 10 pages, system).
pool_check:
        ld      hl, (EP_STATE)
        ld      de, 05045h              ; "EP"
        or      a
        sbc     hl, de
        jr      nz, pc_bad
        ld      hl, (EP_CAP)
        ld      de, EP_RSV_PAGE + EP_RSV_PAGES
        or      a
        sbc     hl, de
        jr      c, pc_bad
        ld      hl, EP_XTAB + EP_RSV_SLOT * 12
        ld      de, pc_exp
        ld      b, 5
pc_lp:
        ld      a, (de)
        cp      (hl)
        jr      nz, pc_bad
        inc     hl
        inc     de
        djnz    pc_lp
        or      a
        ret
pc_bad:
        scf
        ret
pc_exp:
        dw      EP_RSV_PAGE, EP_RSV_PAGES
        db      0ffh

; core_ensure: SCMCORE resident (magic + gate >= 6) is
; kept as it is -- the module context survives driver
; entry; otherwise the file is loaded and initialised.
; On return context 0 is current.  Carry = no core.
core_ensure:
        call    ce_magic
        jr      c, ce_load
        xor     a
        call    SCM_BASE + G_CTX_SELECT ; module context
        or      a                       ; (ignore E_CTX: a
        ret                             ; fresh core is in 0)
ce_load:
        ld      hl, name_scmcore
        call    file_find
        ret     c
        ld      hl, SCM_BASE
        ld      bc, SCM_ZONE_SIZE
        call    file_read
        ret     c
        call    ce_magic
        ret     c
        jp      SCM_BASE + G_INIT       ; gate_init, ctx 0
ce_magic:
        ld      a, (SCM_BASE)
        cp      'S'
        jr      nz, ce_bad
        ld      a, (SCM_BASE + 1)
        cp      'C'
        jr      nz, ce_bad
        ld      a, (SCM_BASE + 2)
        cp      6
        jr      c, ce_bad
        or      a
        ret
ce_bad:
        scf
        ret

; bind_all / unbind_all: walk bind_tab (6-byte
; entries: name, service, packed sig;
; the descriptor gate_bind wants starts at the
; service word).
bind_all:
        ld      a, G_BIND
        db      001h                    ; skip next ld a,n
unbind_all:
        ld      a, G_UNBIND
ba_go:
        ld      (ba_call + 1), a        ; patch gate entry
        ld      hl, bind_tab
ba_lp:
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        inc     hl
        ld      a, d
        or      e
        ret     z                       ; end of table
        push    hl                      ; descriptor
        ex      de, hl                  ; HL = name,
                                        ; DE = descriptor
ba_call:
        call    SCM_BASE
        pop     hl
        ret     c
        ld      de, 4
        add     hl, de
        jr      ba_lp

; ---------------------------------------------------------------
; Split loading of definition chunks.
; chunk_load: HL = chunk file name (NUL-terminated).
; Streams the file through CHUNK_BUF, evaluating each
; top-level parenthesised form as it completes.
; Carry set = file missing, form too large, or a
; Scheme error (the gate error byte holds the code).
; ---------------------------------------------------------------
chunk_load:
        ld      a, 1
        ld      (in_chunk), a           ; vec-op is refused
        call    chunk_body              ; while a chunk loads
        push    af                      ; (it would stomp this
        xor     a                       ; auxiliary image)
        ld      (in_chunk), a
        pop     af
        ret
chunk_body:
        call    file_find
        ret     c
        ld      hl, (find_rec)
        ld      (chunk_rec), hl
        ld      hl, (find_size)
        ld      (chunk_left), hl
        ld      hl, 0
        ld      (buf_len), hl
        xor     a
        ld      (rec_off), a
cl_lp:
        ld      hl, (chunk_left)
        ld      a, h
        or      l
        jp      z, cl_tail
        ; piece = min(record rest, file rest, buffer
        ; space); the record is read into DRV_DIRBUF and
        ; only the piece copied, so a form that nearly
        ; fills the buffer never reads past it
        ld      a, (rec_off)
        ld      e, a
        ld      d, 0
        ld      hl, 256
        or      a
        sbc     hl, de                  ; record rest
        ld      de, (chunk_left)
        call    cl_min
        ld      de, (buf_len)
        push    hl
        ld      hl, CHUNK_CAP
        or      a
        sbc     hl, de                  ; buffer space
        ex      de, hl
        pop     hl
        call    cl_min
        ld      b, h
        ld      c, l                    ; BC = piece
        push    bc
        ld      de, (chunk_rec)
        ld      hl, DRV_DIRBUF
        ld      a, (dir_blk)            ; find_drv (B26:
        or      a                       ; the drive file_find
        jr      z, cl_fd                ; found the chunk on)
        ld      a, (0e904h)
        push    af                      ; saved cur_drv
        ld      a, (dir_blk)
        ld      (0e904h), a             ; RREAD unit select
        call    0e448h                  ; RREAD
        pop     de                      ; D = saved cur_drv
        push    af
        ld      a, d
        ld      (0e904h), a
        pop     af
        jr      cl_got
cl_fd:
        call    C_DREAD
cl_got:
        pop     bc
        ret     c
        push    bc
        ld      hl, DRV_DIRBUF
        ld      a, (rec_off)
        ld      e, a
        ld      d, 0
        add     hl, de                  ; source
        push    hl
        ld      hl, (buf_len)
        ld      de, CHUNK_BUF
        add     hl, de
        ex      de, hl                  ; dest
        pop     hl
        ldir
        pop     bc
        ld      hl, (buf_len)
        add     hl, bc
        ld      (buf_len), hl
        ld      hl, (chunk_left)
        or      a
        sbc     hl, bc
        ld      (chunk_left), hl
        ld      a, (rec_off)
        add     a, c                    ; wraps to 0 exactly
        ld      (rec_off), a            ; at a record end
        jr      nz, cl_grew
        ld      hl, (chunk_rec)
        inc     hl
        ld      (chunk_rec), hl
cl_grew:
        ; find the last complete-form boundary
        call    chunk_boundary          ; HL = boundary index
        ld      a, h
        or      l
        jr      nz, cl_eval
        ld      hl, (buf_len)
        ld      de, CHUNK_CAP
        or      a
        sbc     hl, de
        jr      nc, cl_big              ; one form > buffer
        jp      cl_lp
cl_eval:
        push    hl                      ; boundary
        ld      de, CHUNK_BUF
        add     hl, de
        ld      a, (hl)
        push    af                      ; saved byte
        ld      (hl), 0
        ld      hl, CHUNK_BUF
        call    SCM_BASE + G_EVAL
        pop     bc                      ; B = saved byte
        pop     hl                      ; boundary
        push    af                      ; keep eval carry
        push    hl
        ld      de, CHUNK_BUF
        add     hl, de
        ld      (hl), b
        pop     hl
        pop     af
        call    cl_accept
        ret     c                       ; Scheme error
        ; shift the remainder to the buffer head
        ld      de, (buf_len)
        ex      de, hl                  ; HL = buf_len,
        or      a                       ; DE = boundary
        sbc     hl, de                  ; HL = remainder
        ld      (buf_len), hl
        ld      a, h
        or      l
        jp      z, cl_lp
        ld      b, h
        ld      c, l
        ld      hl, CHUNK_BUF
        add     hl, de
        ld      de, CHUNK_BUF
        ldir
        jp      cl_lp
cl_tail:
        ld      hl, (buf_len)
        ld      a, h
        or      l
        ret     z                       ; nothing left: ok
        ld      de, CHUNK_BUF
        add     hl, de
        ld      (hl), 0
        ld      hl, CHUNK_BUF
        call    SCM_BASE + G_EVAL
        jp      cl_accept
cl_big:
        scf
        ret
cl_min:                                 ; HL = min(HL, DE)
        push    hl
        or      a
        sbc     hl, de
        pop     hl
        ret     c
        ex      de, hl
        ret

; cl_accept: gate_eval converts the last form's value
; to an int; a chunk ending in a define yields
; E_RESULT (253), an out-of-range int E_RANGE (252).
; Both mean the forms evaluated -- accept them.
cl_accept:
        ret     nc
        ld      a, (SCM_BASE + G_ERRBYTE)
        sub     252                     ; 252/253: evaluated
        cp      2
        jr      c, cla_ok
        scf
        ret
cla_ok:
        or      a
        ret

; chunk_boundary: scan CHUNK_BUF[0..buf_len) and return
; HL = index just past the last complete top-level
; form (0 when there is none).  Tracks parenthesis
; depth, strings (with backslash escapes) and ;-comments.
chunk_boundary:
        ld      hl, CHUNK_BUF
        ld      bc, (buf_len)
        ld      de, 0                   ; D = depth,
                                        ; E = flags (bit0
                                        ; string, bit1
                                        ; comment, bit2 esc)
        ld      iy, CHUNK_BUF           ; boundary pointer
cb_lp:
        ld      a, b
        or      c
        jr      z, cb_done
        ld      a, (hl)
        inc     hl
        dec     bc
        bit     1, e                    ; in comment?
        jr      nz, cb_comment
        bit     0, e                    ; in string?
        jr      nz, cb_string
        cp      ';'
        jr      z, cb_tocomment
        cp      '"'
        jr      z, cb_tostring
        cp      '('
        jr      z, cb_open
        cp      ')'
        jr      nz, cb_lp
        ld      a, d
        or      a
        jr      z, cb_lp                ; stray ')'
        dec     d
        jr      nz, cb_lp
        push    hl
        pop     iy                      ; form completed
        jr      cb_lp
cb_comment:
        cp      10
        jr      nz, cb_lp
        res     1, e
        jr      cb_lp
cb_string:
        bit     2, e                    ; escaped?
        jr      nz, cb_esc
        cp      92                      ; backslash
        jr      z, cb_toesc
        cp      '"'
        jr      nz, cb_lp
        res     0, e
        jr      cb_lp
cb_esc:
        res     2, e
        jr      cb_lp
cb_toesc:
        set     2, e
        jr      cb_lp
cb_tocomment:
        set     1, e
        jr      cb_lp
cb_tostring:
        set     0, e
        jr      cb_lp
cb_open:
        inc     d
        jr      cb_lp
cb_done:
        push    iy
        pop     hl
        ld      de, CHUNK_BUF
        or      a
        sbc     hl, de                  ; HL = boundary index
        ret

; aux_back: replicate the swap stub's back path (the
; stub in capstk was stomped by this image): reload
; the caller overlay, restore the host variables
; (and, on SCI, RANGETAB), return to the REPL
; dispatch.  Entered by JP from the overlay with the
; stack holding [back-path return][dispatch return];
; the first is discarded here (on TBI it is the
; w2_scheme call return, so control lands back in
; TBIOVL's call_ovl2 frame -- see tbiovl2.z80).
aux_back:
        pop     hl                      ; discard sw_back
        ld      hl, SWB + 56            ; caller overlay name
        ld      de, name_ovl
        ld      bc, 10
        ldir
        call    load_ovl
        jr      c, ab_dead
IF NOT DEFINED SCDRV_TBI
        ld      hl, RNGSAVE
        ld      de, RANGETAB
        ld      bc, 160
        ldir
ENDIF
        ld      hl, VARSAVE
        ld      de, HOST_VARS
        ld      bc, HOST_VARS_SIZE
        ldir
        or      a                       ; carry clear
        ret
ab_dead:
        ld      sp, (saved_sp)
        ret
