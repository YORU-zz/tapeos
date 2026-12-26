; ybfile.inc - YAHBI file / tape / Scheme gate.
; LOAD/SAVE/FILES work on TOSD (via the embedded fs1prog
; layer) and on Hu-BASIC format disks (own driver, spec
; 3.8).  Program files are stored as source text.
; ---------------------------------------------------------------

; ---- emit machinery (shared by LIST and SAVE) ----
; emit_mode: 0 = console, 1 = byte stream, 2 = count only.
; sv_kind (mode 1): 0 = TOSD records, 1 = Hu-BASIC groups,
; 2 = memory (tape image build).
emit_a:
        push    hl
        push    bc
        push    de
        ld      (emit_ch), a
        ld      a, (emit_mode)
        or      a
        jr      z, em_console
        cp      2
        jr      z, em_count
        ; stream mode
        ld      a, (sv_kind)
        cp      2
        jr      z, em_mem
        ld      hl, (sv_count)
        inc     hl
        ld      (sv_count), hl
        ld      hl, iobuf
        ld      a, (sv_pos)
        ld      l, a
        ld      a, (emit_ch)
        ld      (hl), a
        ld      a, (sv_pos)
        inc     a
        ld      (sv_pos), a
        jr      nz, em_done
        call    emit_flush
        jr      em_done
em_mem:
        ld      hl, (sv_count)
        inc     hl
        ld      (sv_count), hl
        ld      hl, (sv_mptr)
        ld      de, (str_top)
        or      a
        sbc     hl, de
        jr      c, em_memok
        pop     de
        pop     bc
        pop     hl
        jp      err_mem
em_memok:
        ld      hl, (sv_mptr)
        ld      a, (emit_ch)
        ld      (hl), a
        inc     hl
        ld      (sv_mptr), hl
        jr      em_done
em_count:
        ld      hl, (sv_count)
        inc     hl
        ld      (sv_count), hl
        jr      em_done
em_console:
        ld      a, (emit_ch)
        call    prt_a
em_done:
        pop     de
        pop     bc
        pop     hl
        ret
emit_ch: db 0
emit_mode: db 0
sv_kind: db 0
sv_pos: db 0
sv_count: dw 0
sv_mptr: dw 0
; emit_flush: write iobuf (256 bytes) to the current target.
emit_flush:
        xor     a
        ld      (sv_pos), a
        ld      a, (sv_kind)
        or      a
        jr      nz, ef_hub
        ; TOSD
        ld      de, (sv_rec)
        ld      hl, iobuf
        ld      a, (file_drv)
        or      a
        jr      nz, ef_rd
        call    C_DWRITE
        jr      ef_adv
ef_rd:  call    rd_pre                  ; unit from fs_drv
        call    C_RWRITE
        call    rd_post
ef_adv: ld      hl, (sv_rec)
        inc     hl
        ld      (sv_rec), hl
        ret
ef_hub: ; record = chain[gidx] * 16 + sect
        ld      a, (sv_gidx)
        ld      hl, hub_chain
        ld      e, a
        ld      d, 0
        add     hl, de
        ld      a, (hl)             ; group
        ld      l, a
        ld      h, 0
        add     hl, hl
        add     hl, hl
        add     hl, hl
        add     hl, hl              ; *16
        ld      a, (sv_sect)
        ld      e, a
        ld      d, 0
        add     hl, de
        ex      de, hl
        ld      hl, iobuf
        call    C_DWRITE
        ld      a, (sv_sect)
        inc     a
        cp      16
        jr      nz, ef_h2
        xor     a
        ld      (sv_sect), a
        ld      a, (sv_gidx)
        inc     a
        ld      (sv_gidx), a
        ret
ef_h2:  ld      (sv_sect), a
        ret
sv_rec: dw 0
sv_gidx: db 0
sv_sect: db 0
; emit_finish: pad the partial buffer with 0x1a and flush.
emit_finish:
        ld      a, (sv_pos)
        or      a
        ret     z
        ld      hl, iobuf
        ld      a, (sv_pos)
        ld      l, a
ef_pad: ld      (hl), 01ah
        inc     hl
        inc     a
        jr      nz, ef_pad
        jp      emit_flush
; emit_u16de: DE -> decimal via emit_a
emit_u16de:
        ld      hl, ebuf + 5
        ld      (eu_ptr), hl
        inc     hl
        xor     a
        ld      (hl), a
        ld      b, 0
eu_l:   ld      a, d
        or      e
        jr      z, eu_p
        push    bc
        ld      h, d
        ld      l, e
        ld      de, 10
        call    div16
        ex      de, hl
        add     a, '0'
        ld      hl, (eu_ptr)
        ld      (hl), a
        dec     hl
        ld      (eu_ptr), hl
        pop     bc
        inc     b
        jr      eu_l
eu_p:   ld      a, b
        or      a
        jr      nz, eu_g
        ld      a, '0'
        jp      emit_a
eu_g:   ld      hl, (eu_ptr)
        inc     hl
eu_gl:  ld      a, (hl)
        or      a
        ret     z
        call    emit_a
        inc     hl
        jr      eu_gl
eu_ptr: dw 0
ebuf:   ds 8

; ---- filename handling ----
; fname_from_str: HL = ptr, BC = len -> fnamebuf (NUL-term,
; case preserved), (file_drv) from an optional drive
; prefix "0:" (FD) / "1:" (RD0) / "2:" (RD1).
fname_from_str:
        xor     a
        ld      (file_drv), a
        ld      a, b
        or      a
        jp      nz, err_disk        ; name too long
        ld      a, c
        cp      2
        jr      c, ff_copy
        push    hl
        ld      a, (hl)
        sub     '0'
        cp      3
        jr      nc, ff_back             ; not 0/1/2
        ld      (file_drv), a           ; tentative
        inc     hl
        ld      a, (hl)
        cp      ':'
        jr      nz, ff_back2
        inc     hl
        pop     de                      ; discard saved ptr
        dec     c
        dec     c
        jr      ff_copy
ff_back2:
        xor     a
        ld      (file_drv), a           ; not a prefix
ff_back:
        pop     hl
ff_copy:
        ld      de, fnamebuf
        ld      a, c
        or      a
        jr      z, ff_end
ff_l:   ld      a, (hl)
        ld      (de), a
        inc     hl
        inc     de
        dec     c
        jr      nz, ff_l
ff_end: xor     a
        ld      (de), a
        ret
file_drv: db 0
; fname_from_stream: bare filename at exec_ptr (letters,
; digits, '.', '_') -> fnamebuf; or a string expression.
fname_arg:
        call    peekok
        cp      '"'
        jr      z, fa_str
        cp      'A'
        jr      c, fa_str           ; expression fallback
        cp      'Z' + 1
        jr      nc, fa_str
        ; bare name: copy chars
        ld      hl, (exec_ptr)
        ld      de, fnamebuf
        xor     a
        ld      (file_drv), a
fa_bl:  ld      a, (hl)
        call    upcase_a
        cp      'A'
        jr      c, fa_bc
        cp      'Z' + 1
        jr      c, fa_bok
fa_bc:  cp      '0'
        jr      c, fa_bd
        cp      '9' + 1
        jr      c, fa_bok
fa_bd:  cp      '.'
        jr      z, fa_bok
        cp      '_'
        jr      z, fa_bok
        jr      fa_bdone
fa_bok: ld      (de), a
        inc     de
        inc     hl
        jr      fa_bl
fa_bdone:
        ld      (exec_ptr), hl
        xor     a
        ld      (de), a
        ret
fa_str: call    eval_expr
        call    pop_str
        jp      fname_from_str

; ---- format detection ----
; disk_detect: (file_drv) set -> (disk_fmt):
; 0 = TOSD (fs_begin done), 1 = Hu-BASIC.  err_disk if
; neither.  Hu-BASIC is FD-only.
disk_detect:
        ld      a, (file_drv)
        ld      (fs_drv), a
        call    fs_begin
        jr      c, dd_hub
        xor     a
        ld      (disk_fmt), a
        ret
