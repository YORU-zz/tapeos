; tscm-ovl-init.inc - overlay staging (module 8).
; Loaded from disk by the resident bootstrap, then
; stages the whole .TSCMOVL file into the backing
; segment: EMM pool extent, else GRAM, else disk
; reload (mode 3, no staging).
ovl_stage_all:
        call    ovl_stage_emm
        ret     nc
        call    ovl_stage_gram
        ret     nc
        ld      a, 3
        ld      (ovl_mode), a
        ret

; ovl_stage_file: copy the whole .TSCMOVL file sector
; by sector; each sector lands in tscm_loadbuf and
; (ovl_sector_cb) is called with de = file offset.
; Carry = IO failure.
ovl_stage_file:
        ld      hl, 0
        ld      (ovl_off), hl
        ld      hl, (ovl_fsize)
        ld      de, 255
        add     hl, de
        ld      a, h
        ld      (ovl_secno), a          ; sector count
ovl_sf_l:
        ld      a, (ovl_secno)
        or      a
        ret     z
        dec     a
        ld      (ovl_secno), a
        ld      hl, (ovl_off)
        ld      a, h
        ld      e, a
        ld      d, 0
        ld      hl, (ovl_start)
        add     hl, de
        ex      de, hl
        ld      hl, tscm_loadbuf
        ld      a, (ovl_drv)
        or      a
        jr      nz, ovl_sf_rd
        call    C_DREAD
        jr      ovl_sf_chk
ovl_sf_rd:
        call    C_RREAD
ovl_sf_chk:
        ret     c
        ld      hl, (ovl_sector_cb)
        ld      de, (ovl_off)
        call    ovl_jump
        ld      hl, (ovl_off)
        ld      de, 256
        add     hl, de
        ld      (ovl_off), hl
        jr      ovl_sf_l

ovl_stage_emm:
        call    emm_present
        ret     c
        call    C_EPADR
        ret     c
        ld      (cfio_eptab), hl
        ld      hl, ovl_key
        ld      a, 4
        call    ep_call
        ret     c
        ld      (ovl_slot), a
        inc     a
        ld      hl, 5                   ; pages (20 KB; .TSCMOVL outgrew 16 KB with the mod module)
        ld      c, 0
        push    af
        ld      a, 6
        ld      (cfio_svc), a
        pop     af
        call    ep_call_a
        jp      c, ovl_emm_uend
        ld      (ovl_head), hl
        ; base = head*4096 + 16
        ld      a, h
        add     a, a
        add     a, a
        add     a, a
        add     a, a
        ld      b, a
        ld      a, l
        rrca
        rrca
        rrca
        rrca
        and     00fh
        or      b
        ld      (ovl_base + 2), a
        ld      a, l
        add     a, a
        add     a, a
        add     a, a
        add     a, a
        ld      h, a
        ld      l, 16
        ld      (ovl_base), hl
        ld      hl, ovl_cb_emm
        ld      (ovl_sector_cb), hl
        call    ovl_stage_file
        jr      c, ovl_emm_free
        ld      a, 1
        ld      (ovl_mode), a
        or      a
        ret
ovl_cb_emm:
        ld      hl, (cfio_base)
        ld      (ovl_svbase), hl
        ld      a, (cfio_base + 2)
        ld      (ovl_svbase + 2), a
        ld      hl, (ovl_base)
        ld      (cfio_base), hl
        ld      a, (ovl_base + 2)
        ld      (cfio_base + 2), a
        ld      hl, tscm_loadbuf
        ld      bc, 256
        call    emm_write               ; de = offset
        ld      hl, (ovl_svbase)
        ld      (cfio_base), hl
        ld      a, (ovl_svbase + 2)
        ld      (cfio_base + 2), a
        ret
ovl_emm_free:
        xor     a
        ld      hl, (ovl_head)
        push    af
        ld      a, 7
        ld      (cfio_svc), a
        pop     af
        call    ep_call_a
ovl_emm_uend:
        ld      a, (ovl_slot)
        push    af
        ld      a, 5
        ld      (cfio_svc), a
        pop     af
        call    ep_call_a
        scf
        ret

; ovl_load_gramsv: GRAMSV from the current drive to
; CONS_BASE; hl = service table.  Carry = failure.
ovl_load_gramsv:
        ld      hl, ovl_gname
        call    parse_name
        ret     c
        call    file_begin
        ret     c
        ld      hl, 09000h
        ld      (tscm_fdest), hl
        ld      hl, 02b00h
        ld      (tscm_fcap), hl
        call    find_entry
        ret     c
        call    file_read_data
        ret     c
        ld      hl, (09000h)
        ld      a, l
        cp      'G'
        jr      nz, ovl_lg_bad
        ld      a, h
        cp      'R'
        jr      nz, ovl_lg_bad
        call    09004h
        ld      (ovl_gtab), hl
        or      a
        ret
ovl_lg_bad:
        scf
        ret

; ovl_gcall: a = service index in (ovl_gidx); A/E in.
ovl_gcall:
        push    af
        push    de
        ld      hl, (ovl_gtab)
        ld      a, (ovl_gidx)
        add     a, a
        ld      c, a
        ld      b, 0
        add     hl, bc
        inc     hl
        inc     hl
        ld      c, (hl)
        inc     hl
        ld      b, (hl)
        ld      h, b
        ld      l, c
        pop     de
        pop     af
        jp      (hl)

ovl_stage_gram:
        call    ovl_load_gramsv
        ret     c
        ld      a, 2                    ; acquire
        ld      (ovl_gidx), a
        ld      a, 'S'
        call    ovl_gcall
        ret     c
        ld      a, 3                    ; init hide+clear
        ld      (ovl_gidx), a
        ld      a, 'S'
        ld      e, 1
        call    ovl_gcall
        jr      c, ovl_gram_rel
        ; storage bank: non-display when switchable
        ld      bc, 01fd0h
        in      a, (c)
        cp      0ffh
        jr      z, ovl_g_bank0
        and     008h                   ; display bank
        jr      z, ovl_g_bank1
ovl_g_bank0:
        xor     a
        ld      (ovl_gbank), a
        jr      ovl_g_stage
ovl_g_bank1:
        ld      a, 1
        ld      (ovl_gbank), a
ovl_g_stage:
        ld      hl, ovl_cb_gram
        ld      (ovl_sector_cb), hl
        call    ovl_stage_file
        jr      c, ovl_gram_rel
        ld      a, 2
        ld      (ovl_mode), a
        or      a
        ret
ovl_cb_gram:
        ld      hl, tscm_loadbuf
        ld      bc, 256
        jp      ovl_gram_write          ; de = offset
ovl_gram_rel:
        call    ovl_load_gramsv
        jr      c, ovl_gram_bad
        ld      a, 4                    ; release
        ld      (ovl_gidx), a
        ld      a, 'S'
        call    ovl_gcall
ovl_gram_bad:
        scf
        ret