dd_hub: ld      a, (file_drv)
        or      a
        jp      nz, err_disk
        ld      hl, dirbuf_area
        ld      de, 0
        call    C_DREAD
        ld      hl, dirbuf_area
        ld      a, (hl)
        cp      001h
        jp      nz, err_disk
        ld      de, 14
        add     hl, de
        ld      a, (hl)
        cp      'S'
        jp      nz, err_disk
        inc     hl
        ld      a, (hl)
        cp      'y'
        jp      nz, err_disk
        inc     hl
        ld      a, (hl)
        cp      's'
        jp      nz, err_disk
        ld      a, 1
        ld      (disk_fmt), a
        ret
disk_fmt: db 0

; ===============================================================
; LOAD
; ===============================================================
st_load:
        call    fname_arg
        call    load_program
        ; chaining from within a program
        ld      a, (imm_mode)
        or      a
        ret     nz
        call    clear_vars
        ld      hl, (prog_base)
        ld      (cur_line), hl
        inc     hl
        inc     hl
        inc     hl
        inc     hl
        ld      (exec_ptr), hl
        ret
load_program_str:               ; HL = ptr, BC = len
        call    fname_from_str
load_program:
        call    disk_detect
        call    prog_new
        xor     a
        ld      (ld_valid), a
        ld      a, (disk_fmt)
        or      a
        jr      z, lp_tosd
        call    hub_open_read
        jr      lp_feed
lp_tosd:
        ld      hl, fnamebuf
        call    parse_name
        jp      c, err_disk
        call    find_entry_fold         ; read side
        jp      c, err_disk
        ; entry: +10 start, +12 units
        push    hl                  ; entry
        ld      de, 10
        add     hl, de
        ld      a, (hl)
        inc     hl
        ld      h, (hl)
        ld      l, a
        ld      (ld_rec), hl
        pop     hl
        ld      de, 12
        add     hl, de
        ld      a, (hl)
        inc     hl
        ld      h, (hl)
        ld      l, a
        ld      (ld_left), hl
        xor     a
        ld      (ld_kind), a
        ld      a, 255
        ld      (ld_pos), a         ; force refill
lp_feed:
        call    load_lines
        call    clear_vars
        ret
; ---- byte feeder ----
; ld_getbyte: -> A = byte; carry at EOF.
ld_getbyte:
        ld      a, (ld_kind)
        cp      2
        jr      z, lg_mem
        ld      a, (ld_pos)
        cp      255
        jr      nz, lg_serve
        ld      a, (ld_valid)
        or      a
        jr      z, lg_refill
lg_serve:
        ld      a, (ld_pos)
        ld      hl, iobuf
        ld      l, a
        ld      a, (hl)
        push    af
        ld      a, (ld_pos)
        cp      255
        jr      z, lg_last
        inc     a
        ld      (ld_pos), a
        jr      lg_out
lg_last:
        xor     a
        ld      (ld_valid), a   ; buffer spent: refill next
lg_out: pop     af
        or      a
        ret
lg_refill:
        call    ld_fill
        jr      c, lg_eof
        xor     a
        ld      (ld_pos), a
        ld      a, 1
        ld      (ld_valid), a
        jr      ld_getbyte
lg_eof: scf
        ret
lg_mem: ld      hl, (ld_mptr)
        ld      de, (ld_mend)
        ld      a, l
        cp      e
        jr      nz, lg_m1
        ld      a, h
        cp      d
        jr      z, lg_eof
lg_m1:  ld      a, (hl)
        inc     hl
        ld      (ld_mptr), hl
        or      a
        ret
ld_kind: db 0
ld_pos: db 0
ld_valid: db 0
ld_rec: dw 0
ld_left: dw 0
ld_mptr: dw 0
ld_mend: dw 0
; ld_fill: read the next record into iobuf; carry at end.
ld_fill:
        ld      a, (ld_kind)
        or      a
        jr      nz, lf_hub
        ; TOSD sequential
        ld      hl, (ld_left)
        ld      a, h
        or      l
        jr      z, lg_eof2
        dec     hl
        ld      (ld_left), hl
        ld      de, (ld_rec)
        ld      hl, iobuf
        ld      a, (file_drv)
        or      a
        jr      nz, lf_rd
        call    C_DREAD
        jr      lf_adv
lf_rd:  call    rd_pre                  ; unit from fs_drv
        call    C_RREAD
        call    rd_post
lf_adv: ld      hl, (ld_rec)
        inc     hl
        ld      (ld_rec), hl
        or      a
        ret
lg_eof2:
        scf
        ret
lf_hub: ; Hu-BASIC chain walk
        ld      a, (ld_hleft)
        or      a
        jr      z, lg_eof2
        dec     a
        ld      (ld_hleft), a
        ld      a, (ld_grp)
        ld      l, a
        ld      h, 0
        add     hl, hl
        add     hl, hl
        add     hl, hl
        add     hl, hl
        ld      a, (ld_sect)
        ld      e, a
        ld      d, 0
        add     hl, de
        ex      de, hl
        ld      hl, iobuf
        call    C_DREAD
        ld      a, (ld_sect)
        inc     a
        ld      (ld_sect), a
        cp      16
        jr      nz, lf_ok
        ; next group (unless that was the last one)
        xor     a
        ld      (ld_sect), a
        ld      a, (ld_last)
        or      a
        jr      nz, lf_eofset
        ld      a, (ld_nextg)
        ld      (ld_grp), a
        call    hub_fat_setup       ; sets ld_hleft/ld_nextg
        jr      lf_ok
lf_eofset:
        xor     a
        ld      (ld_hleft), a
lf_ok:  or      a                   ; sector delivered: no EOF
        ret
ld_grp: db 0
ld_sect: db 0
ld_nextg: db 0
ld_hleft: db 0
; hub_fat_setup: for group (ld_grp), using the FAT copy in
; idxbuf_area: set (ld_hleft) = sectors in this group and
; (ld_nextg) = next group (if any).  The caller multiplies
; ld_hleft into a total when starting a chain (see
; hub_open_read, which loops over the whole chain length
; by re-calling this per group via ld_hleft countdown in
; lf_hub... in fact lf_hub counts down per sector using
; ld_hleft as "sectors left in current group").
hub_fat_setup:
        ld      a, (ld_grp)
        ld      hl, idxbuf_area
        ld      e, a
        ld      d, 0
        add     hl, de
        ld      a, (hl)             ; FAT byte
        cp      080h
        jr      nc, hf_last
        ld      (ld_nextg), a
        ld      a, 16
        ld      (ld_hleft), a
        xor     a
        ld      (ld_last), a
        ret
hf_last:
        sub     080h
        inc     a
        ld      (ld_hleft), a
        xor     a
        ld      (ld_nextg), a
        ld      a, 1
        ld      (ld_last), a
        ret
ld_last: db 0
; hub_open_read: find (fnamebuf) as an Asc file on the
; Hu-BASIC disk; set up the feeder (kind 1).
hub_open_read:
        call    hub_find
        jp      c, err_disk
        ; (hub_type) must be Asc (004h)
        ld      a, (hub_type)
        cp      004h
        jp      nz, err_disk
        ; load FAT
        ld      hl, idxbuf_area
        ld      de, 14
        call    C_DREAD
        ld      a, (hub_group)
        ld      (ld_grp), a
        xor     a
        ld      (ld_sect), a
        call    hub_fat_setup
        ld      a, 1
        ld      (ld_kind), a
        ld      a, 255
        ld      (ld_pos), a
        ret
hub_type: db 0
hub_group: db 0
hub_slot: dw 0                  ; dir slot index (0..127)
hub_slot_rec: dw 0
; hub_find: parse fnamebuf into name/ext; scan the
; directory.  -> carry if not found.  Sets (hub_type),
; (hub_group), (hub_slot), (hub_size).
hub_find:
        call    hub_split
        ld      a, 0
        ld      (hf_rec), a
hf_rl:  ld      a, (hf_rec)
        ld      e, a
        ld      d, 0
        ld      hl, 16
        add     hl, de
        ex      de, hl
        ld      hl, dirbuf_area
        call    C_DREAD
        ld      hl, dirbuf_area
        ld      b, 8                ; 8 entries per record
hf_el:  ld      a, (hl)
        cp      0ffh
        jp      z, hf_notfound
        or      a
        jr      z, hf_skip
        push    hl
        push    bc
        inc     hl                  ; name at +1
        ld      de, hub_name
        ld      b, 13
hf_nc:  ld      a, (de)
        cp      (hl)
        jr      nz, hf_dif
        inc     hl
        inc     de
        djnz    hf_nc
        ld      de, hub_ext
        ld      b, 3
hf_ec:  ld      a, (de)
        cp      (hl)
        jr      nz, hf_dif
        inc     hl
        inc     de
        djnz    hf_ec
        pop     bc
        pop     hl
        ; found: type, size, group
        ld      a, (hl)
        ld      (hub_type), a
        push    hl
        ld      de, 18
        add     hl, de
        ld      a, (hl)
        inc     hl
        ld      h, (hl)
        ld      l, a
        ld      (hub_size), hl
        pop     hl
        push    hl
        ld      de, 29
        add     hl, de
        ld      a, (hl)             ; bits 14+
        inc     hl
        ld      c, (hl)             ; bits 0..6
        inc     hl
        ld      b, (hl)             ; bits 7..13
        ld      a, c
        and     07fh
        ld      c, a
        ld      a, b
        and     07fh
        ld      b, a
        ; group = c | (b << 7) (bit 14+ ignored on 2D)
        ld      a, b
        add     a, a
        add     a, a
        add     a, a
        add     a, a
        add     a, a
        add     a, a
        add     a, a
        or      c
        ld      (hub_group), a
        ; slot index = rec*8 + (7 - b_remaining)... the
        ; caller recomputes from hf_rec and entry offset:
        pop     hl
        ; slot = (hf_rec * 8) + ((hl - dirbuf) / 32)
        ld      de, dirbuf_area
        or      a
        sbc     hl, de
        ld      a, l
        rrca
        rrca
        rrca
        rrca
        rrca
        and     007h
        ld      (hub_slot), a
        ld      a, (hf_rec)
        add     a, a
        add     a, a
        add     a, a
        ld      b, a
        ld      a, (hub_slot)
        add     a, b
        ld      (hub_slot), a
        xor     a
        ld      (hub_slot + 1), a
        or      a
        ret
hf_dif: pop     bc
        pop     hl
hf_skip:
        ld      de, 32
        add     hl, de
        dec     b
        jp      nz, hf_el
        ld      a, (hf_rec)
        inc     a
        ld      (hf_rec), a
        cp      16
        jp      nz, hf_rl
hf_notfound:
        scf
        ret
hf_rec: db 0
hub_size: dw 0
; hub_split: fnamebuf -> hub_name (13, space padded),
; hub_ext (3, space padded).
hub_split:
        ld      hl, hub_name
        ld      b, 13
        ld      a, ' '
hs_f1:  ld      (hl), a
        inc     hl
        djnz    hs_f1
        ld      hl, hub_ext
        ld      b, 3
        ld      a, ' '
hs_f2:  ld      (hl), a
        inc     hl
        djnz    hs_f2
        ld      hl, fnamebuf
        ld      de, hub_name
        ld      b, 13
hs_n:   ld      a, (hl)
        or      a
        ret     z
        cp      '.'
        jr      z, hs_ext
        ld      (de), a
        inc     hl
        inc     de
        djnz    hs_n
        ret
hs_ext: inc     hl
        ld      de, hub_ext
        ld      b, 3
hs_e:   ld      a, (hl)
        or      a
        ret     z
        ld      (de), a
        inc     hl
        inc     de
        djnz    hs_e
        ret
hub_name: ds 13
hub_ext: ds 3
; load_lines: assemble text lines from the feeder and
; store them as program lines.
load_lines:
        xor     a
        ld      (ll_len), a
        ld      (ll_cr), a
ll_byte:
        call    ld_getbyte
        jr      c, ll_eof
        cp      01ah
        jr      z, ll_eof
        or      a
        jr      z, ll_eof
        cp      13
        jr      z, ll_eol
        cp      10
        jr      z, ll_lf
        ld      e, a
        ld      a, (ll_cr)
        or      a
        jr      nz, ll_byte2
        jr      ll_put
ll_lf:  ld      a, (ll_cr)
        or      a
        jr      nz, ll_lf2
        jr      ll_eol2
ll_lf2: xor     a
        ld      (ll_cr), a
        jr      ll_byte
ll_eol: ld      a, 1
        ld      (ll_cr), a
ll_eol2:
        call    ll_process
        jr      ll_byte
ll_put:
ll_byte2:
        xor     a
        ld      (ll_cr), a
        ld      a, (ll_len)
        cp      250
        jp      nc, err_syntax
        push    de
        ld      l, a
        ld      h, 0
        ld      de, asmbuf
        add     hl, de
        pop     de
        ld      a, e
        ld      (hl), a
        ld      a, (ll_len)
        inc     a
        ld      (ll_len), a
        jr      ll_byte
ll_eof: ld      a, (ll_len)
        or      a
        ret     z
        call    ll_process
        ret
ll_len: db 0
ll_cr: db 0
; ll_process: asmbuf/(ll_len) holds one text line.
ll_process:
        ld      a, (ll_len)
        ld      hl, asmbuf
        ld      e, a
        ld      d, 0
        add     hl, de
        xor     a
        ld      (hl), a             ; NUL terminate
        ld      (ll_len), a
        ld      hl, asmbuf
        call    skip_sp
        ld      a, (hl)
        or      a
        ret     z
        call    parse_u16
        jp      c, err_syntax
        ld      (edit_no), de
        call    skip_sp
        push    hl
        ld      hl, tokbuf2
        ld      (tok_base), hl
        pop     hl
        call    tokenize
        ld      hl, tokbuf
        push    hl
        ld      de, (edit_no)
        call    store_line
        pop     hl
        ld      (tok_base), hl
        ret
; asmbuf shares linebuf (the immediate-input line
; buffer, dead while LOAD executes): the 256 bytes
; used to sit in the binary, where every byte shrinks
; the program area below the SCMCORE seat (B21).
asmbuf equ linebuf
tokbuf2: ds 512

; ===============================================================
; SAVE
; ===============================================================
st_save:
        call    fname_arg
        call    save_program
        ret
save_program:
        call    disk_detect
        ld      a, (disk_fmt)
        or      a
        jp      z, sv_tosd
        jp      hub_save
; detok_all: print every program line through emit_a.
detok_all:
        ld      hl, (prog_base)
da_l:   ld      e, (hl)
        inc     hl
        ld      d, (hl)
        dec     hl
        ld      a, d
        or      e
        ret     z
        push    hl
        push    de
        call    print_line
        pop     de
        pop     hl
        add     hl, de
        jr      da_l
; count_program: -> (sv_units) = records needed for the
; detokenized text + final 0x1a.
count_program:
        ld      a, 2
        ld      (emit_mode), a
        ld      hl, 0
        ld      (sv_count), hl
        call    detok_all
        xor     a
        ld      (emit_mode), a
        ld      hl, (sv_count)
        inc     hl                  ; final 0x1a
        dec     hl
        ld      a, h
        inc     a                   ; ceil((count)/256)
        ld      (sv_units), a
        xor     a
        ld      (sv_units + 1), a
        ret
sv_units: dw 0
sv_start: dw 0
sv_tosd:
        ld      a, (fs_mode)
        cp      2
        jp      z, err_disk
        cp      1
        jr      z, sv_fs1
        ld      a, (file_drv)
        or      a
        jp      nz, sv_legacy
        call    fs_migrate
        jp      c, err_disk
        jr      sv_fs1
sv_fs1:
        call    count_program
        ld      hl, fnamebuf
        call    parse_name
        jp      c, err_disk
        call    find_entry
        jr      c, sv_alloc
        ; delete the old file (free its extent)
        push    hl
        ld      de, 10
        add     hl, de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        inc     hl
        ld      a, (hl)
        inc     hl
        ld      h, (hl)
        ld      l, a
        ex      de, hl              ; HL = start, DE = units
        call    fs_free_extent
        pop     hl
        xor     a
        ld      (hl), a
        call    dir_save_n
sv_alloc:
        call    fs1_alloc
        jp      c, err_disk
        call    idx_save
        ; write pass
        xor     a
        ld      (sv_kind), a
        ld      (sv_pos), a
        ld      a, 1
        ld      (emit_mode), a
        ld      hl, (sv_start)
        ld      (sv_rec), hl
        ld      hl, 0
        ld      (sv_count), hl
        call    detok_all
        ld      a, 01ah
        call    emit_a
        call    emit_finish
        xor     a
        ld      (emit_mode), a
        call    flush_fd
        ; entry
        call    find_free
        jp      c, err_disk
        call    sv_fill_entry
        call    dir_save_n
        ret
; sv_fill_entry: HL = entry in DIRBUF; NAMEBUF holds the
; name; (sv_start)/(sv_rec) give start and next record.
sv_fill_entry:
        push    hl
        ld      de, NAMEBUF
        ex      de, hl
        ld      bc, 10
        ldir
        ex      de, hl
        ld      de, (sv_start)
        ld      (hl), e
        inc     hl
        ld      (hl), d
        inc     hl
        ex      de, hl
        ld      hl, (sv_rec)
        ld      bc, (sv_start)
        or      a
        sbc     hl, bc              ; units written
        ex      de, hl
        ld      (hl), e
        inc     hl
        ld      (hl), d
        inc     hl
        xor     a
        ld      (hl), a
        inc     hl
        ld      (hl), a
        pop     hl
        ret
; fs1_alloc: (sv_units) -> (sv_start); carry if no extent.
fs1_alloc:
        ld      ix, idxbuf_area + 8
        ld      a, (idxbuf_area + 4)
        ld      b, a
        or      a
        jr      z, fa_none
fa_l:   ld      e, (ix + 2)
        ld      d, (ix + 3)
        ld      hl, (sv_units)
        ld      a, l
        cp      e
        ld      a, h
        sbc     a, d
        jr      c, fa_fit
        jr      z, fa_fit
        ld      de, 4
        add     ix, de
        djnz    fa_l
fa_none:
        scf
        ret
fa_fit: ld      a, (ix + 0)
        ld      (sv_start), a
        ld      a, (ix + 1)
        ld      (sv_start + 1), a
        ld      e, (ix + 2)
        ld      d, (ix + 3)
        ld      hl, (sv_units)
        ex      de, hl
        or      a
        sbc     hl, de              ; len - units
        ld      (ix + 2), l
        ld      (ix + 3), h
        ld      e, (ix + 0)
        ld      d, (ix + 1)
        ld      hl, (sv_units)
        add     hl, de
        ld      (ix + 0), l
        ld      (ix + 1), h
        ld      a, (ix + 2)
        or      (ix + 3)
        ret     nz                  ; extent remains
        ; remove the extent: shift the rest down
        ld      a, (idxbuf_area + 4)
        dec     a
        ld      (idxbuf_area + 4), a
        ld      a, b
        dec     a
        ret     z                   ; was the last one
        ld      l, a
        ld      h, 0
        add     hl, hl
        add     hl, hl
        ld      b, h
        ld      c, l                ; BC = bytes to move
        push    ix
        pop     de
        push    ix
        pop     hl
        inc     hl
        inc     hl
        inc     hl
        inc     hl
        ldir
        or      a
        ret
sv_legacy:
        ; legacy RAMDISK: append at the header pointer
        call    count_program
        ld      hl, fnamebuf
        call    parse_name
        jp      c, err_disk
        call    find_entry
        jr      c, svl_alloc
        xor     a
        ld      (hl), a
        call    dir_save_n
svl_alloc:
        xor     a
        ld      (dirblk), a
        call    dir_load_n
        ld      hl, dirbuf_area + 6
        ld      a, (hl)
        inc     hl
        ld      h, (hl)
        ld      l, a
        ld      (sv_start), hl
        ld      de, (sv_units)
        add     hl, de
        ld      de, (fs_cap)
        or      a
        sbc     hl, de
        jp      nc, err_disk
        xor     a
        ld      (sv_kind), a
        ld      (sv_pos), a
        ld      a, 1
        ld      (emit_mode), a
        ld      hl, (sv_start)
        ld      (sv_rec), hl
        ld      hl, 0
        ld      (sv_count), hl
        call    detok_all
        ld      a, 01ah
        call    emit_a
        call    emit_finish
        xor     a
        ld      (emit_mode), a
        call    find_free
        jp      c, err_disk
        call    sv_fill_entry
        call    dir_save_n
        ; header next-free = sv_rec
        xor     a
        ld      (dirblk), a
        call    dir_load_n
        ld      hl, dirbuf_area + 6
        ld      de, (sv_rec)
        ld      (hl), e
        inc     hl
        ld      (hl), d
        call    dir_save_n
        ret
; ---- Hu-BASIC SAVE ----
hub_save:
        call    hub_split
        ld      hl, idxbuf_area
        ld      de, 14
        call    C_DREAD             ; FAT copy
        call    hub_find
        jr      c, hs_new
        ld      a, (hub_type)
        and     080h
        jp      nz, err_disk        ; a directory
        ; free the old chain in the FAT copy
        ld      a, (hub_group)
hs_fl:  ld      hl, idxbuf_area
        ld      e, a
        ld      d, 0
        add     hl, de
        ld      b, (hl)
        ld      (hl), 0
        ld      a, b
        cp      080h
        jr      nc, hs_new
        jr      hs_fl
hs_new:
        call    count_program
        ; records = sv_count already counted in units:
        ; count_program set (sv_units) = records needed.
        ; groups = ceil(units / 16)
        ld      hl, (sv_units)
        ld      de, 15
        add     hl, de              ; groups = (units + 15) >> 4
        ld      a, h
        add     a, a
        add     a, a
        add     a, a
        add     a, a                ; H << 4
        ld      b, a
        ld      a, l
        rrca
        rrca
        rrca
        rrca
        and     00fh                ; L >> 4
        or      b
        ld      (hs_ngroups), a
        ; allocate groups from the FAT copy
        ld      hl, hub_chain
        ld      (hs_cp), hl
        xor     a
        ld      (hs_got), a
        ld      b, 2                ; first candidate group
hs_al:  ld      a, (hs_got)
        ld      hl, hs_ngroups
        cp      (hl)
        jr      z, hs_linked
        ld      a, b
        cp      80
        jp      nc, err_disk
        ld      hl, idxbuf_area
        ld      e, b
        ld      d, 0
        add     hl, de
        ld      a, (hl)
        or      a
        jr      nz, hs_nx
        ld      hl, (hs_cp)
        ld      (hl), b
        inc     hl
        ld      (hs_cp), hl
        ld      a, (hs_got)
        inc     a
        ld      (hs_got), a
hs_nx:  inc     b
        jr      hs_al
hs_linked:
        ; link the chain in the FAT copy
        ld      a, (hs_ngroups)
        or      a
        jp      z, err_disk
        ld      b, a
        ld      hl, hub_chain
hs_ll:  dec     b
        jr      z, hs_last
        ld      a, (hl)
        ld      e, a
        ld      d, 0
        push    hl
        ld      hl, idxbuf_area
        add     hl, de
        pop     de
        inc     de
        ld      a, (de)             ; next group
        ld      (hl), a
        ex      de, hl
        jr      hs_ll
hs_last:
        ; last group: used sectors = units - 16*(n-1)
        ld      hl, (sv_units)
        ld      a, (hs_ngroups)
        dec     a
        ld      b, a
        ld      a, 0
hs_lu:  sub     16
        djnz    hs_lu
        add     a, l                ; used (units low byte
        ; arithmetic: units <= 1280 so this stays simple
        ; only when units < 256; general path below)
        ; general: used = units - (n-1)*16 computed in HL:
        ld      hl, (sv_units)
        ld      a, (hs_ngroups)
        dec     a
        ld      e, a
        ld      d, 0
        ex      de, hl
        add     hl, hl
        add     hl, hl
        add     hl, hl
        add     hl, hl              ; (n-1)*16
        ex      de, hl
        or      a
        sbc     hl, de              ; used sectors (1..16)
        ld      a, l
        dec     a
        or      080h
        ld      (hs_lastfat), a
        ld      hl, hub_chain
        ld      a, (hs_ngroups)
        dec     a
        ld      e, a
        ld      d, 0
        add     hl, de
        ld      a, (hl)             ; last group
        ld      hl, idxbuf_area
        ld      e, a
        ld      d, 0
        add     hl, de
        ld      a, (hs_lastfat)
        ld      (hl), a
        ; write pass
        ld      a, 1
        ld      (sv_kind), a
        ld      (emit_mode), a
        xor     a
        ld      (sv_pos), a
        ld      (sv_gidx), a
        ld      (sv_sect), a
        ld      hl, 0
        ld      (sv_count), hl
        call    detok_all
        ld      a, 01ah
        call    emit_a
        call    emit_finish
        xor     a
        ld      (emit_mode), a
        ; write FAT back
        ld      hl, idxbuf_area
        ld      de, 14
        call    C_DWRITE
        ; directory entry
        call    hub_find
        jr      c, hs_fresh
        ld      a, (hub_slot)
        jr      hs_write_entry
hs_fresh:
        call    hub_free_slot
        jp      c, err_disk
hs_write_entry:
        ; A = slot index
        ld      (hs_slot), a
        ld      e, a
        and     007h
        ld      d, a                ; entry index in record
        ld      a, e
        rrca
        rrca
        rrca
        and     01fh
        add     a, 16
        ld      (hs_erec), a
        ld      a, (hs_erec)
        ld      e, a
        ld      d, 0
        ld      hl, dirbuf_area
        call    C_DREAD
        ; entry offset = (slot & 7) * 32
        ld      a, (hs_slot)
        and     007h
        add     a, a
        add     a, a
        add     a, a
        add     a, a
        add     a, a
        ld      hl, dirbuf_area
        ld      e, a
        ld      d, 0
        add     hl, de
        ex      de, hl              ; DE = entry dest
        ld      a, 004h             ; type Asc
        ld      (de), a
        inc     de
        ld      hl, hub_name
        ld      bc, 13
        ldir
        ld      hl, hub_ext
        ld      bc, 3
        ldir
        ld      a, 020h
        ld      (de), a
        inc     de
        xor     a
        ld      b, 11               ; size(2)+load(2)+exec(2)
        ; +date(5) = 11 zero bytes
hs_zl:  ld      (de), a
        inc     de
        djnz    hs_zl
        ; start group fields
        ld      a, (hub_chain)
        ld      (hs_g0), a
        xor     a
        ld      (de), a             ; +29 bits 14+
        inc     de
        ld      a, (hs_g0)
        and     07fh
        ld      (de), a             ; +30 bits 0..6
        inc     de
        ld      a, (hs_g0)
        rrca
        rrca
        rrca
        rrca
        rrca
        rrca
        rrca
        and     001h
        ld      (de), a             ; +31 bits 7..13
        ; write the record back
        ld      a, (hs_erec)
        ld      e, a
        ld      d, 0
        ld      hl, dirbuf_area
        call    C_DWRITE
        ret
hs_ngroups: db 0
hs_got: db 0
hs_cp: dw 0
hs_lastfat: db 0
hs_slot: db 0
hs_erec: db 0
hs_g0: db 0
hub_chain: ds 80
; hub_free_slot: -> A = first free slot index; carry if
; the directory is full.
hub_free_slot:
        ld      a, 0
        ld      (hf_rec), a
hfs_rl: ld      a, (hf_rec)
        ld      e, a
        ld      d, 0
        ld      hl, 16
        add     hl, de
        ex      de, hl
        ld      hl, dirbuf_area
        call    C_DREAD
        ld      hl, dirbuf_area
        ld      b, 8
hfs_el: ld      a, (hl)
        or      a
        jr      z, hfs_found
        cp      0ffh
        jr      z, hfs_found
        ld      de, 32
        add     hl, de
        djnz    hfs_el
        ld      a, (hf_rec)
        inc     a
        ld      (hf_rec), a
        cp      16
        jr      nz, hfs_rl
        scf
        ret
hfs_found:
        ; slot = rec*8 + (8 - b)
        ld      a, 8
        sub     b
        ld      b, a
        ld      a, (hf_rec)
        add     a, a
        add     a, a
        add     a, a
        add     a, b
        or      a
        ret

; ===============================================================
; FILES
; ===============================================================
st_files:
        call    peekok
        cp      '"'
        jr      nz, fi_go
        call    eval_expr
        call    pop_str
        call    fname_from_str
fi_go:  call    disk_detect
        ld      a, (disk_fmt)
        or      a
        jp      z, fi_tosd
        jp      fi_hub
fi_tosd:
        xor     a
        ld      (fi_cnt), a
        ld      a, (fs_nblk)
        ld      (fi_nb), a
        xor     a
        ld      (dirblk), a
fi_blk: call    dir_load_n
        call    fe_ptrs             ; HL = entries, B = count
fi_el:  ld      a, (hl)
        or      a
        jr      z, fi_nx
        push    hl
        push    bc
        ld      b, 10
fi_nm:  ld      a, (hl)
        call    prt_a
        inc     hl
        djnz    fi_nm
        ld      a, ' '
        call    prt_a
        pop     bc
        pop     hl
        push    hl
        ld      de, 12
        add     hl, de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)             ; DE = units
        ld      a, d
        or      a
        jr      nz, fi_rec2
        ld      a, e
        ld      d, a
        ld      e, 0                ; DE = units * 256
        call    prt_u16de
        jr      fi_nl2
fi_rec2:
        call    prt_u16de
        ld      hl, fi_msg_rec
        call    prt_str
fi_nl2: call    prt_crlf
        ld      a, (fi_cnt)
        inc     a
        ld      (fi_cnt), a
        pop     hl
fi_nx:  ld      de, 16
        add     hl, de
        dec     b
        jp      nz, fi_el
        ld      a, (dirblk)
        inc     a
        ld      (dirblk), a
        ld      b, a
        ld      a, (fi_nb)
        cp      b
        jp      nz, fi_blk
        ret
fi_msg_rec: db " REC", 0
fi_cnt: db 0
fi_nb: db 0
fi_hub:
        ld      a, 0
        ld      (hf_rec), a
fh_rl:  ld      a, (hf_rec)
        ld      e, a
        ld      d, 0
        ld      hl, 16
        add     hl, de
        ex      de, hl
        ld      hl, dirbuf_area
        call    C_DREAD
        ld      hl, dirbuf_area
        ld      b, 8
fh_el:  ld      a, (hl)
        cp      0ffh
        jr      z, fh_done
        or      a
        jr      z, fh_nx
        push    hl
        push    bc
        ld      (fh_type), a
        inc     hl
        ld      b, 13
fh_nm:  ld      a, (hl)
        call    prt_a
        inc     hl
        djnz    fh_nm
        ld      a, '.'
        call    prt_a
        ld      b, 3
fh_x:   ld      a, (hl)
        call    prt_a
        inc     hl
        djnz    fh_x
        ld      a, ' '
        call    prt_a
        ld      a, (fh_type)
        and     087h
        cp      001h
        jr      z, fh_bin
        cp      002h
        jr      z, fh_bas
        cp      004h
        jr      z, fh_asc
        ld      hl, fh_msg_dir
        jr      fh_tp
fh_bin: ld      hl, fh_msg_bin
        jr      fh_tp
fh_bas: ld      hl, fh_msg_bas
        jr      fh_tp
fh_asc: ld      hl, fh_msg_asc
fh_tp:  call    prt_str
        call    prt_crlf
        pop     bc
        pop     hl
fh_nx:  ld      de, 32
        add     hl, de
        dec     b
        jp      nz, fh_el
        ld      a, (hf_rec)
        inc     a
        ld      (hf_rec), a
        cp      16
        jr      nz, fh_rl
fh_done:
        ret
fh_type: db 0
fh_msg_bin: db "Bin", 0
fh_msg_bas: db "Bas", 0
fh_msg_asc: db "Asc", 0
fh_msg_dir: db "Dir", 0

; ===============================================================
; tape: CLOAD / CSAVE
; ===============================================================
st_csave:
        call    tape_name_arg
        ; build the text image at (var_top)
        ld      hl, (var_top)
        ld      (sv_mptr), hl
        ld      a, 2
        ld      (sv_kind), a
        ld      a, 1
        ld      (emit_mode), a
        ld      hl, 0
        ld      (sv_count), hl
        call    detok_all
        ld      a, 01ah
        call    emit_a
        xor     a
        ld      (emit_mode), a
        ; header
        ld      hl, tapebuf
        ld      b, 32
        xor     a
tc_z:   ld      (hl), a
        inc     hl
        djnz    tc_z
        ld      a, 001h
        ld      (tapebuf), a
        ld      hl, tnamebuf
        ld      de, tapebuf + 1
        ld      bc, 13
        ldir
        ld      a, 'A'
        ld      (tapebuf + 14), a
        ld      a, 's'
        ld      (tapebuf + 15), a
        ld      a, 'c'
        ld      (tapebuf + 16), a
        ld      a, 020h
        ld      (tapebuf + 17), a
        ld      hl, (sv_count)
        ld      (tapebuf + 012h), hl
        ld      hl, (var_top)
        ld      (tapebuf + 014h), hl
        ld      (tapebuf + 016h), hl
        xor     a
        call    C_TCTRL             ; eject / fresh tape
        ld      hl, tapebuf
        call    C_TWINF
        ld      hl, (var_top)
        ld      de, (sv_count)
        call    C_TWDAT
        ret
st_cload:
        call    tape_name_arg
        call    prog_new
        ld      a, 4
        call    C_TCTRL             ; REW
tcl_l:  ld      hl, tapebuf
        call    C_TINF
        ld      a, (tn_want)
        or      a
        jr      z, tcl_load
        ld      hl, tapebuf + 1
        ld      de, tnamebuf
        ld      b, 13
tcl_c:  ld      a, (de)
        cp      (hl)
        jr      nz, tcl_skip
        inc     hl
        inc     de
        djnz    tcl_c
        jr      tcl_load
tcl_skip:
        call    tcl_destcalc
        ld      de, (tapebuf + 012h)
        call    C_TDAT              ; read and discard
        jr      tcl_l
tcl_load:
        ld      de, (tapebuf + 012h)
        ld      hl, (himem)
        ld      bc, (prog_base)
        or      a
        sbc     hl, bc
        ld      bc, 1024
        or      a
        sbc     hl, bc
        or      a
        sbc     hl, de
        jp      c, err_mem
        call    tcl_destcalc
        ld      de, (tapebuf + 012h)
        call    C_TDAT
        ; feed from memory (image sits at the top of free RAM:
        ; loading it over prog_base would destroy the program
        ; area's end marker that store_line's shift relies on)
        ld      hl, (tcl_dest)
        ld      (ld_mptr), hl
        ld      de, (tapebuf + 012h)
        add     hl, de
        ld      (ld_mend), hl
        ld      a, 2
        ld      (ld_kind), a
        call    load_lines
        call    clear_vars
        ret
; tcl_destcalc: HL = himem - tape size (image destination);
; also stored in (tcl_dest).
tcl_destcalc:
        ld      hl, (himem)
        ld      de, (tapebuf + 012h)
        or      a
        sbc     hl, de
        ld      (tcl_dest), hl
        ret
tcl_dest: dw 0
; tape_name_arg: optional name (string expr or bare word);
; fills tnamebuf (13, space padded); (tn_want) = 1 if a
; name was given.
tape_name_arg:
        ld      hl, tnamebuf
        ld      b, 13
        ld      a, ' '
tn_f:   ld      (hl), a
        inc     hl
        djnz    tn_f
        xor     a
        ld      (tn_want), a
        call    peekok
        cp      '"'
        jr      z, tn_str
        cp      'A'
        jr      c, tn_done
        cp      'Z' + 1
        jr      nc, tn_done
        ; bare word
        ld      hl, (exec_ptr)
        ld      de, tnamebuf
        ld      b, 13
tn_bl:  ld      a, (hl)
        cp      'A'
        jr      c, tn_bd
        cp      'Z' + 1
        jr      c, tn_bok
        cp      '0'
        jr      c, tn_bd
        cp      '9' + 1
        jr      nc, tn_bd
tn_bok: ld      (de), a
        inc     de
        inc     hl
        djnz    tn_bl
        jr      tn_bd2
tn_bd:  ld      (exec_ptr), hl
tn_bd2: ld      a, 1
        ld      (tn_want), a
        ret
tn_str: call    eval_expr
        call    pop_str
        ld      de, tnamebuf
        ld      a, b
        or      c
        jr      z, tn_sd
tn_sl:  ld      a, (hl)
        ld      (de), a
        inc     hl
        inc     de
        dec     bc
        ld      a, b
        or      c
        jr      nz, tn_sl
tn_sd:  ld      a, 1
        ld      (tn_want), a
        ret
tn_done:
        ret
tn_want: db 0
tnamebuf: ds 13
tapebuf: ds 32

; ===============================================================
; Scheme gate (roadmap 61 gate, loaded lazily)
; ===============================================================
; scm_probe: locate .SCMCORE by media search (RAMDISK
; before FD, spec 8-18: RD0, then RD1, then FD0), with
; the Hu-BASIC FD form as the last fallback. A copy on
; the RAMDISK therefore loads with the language disk
; swapped out, and shadows the FD copy by design.
scm_probe:
        xor     a
        ld      (scm_avail), a
        ld      (scp_try), a
scp_lp:
        ld      a, (scp_try)
        ld      e, a
        ld      d, 0
        ld      hl, scp_drvs
        add     hl, de
        ld      a, (hl)
        ld      (fs_drv), a
        ld      (scm_drv), a
        call    fs_begin
        jr      c, scp_next
        ld      hl, scp_name
        call    parse_name
        jr      c, scp_ret
        call    find_entry_fold
        jr      nc, scp_found
scp_next:
        ld      a, (scp_try)
        inc     a
        ld      (scp_try), a
        cp      3
        jr      c, scp_lp
        jr      scp_hub
scp_found:
        ld      de, 10
        add     hl, de                  ; entry +10: start
        ld      e, (hl)                 ; record, +12: size
        inc     hl
        ld      d, (hl)
        inc     hl
        ld      (scm_start), de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      (scm_units), de         ; byte size
        ld      a, 1
        ld      (scm_avail), a
        ld      (scm_src), a
        ret
scp_hub:
        ld      hl, scp_name
        ld      de, fnamebuf
        ld      bc, 8
        ldir
        xor     a
        ld      (de), a
        call    hub_find
        jr      c, scp_ret
        ld      a, (hub_type)
        cp      001h
        jr      nz, scp_ret
        ld      a, (hub_group)
        ld      (scm_group), a
        ld      hl, (hub_size)
        ld      (scm_size2), hl
        ld      a, 1
        ld      (scm_avail), a
        ld      a, 2
        ld      (scm_src), a
scp_ret:
        ret
scp_name: db ".SCMCORE", 0
scp_drvs: db 1, 2, 0                   ; RD0, RD1, FD0
scp_try: db 0
scm_drv: db 0
scm_avail: db 0
scm_src: db 0
scm_start: dw 0
scm_units: dw 0
scm_group: db 0
scm_size2: dw 0
scm_state: db 0                 ; 0 unknown, 1 loaded,
                                ; 2 unavailable
scm_err: db 0
; scm_ensure: carry set if Scheme is unavailable.
scm_ensure:
        ld      a, (scm_state)
        or      a
        jr      z, sce_load
        dec     a
        ret     z                   ; loaded (carry clear)
        scf
        ret
sce_load:
        call    sce_pool                ; occupant judgement
        ld      (sce_dflag), a
        ld      a, (scm_avail)
        or      a
        jp      z, sce_fail
        ld      hl, (var_top)
        ld      de, 09001h
        or      a
        sbc     hl, de
        jp      nc, sce_fail        ; vars reach past 9000h
        ld      hl, (str_top)
        ld      de, 0c800h
        or      a
        sbc     hl, de
        jp      c, sce_fail         ; strings inside arenas
        ld      a, (scm_src)
        cp      2
        jr      z, sce_hub
        ; TOSD: ceil(size/256) records from (scm_start)
        ; to 9000h, capped at the SCMCORE seat end 0C800h (56 records;
        ; roadmap 185: the gate v7/v8 image outgrew the old
        ; 37-record cap and was silently truncated).
        ; (Roadmap 154: this was a fixed 36 records, which
        ; silently truncated the 87/105-era 9,319-byte image;
        ; the gate v3 image is smaller again, but the loader
        ; now follows the directory size like the others.)
        ld      hl, (scm_units)
        ld      a, h
        or      l
        jp      z, sce_fail             ; size 0: no core
        ld      a, l
        or      a
        jr      z, sce_rc
        inc     h
sce_rc: ld      a, h
        cp      57
        jr      c, sce_rk
        ld      a, 56
sce_rk: ld      (sce_recs), a
        ld      hl, (scm_start)
        ld      (ld_rec), hl
        ld      de, 09000h
        ld      (sce_dst), de
        ld      a, (sce_recs)
        ld      b, a
sce_tl: push    bc
        ld      de, (ld_rec)
        ld      hl, iobuf
        ld      a, (scm_drv)
        or      a
        jr      z, sce_fd
        ld      (fs_drv), a
        call    rd_pre                  ; unit from fs_drv
        call    C_RREAD
        call    rd_post
        jr      sce_got
sce_fd:
        xor     a
        call    C_DREAD
sce_got:
        ld      hl, (ld_rec)
        inc     hl
        ld      (ld_rec), hl
        ld      hl, iobuf
        ld      de, (sce_dst)
        ld      bc, 256
        ldir
        ld      (sce_dst), de
        pop     bc
        djnz    sce_tl
        jp      sce_verify
sce_hub:
        ld      hl, idxbuf_area
        ld      de, 14
        call    C_DREAD             ; FAT
        ld      a, (scm_group)
        ld      (ld_grp), a
        xor     a
        ld      (ld_sect), a
        call    hub_fat_setup
        ld      de, 09000h
        ld      (sce_dst), de
        ld      hl, (scm_size2)
        ld      a, h
        or      l
        jr      nz, sce_hl2
        ld      hl, 9216
sce_hl2:
        ld      (sce_left), hl
sce_hl: ld      hl, (sce_left)
        ld      a, h
        or      l
        jr      z, sce_verify
        ; read one record via the chain feeder logic
        ld      a, (ld_hleft)
        or      a
        jr      z, sce_verify
        push    hl
        ld      a, (ld_grp)
        ld      l, a
        ld      h, 0
        add     hl, hl
        add     hl, hl
        add     hl, hl
        add     hl, hl
        ld      a, (ld_sect)
        ld      e, a
        ld      d, 0
        add     hl, de
        ex      de, hl
        ld      hl, iobuf
        call    C_DREAD
        ld      hl, iobuf
        ld      de, (sce_dst)
        ld      bc, 256
        ldir
        ld      (sce_dst), de
        ld      a, (ld_sect)
        inc     a
        ld      (ld_sect), a
        ld      a, (ld_hleft)
        dec     a
        ld      (ld_hleft), a
        pop     hl
        ld      de, 256
        or      a
        sbc     hl, de
        ld      (sce_left), hl
        jr      c, sce_verify
        ld      a, (ld_sect)
        cp      16
        jr      nz, sce_hl
        xor     a
        ld      (ld_sect), a
        ld      a, (ld_last)
        or      a
        jr      nz, sce_verify
        ld      a, (ld_nextg)
        ld      (ld_grp), a
        call    hub_fat_setup
        jr      sce_hl
sce_verify:
        ld      hl, SCMBASE
        ld      a, (hl)
        cp      'S'
        jr      nz, sce_fail
        inc     hl
        ld      a, (hl)
        cp      'C'
        jr      nz, sce_fail
        inc     hl
        ld      a, (hl)
        cp      1
        jr      c, sce_fail         ; gate version >= 1
        ld      a, (sce_dflag)      ; pool header (105):
        or      a                   ; record destruction
        jr      z, sce_init
        ld      a, (0901dh)
        cp      1
        jr      nz, sce_init        ; legacy: no flag
        ld      a, 1
        ld      (0901ch), a
sce_init:
        call    SCMBASE + 4         ; gate_init
        jr      c, sce_fail
        ld      hl, 09000h
        ld      (var_limit), hl
        ld      hl, 0c800h
        ld      (heap_floor), hl
        ld      a, 1
        ld      (scm_state), a
        xor     a
        ld      (scm_err), a
        ret
sce_fail:
        ld      a, 2
        ld      (scm_state), a
        ld      a, 0fbh
        ld      (scm_err), a
        scf
        ret
sce_dst: dw 0
sce_recs: db 0
sce_left: dw 0
; sce_pool: A = 1 if overwriting the 09000h occupant
; would destroy a different recognised module/pool
; (9000H pool header, roadmap 105, spec 2.13).
sce_pool:
        ld      hl, 09000h
        ld      de, sce_tmem            ; self-ref (diff)
        call    sce_cmp4
        jr      z, sce_p1               ; main-memory pool
        ld      a, (0901dh)             ; pool header ver.
        cp      1
        jr      nz, sce_pleg
        ld      hl, 09018h              ; resident ID
        ld      b, 4                    ; printable?
sce_ppl:
        ld      a, (hl)
        cp      021h
        jr      c, sce_pleg
        cp      07fh
        jr      nc, sce_pleg
        inc     hl
        djnz    sce_ppl
        ld      hl, 09018h
        ld      de, sce_id              ; self-ref (diff)
        call    sce_cmp4
        jr      z, sce_p0               ; own module resident
        jr      sce_p1                  ; other pool module
sce_pleg:
        ld      a, (09000h)             ; own legacy magic?
        cp      'S'
        jr      nz, sce_poth
        ld      a, (09001h)
        cp      'C'
        jr      z, sce_p0
sce_poth:
        ld      a, (09000h)             ; legacy "SC"?
        cp      'S'
        jr      nz, sce_pcf
        ld      a, (09001h)
        cp      'C'
        jr      z, sce_p1
sce_pcf:
        ld      a, (09000h)             ; legacy "CF"?
        cp      'C'
        jr      nz, sce_p0
        ld      a, (09001h)
        cp      'F'
        jr      nz, sce_p0
sce_p1:
        ld      a, 1
        ret
sce_p0:
        xor     a
        ret
sce_cmp4:
        ld      b, 4
sce_pc4:
        ld      a, (de)
        cp      (hl)
        ret     nz
        inc     hl
        inc     de
        djnz    sce_pc4
        ret
sce_tmem:
        db      "TMEM"
sce_id:
        db      "SCMC"
sce_dflag:
        db      0
; fn_seval: SEVAL(string) -> int
fn_seval:
        ld      a, '('
        call    expect
        call    eval_expr
        ld      a, ')'
        call    expect
        call    pop_str
        call    scm_str_copy
        call    scm_ensure
        jr      c, fse_zero
        ld      hl, scmbuf
        call    SCMBASE + 7         ; gate_eval
        jr      c, fse_err
        push    hl
        ld      a, (SCMBASE + 3)
        ld      (scm_err), a
        pop     hl
        jp      push_int
fse_err:
        ld      a, (SCMBASE + 3)
        ld      (scm_err), a
fse_zero:
        ld      hl, 0
        jp      push_int
; fn_scall: SCALL(name, args...) -> int
fn_scall:
        ld      a, '('
        call    expect
        call    eval_expr           ; name string
        call    pop_str
        call    scm_str_copy
        xor     a
        ld      (scm_argc), a
        ld      (scm_range), a
fsc_l:  call    peekok
        cp      ')'
        jr      z, fsc_go
        ld      a, ','
        call    expect
        call    eval_expr
        call    pop_num
        call    fp_trunc2
        call    fp_to_i16
        jr      c, fsc_rng
        ld      (fsc_v), hl
        ld      de, 16384
        add     hl, de
        bit     7, h
        jr      nz, fsc_rng
        ld      hl, (fsc_v)
        jr      fsc_store
fsc_rng:
        ld      a, 1
        ld      (scm_range), a
        ld      hl, 0
        ld      (fsc_v), hl
fsc_store:
        ld      a, (scm_argc)
        cp      8
        jr      nc, fsc_l
        ld      l, a
        ld      h, 0
        add     hl, hl
        ld      de, scm_args
        add     hl, de
        ld      de, (fsc_v)
        ld      (hl), e
        inc     hl
        ld      (hl), d
        ld      a, (scm_argc)
        inc     a
        ld      (scm_argc), a
        jr      fsc_l
fsc_go: call    nxtok               ; ')'
        ld      a, (scm_range)
        or      a
        jr      nz, fsc_rerr
        ; build reversed argv
        ld      a, (scm_argc)
        or      a
        jr      z, fsc_call
        ld      b, a
        ld      hl, scm_args
        ld      de, scm_argv
fsc_rv2:
        ; two-pointer reverse copy
        ld      a, (scm_argc)
        ld      l, a
        ld      h, 0
        add     hl, hl
        ld      de, scm_args
        add     hl, de              ; HL = args end
        ld      de, scm_argv
        ld      a, (scm_argc)
        ld      b, a
fsc_rl: dec     hl
        dec     hl
        ld      a, (hl)
        ld      (de), a
        inc     de
        inc     hl
        ld      a, (hl)
        ld      (de), a
        inc     de
        dec     hl
        djnz    fsc_rl
fsc_call:
        call    scm_ensure
        jp      c, fse_zero
        ld      hl, scmbuf
        ld      de, scm_argv
        ld      a, (scm_argc)
        ld      c, a
        ld      b, 0
        call    SCMBASE + 10        ; gate_call
        jp      c, fse_err
        push    hl
        ld      a, (SCMBASE + 3)
        ld      (scm_err), a
        pop     hl
        jp      push_int
fsc_rerr:
        ld      a, 0fch
        ld      (scm_err), a
        ld      hl, 0
        jp      push_int
fsc_v:  dw 0
scm_argc: db 0
scm_range: db 0
scm_args: ds 16
scm_argv: ds 16
; fn_sevals: SEVAL$(string) -> string (unified ABI,
; gate v7; B21).  Any Scheme datum comes back as a
; write-form S-expression string (copied to the string
; heap, so it survives the next gate call).  Errors, a
; missing core and a gate older than v7 return ""
; with SCMERR set (251 for the last two); a result
; over 255 bytes (the string limit) is "" / 254.
fn_sevals:
        ld      a, '('
        call    expect
        call    eval_expr
        ld      a, ')'
        call    expect
        call    pop_str
        call    scm_str_copy
        call    scm_ensure
        jp      c, fss_empty            ; SCMERR = 251
        ld      a, (SCMBASE + 2)
        cp      7
        jp      c, fss_old
        ld      hl, scmbuf
        call    SCMBASE + 71            ; gate_eval_sexpr
        jp      c, fss_err
        jp      fss_result
; fn_scalls: SCALL$(name, datum$...) -> string.  Each
; datum string is read by the gate as one datum
; ("42" a number, "\"hi\"" a string, "(1 2)" a list).
; At most 8 datum arguments (more is SCMERR 3,
; E_ARITY); their total length plus NULs must fit
; the 256-byte iobuf staging (more is SCMERR 254).
; Result and errors as SEVAL$.
fn_scalls:
        ld      a, '('
        call    expect
        call    eval_expr               ; name string
        call    pop_str
        call    scm_str_copy
        xor     a
        ld      (scm_argc), a
        ld      (scm_range), a          ; staging overflow
        ld      hl, iobuf
        ld      (scm_argp), hl
fss_l:  call    peekok
        cp      ')'
        jr      z, fss_go
        ld      a, ','
        call    expect
        call    eval_expr
        call    pop_str                 ; HL = ptr, BC = len
        ld      a, (scm_argc)
        cp      8
        jr      nc, fss_cnt             ; evaluate, don't store
        ; fit check: argp + len + 1 <= iobuf + 256
        push    hl
        push    bc
        ld      hl, (scm_argp)
        add     hl, bc
        inc     hl
        ld      de, iobuf + 256
        or      a
        sbc     hl, de
        pop     bc
        pop     hl
        jr      c, fss_fit
        jr      z, fss_fit
        ld      a, 1
        ld      (scm_range), a
        jr      fss_cnt
fss_fit:
        ld      de, (scm_argp)
        ld      a, (scm_argc)
        add     a, a
        push    hl
        push    bc
        ld      l, a
        ld      h, 0
        push    de
        ld      de, scm_argv
        add     hl, de
        pop     de
        ld      (hl), e
        inc     hl
        ld      (hl), d                 ; argv[argc] = argp
        pop     bc
        pop     hl
        ld      a, b
        or      c
        jr      z, fss_nul
        ldir                            ; DE = argp + len
fss_nul:
        xor     a
        ld      (de), a
        inc     de
        ld      (scm_argp), de
fss_cnt:
        ld      a, (scm_argc)
        inc     a
        ld      (scm_argc), a
        jr      fss_l
fss_go: call    nxtok                   ; ')'
        ld      a, (scm_argc)
        cp      9
        jr      c, fss_arity_ok
        ld      a, 3                    ; E_ARITY
        ld      (scm_err), a
        jr      fss_empty
fss_arity_ok:
        ld      a, (scm_range)
        or      a
        jr      z, fss_call
        ld      a, 0feh                 ; 254: staging full
        ld      (scm_err), a
        jr      fss_empty
fss_call:
        call    scm_ensure
        jr      c, fss_empty
        ld      a, (SCMBASE + 2)
        cp      7
        jr      c, fss_old
        ld      hl, scmbuf
        ld      de, scm_argv
        ld      a, (scm_argc)
        ld      c, a
        ld      b, 0
        call    SCMBASE + 74            ; gate_call_argv
        jr      c, fss_err
fss_result:
        ld      a, (SCMBASE + 3)
        ld      (scm_err), a
        ld      bc, (SCMBASE + 20)      ; descriptor length
        ld      a, b
        or      a
        jr      z, fss_copy
        ld      a, 0feh                 ; 254: over 255 bytes
        ld      (scm_err), a
        jr      fss_empty
fss_copy:
        ld      hl, (SCMBASE + 18)      ; descriptor address
        jp      heap_copy_push
fss_old:
        ld      a, 0fbh                 ; 251: gate too old
        ld      (scm_err), a
        jr      fss_empty
fss_err:
        ld      a, (SCMBASE + 3)
        ld      (scm_err), a
fss_empty:
        ld      hl, scmbuf
        ld      bc, 0
        jp      heap_copy_push
scm_argp: dw 0
; scm_str_copy: HL = ptr, BC = len -> scmbuf (NUL-term)
scm_str_copy:
        ld      de, scmbuf
        ld      a, b
        or      c
        jr      z, ssc_2
ssc_l:  ld      a, (hl)
        ld      (de), a
        inc     hl
        inc     de
        dec     bc
        ld      a, b
        or      c
        jr      nz, ssc_l
ssc_2:  xor     a
        ld      (de), a
        ret
; scmbuf shares inbuf (the INPUT line buffer, dead
; while an expression evaluates): the 256 bytes used
; to sit in the binary, where every byte shrinks the
; program area below the SCMCORE seat at 09000h
; (B21: SEVAL$/SCALL$ growth is funded from here).
scmbuf equ inbuf
