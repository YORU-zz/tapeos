; tscm-ovl-res.inc - resident overlay manager.
; Cold code lives in .TSCMOVL segment-backed modules
; (tools/mktscmovl), loaded one at a time into the
; 0xEFA0 seat.  Backing stages, in order: EMM pool
; extent, GRAM (owner 'S' through GRAMSV), disk reload
; from the .TSCMOVL file itself.  The cons arena thus
; starts below 0x9000 again and SHBODY fits.
OVL_SEAT        equ     0efa0h
GRAMST          equ     0e6f0h
TRAMP           equ     0e640h
TD_BASE         equ     122
TD_BASE2        equ     124
TD_LOAD         equ     125
TD_PSIZE        equ     127
TD_HOSTSP       equ     129
TD_SAVEDSP      equ     131
TD_CONT         equ     133
TD_IOFLAG       equ     135
TD_OUTLEN       equ     136
TD_OVF          equ     138
IOSEAT          equ     0ce00h
io_in_val       equ     auto_head
io_out_val      equ     auto_base
io_app          equ     auto_slot
io_flags        equ     auto_state
io_inlen        equ     auto_off
io_outlen       equ     auto_rem
io_status       equ     auto_print
io_drv          equ     auto_depth
io_argn         equ     auto_left
io_orig_co      equ     auto_have
io_orig_ki      equ     auto_take
io_rec          equ     sh_src
io_sec          equ     sh_len
io_off          equ     sh_i
io_dir          equ     sh_code
cfio_key:       db      "TSCM"
cfio_fname:     db      ".CFIO", 0
exec_key:       db      "TSHX"
ovl_key:        db      "TSCO"
ovl_fname:      db      ".TSCMOVL", 0
ovl_gname:      db      "GRAMSV", 0

; ovl_call: a = module id, hl = entry offset.
; Entered by jp from a stub; the stack top is the
; original return address.  All registers and flags
; are preserved across module loads; the caller's
; module is restored after the callee returns.
ovl_call:
        ; stub form: call ovl_call / db module, entry.  Argument
        ; registers (af/hl/de/bc/ix/iy) are preserved
        ; across the module load; the caller's module
        ; is restored after the callee returns.
        ld      (ovl_ret_hl), hl
        ld      (ovl_ret_de), de
        ld      (ovl_ret_bc), bc
        push    af
        pop     hl
        ld      (ovl_ret_af), hl
        push    ix
        pop     hl
        ld      (ovl_ret_ix), hl
        push    iy
        pop     hl
        ld      (ovl_ret_iy), hl
        pop     hl                      ; stub return
        ld      a, (hl)                 ; module id
        ld      (ovl_want), a
        inc     hl
        ld      a, (hl)                 ; entry index
        ld      l, a
        ld      h, 0
        add     hl, hl
        ld      e, a
        ld      d, 0
        add     hl, de
        ld      de, 3
        add     hl, de
        ld      (ovl_entry), hl
        ld      a, (ovl_mode)
        or      a
        jp      z, throw_tape
        ld      a, (ovl_cur)
        ld      (ovl_caller), a
        ld      a, (ovl_want)
        call    ovl_ensure
        ; stack: caller id, ovl_post, original return;
        ; jump to the seat entry with registers restored
        ld      a, (ovl_caller)
        ld      l, a
        ld      h, 0
        push    hl                      ; caller id
        ld      hl, ovl_post
        push    hl
        ld      hl, (ovl_entry)
        ld      de, OVL_SEAT
        add     hl, de
        push    hl                      ; entry address
        ld      hl, (ovl_ret_iy)
        push    hl
        pop     iy
        ld      hl, (ovl_ret_ix)
        push    hl
        pop     ix
        ld      bc, (ovl_ret_bc)
        ld      de, (ovl_ret_de)
        ld      hl, (ovl_ret_af)
        push    hl
        pop     af
        ld      hl, (ovl_ret_hl)
        ret
ovl_post:
        ld      (ovl_ret_hl), hl
        ld      (ovl_ret_de), de
        ld      (ovl_ret_bc), bc
        push    af
        pop     hl
        ld      (ovl_ret_af), hl
        push    ix
        pop     hl
        ld      (ovl_ret_ix), hl
        push    iy
        pop     hl
        ld      (ovl_ret_iy), hl
        pop     hl                      ; caller module id
        ld      a, l
        or      a
        jr      z, ovl_ret_res
        call    ovl_ensure
        jr      ovl_ret_done
ovl_ret_res:
        xor     a
        ld      (ovl_cur), a
ovl_ret_done:
        ld      hl, (ovl_ret_iy)
        push    hl
        pop     iy
        ld      hl, (ovl_ret_ix)
        push    hl
        pop     ix
        ld      bc, (ovl_ret_bc)
        ld      de, (ovl_ret_de)
        ld      hl, (ovl_ret_af)
        push    hl
        pop     af
        ld      hl, (ovl_ret_hl)
        ret
ovl_jump:
        jp      (hl)

; svc_wrap: call svc_wrap / db service-number.
; Kernel services may load FSMVEN into the overlay
; seat, evicting the calling module; run the service
; from resident code and reload the caller's module
; before returning to it.  Registers and carry are
; preserved across the reload.
svc_wrap:
        ld      (ovl_ret_hl), hl
        ld      (ovl_ret_de), de
        ld      (ovl_ret_bc), bc
        push    af
        pop     hl
        ld      (ovl_ret_af), hl
        push    ix
        pop     hl
        ld      (ovl_ret_ix), hl
        push    iy
        pop     hl
        ld      (ovl_ret_iy), hl
        pop     hl                      ; stub return
        ld      a, (hl)
        ld      (svc_byte), a
        inc     hl
        push    hl                      ; return past the db
        ld      hl, (ovl_ret_iy)
        push    hl
        pop     iy
        ld      hl, (ovl_ret_ix)
        push    hl
        pop     ix
        ld      bc, (ovl_ret_bc)
        ld      de, (ovl_ret_de)
        ld      hl, (ovl_ret_af)
        push    hl
        pop     af
        ld      hl, (ovl_ret_hl)
        call    svc_do
        ld      (ovl_ret_hl), hl
        ld      (ovl_ret_de), de
        ld      (ovl_ret_bc), bc
        push    af
        pop     hl
        ld      (ovl_ret_af), hl
        push    ix
        pop     hl
        ld      (ovl_ret_ix), hl
        push    iy
        pop     hl
        ld      (ovl_ret_iy), hl
        ld      a, (ovl_cur)
        or      a
        jr      z, svc_done
        call    ovl_ensure
svc_done:
        ld      hl, (ovl_ret_iy)
        push    hl
        pop     iy
        ld      hl, (ovl_ret_ix)
        push    hl
        pop     ix
        ld      bc, (ovl_ret_bc)
        ld      de, (ovl_ret_de)
        ld      hl, (ovl_ret_af)
        push    hl
        pop     af
        ld      hl, (ovl_ret_hl)
        ret
svc_do:
        rst     008h
svc_byte:
        db      0
        ret

; ovl_ensure: a = module id -> seat holds it, ovl_cur
; = a.  Signature-checked: an evicted seat (FSMVEN /
; child program / debugger) is reloaded.  Destroys
; af/bc/de/hl.
ovl_ensure:
        ld      (ovl_want), a
        ld      hl, OVL_SEAT
        ld      a, (hl)
        cp      'T'
        jr      nz, ovl_load
        inc     hl
        ld      a, (hl)
        cp      'O'
        jr      nz, ovl_load
        inc     hl
        ld      a, (ovl_want)
        cp      (hl)
        jr      nz, ovl_load
        ld      (ovl_cur), a
        ret

; ovl_load: load module (ovl_want) into the seat from
; the backing stage.
ovl_load:
        ld      a, (ovl_want)
        dec     a
        add     a, a
        add     a, a
        ld      e, a
        ld      d, 0
        ld      hl, ovl_table
        add     hl, de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      (ovl_off), de           ; file offset
        inc     hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      (ovl_size), de
        ld      a, (ovl_mode)
        cp      1
        jp      z, ovl_load_emm
        cp      2
        jp      z, ovl_load_gram
        ; disk: module offsets are sector aligned
        ; (the packer pads), so sectors read straight
        ; into the seat.
        ld      hl, (ovl_off)
        ld      a, h
        ld      (ovl_secno), a
        ld      hl, (ovl_size)
        ld      de, 255
        add     hl, de
        ld      a, h
        ld      (ovl_rem), a            ; sector count
        ld      hl, OVL_SEAT
        ld      (ovl_dst), hl
ovl_ld_sec:
        ld      a, (ovl_rem)
        or      a
        jp      z, ovl_loaded
        dec     a
        ld      (ovl_rem), a
        ld      a, (ovl_secno)
        inc     a
        ld      (ovl_secno), a
        dec     a
        ld      e, a
        ld      d, 0
        ld      hl, (ovl_start)
        add     hl, de
        ex      de, hl
        ld      hl, (ovl_dst)
        ld      a, (ovl_drv)
        or      a
        jr      nz, ovl_ld_rd
        call    C_DREAD
        jr      ovl_ld_chk
ovl_ld_rd:
        call    C_RREAD
ovl_ld_chk:
        jp      c, throw_tape
        ld      hl, (ovl_dst)
        ld      de, 256
        add     hl, de
        ld      (ovl_dst), hl
        jr      ovl_ld_sec
ovl_load_emm:
        ld      hl, (cfio_base)
        ld      (ovl_svbase), hl
        ld      a, (cfio_base + 2)
        ld      (ovl_svbase + 2), a
        ld      hl, (ovl_base)
        ld      (cfio_base), hl
        ld      a, (ovl_base + 2)
        ld      (cfio_base + 2), a
        ld      hl, OVL_SEAT
        ld      de, (ovl_off)
        ld      bc, (ovl_size)
        call    emm_read
        ld      hl, (ovl_svbase)
        ld      (cfio_base), hl
        ld      a, (ovl_svbase + 2)
        ld      (cfio_base + 2), a
        jr      ovl_loaded
ovl_load_gram:
        ld      hl, OVL_SEAT
        ld      (ovl_dst), hl
        ld      de, (ovl_off)
        ld      bc, (ovl_size)
        call    ovl_gram_read
ovl_loaded:
        ld      a, (ovl_want)
        ld      (ovl_cur), a
        ret

; ovl_gram_xfer: hl = main ptr, de = GRAM offset,
; bc = count, (ovl_gdir) 0 = main->GRAM, 1 = GRAM->main.
; Linear offset -> port (j<<11)+cell, j = 8+(off>>11).
ovl_gram_write:
        xor     a
        ld      (ovl_gdir), a
        jr      ovl_gram_xfer
ovl_gram_read:
        ld      a, 1
        ld      (ovl_gdir), a
        ld      hl, (ovl_dst)
ovl_gram_xfer:
        ld      (ovl_gptr), hl
        ld      (ovl_goff), de
        ld      (ovl_gcnt), bc
        ; select access bank, saving screen-mode byte
        ld      bc, 01fd0h
        in      a, (c)
        ld      (ovl_scrn), a
        cp      0ffh
        jr      z, ovl_g_loop
        ld      a, (ovl_gbank)
        or      a
        jr      z, ovl_g_b0
        in      a, (c)
        or      010h
        out     (c), a
        jr      ovl_g_loop
ovl_g_b0:
        in      a, (c)
        and     0efh
        out     (c), a
ovl_g_loop:
        ld      hl, (ovl_gcnt)
        ld      a, h
        or      l
        jr      z, ovl_g_done
        ; port bc = 0x4000 + offset (j=8 base) while
        ; offset < 0xC000: port = (8<<11)+off = 4000h+off
        ld      hl, (ovl_goff)
        ld      de, 04000h
        add     hl, de
        ld      b, h
        ld      c, l
        ld      hl, (ovl_gptr)
        ld      a, (ovl_gdir)
        or      a
        jr      nz, ovl_g_rd
        ld      a, (hl)
        out     (c), a
        jr      ovl_g_next
ovl_g_rd:
        in      a, (c)
        ld      (hl), a
ovl_g_next:
        inc     hl
        ld      (ovl_gptr), hl
        ld      hl, (ovl_goff)
        inc     hl
        ld      (ovl_goff), hl
        ld      hl, (ovl_gcnt)
        dec     hl
        ld      (ovl_gcnt), hl
        jr      ovl_g_loop
ovl_g_done:
        ld      a, (ovl_scrn)
        cp      0ffh
        ret     z
        ld      bc, 01fd0h
        out     (c), a
        ret

; fsm_pb0_res: resident form of fsm_pb0 (the module
; stub cannot run before ovl_init stages a backing).
fsm_pb0_res:
        ld      hl, FSMPB
        ld      b, 64
        xor     a
fpr_z:
        ld      (hl), a
        inc     hl
        djnz    fpr_z
        ld      a, (CUR_DRV)
        ld      (FSMPB), a
        ret

; find_root_res: NAMEBUF name, file_begin done ->
; (exec_start)/(exec_size) and (tscm_fstart)/
; (tscm_filelen) set, carry = absent.  Resident
; bootstrap form: on a ver.1 volume the old
; directory cannot supply the file, so FIND goes
; through the FSMOD service (RST 08H 53h) exactly
; like autoload_v1; the extent is contiguous, so
; the direct sector reads afterwards are shared.
find_root_res:
        call    fs_is_ver1
        jr      c, frr_v1
        call    find_entry
        ret     c
        ld      de, 10
        add     hl, de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      (exec_start), de
        inc     hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      (exec_size), de
        jr      frr_set
frr_v1:
        call    fsm_pb0_res
        ld      hl, NAMEBUF
        ld      de, FSMPB + 2
        ld      bc, 10
        ldir
        ld      hl, FSMPB + 12
        ld      b, 6
        ld      a, 32
frr_pad:
        ld      (hl), a
        inc     hl
        djnz    frr_pad
        call    svc_wrap               ; FIND may evict the
        db      053h                    ; calling overlay module
        ret     c                      ; (file_find's callers)
        ld      hl, (FSMPB + 28)        ; size high half
        ld      a, h
        or      l
        jr      nz, frr_big
        ld      hl, (FSMPB + 22)
        ld      (exec_start), hl
        ld      hl, (FSMPB + 26)
        ld      (exec_size), hl
frr_set:
        ld      hl, (exec_start)
        ld      (tscm_fstart), hl
        ld      hl, (exec_size)
        ld      (tscm_filelen), hl
        or      a
        ret
frr_big:
        scf
        ret

; ovl_init: locate .TSCMOVL on the current drive and
; stage it (EMM extent, else GRAM, else disk reload).
; Any failure leaves ovl_mode = 0; overlay entries
; then throw E_TAPE honestly.  Runs before cfio_init
; and scheme_init (the 0x9000 staging area is arena
; space, not yet live).
ovl_init:
        xor     a
        ld      (ovl_mode), a
        ld      (ovl_cur), a
        ld      hl, ovl_fname
        call    parse_name
        ret     c
        call    file_begin
        ret     c
        call    find_root_res
        ret     c
        ld      hl, (exec_start)
        ld      (ovl_start), hl
        ld      hl, (exec_size)
        ld      (ovl_fsize), hl
        ld      a, (fs_drv)
        ld      (ovl_drv), a
        ; header sector
        ld      de, (ovl_start)
        ld      hl, tscm_loadbuf
        ld      a, (ovl_drv)
        or      a
        jr      nz, ovl_i_rd
        call    C_DREAD
        jr      ovl_i_chk
ovl_i_rd:
        call    C_RREAD
ovl_i_chk:
        ret     c
        ld      hl, tscm_loadbuf
        ld      a, (hl)
        cp      'T'
        ret     nz
        inc     hl
        ld      a, (hl)
        cp      'O'
        ret     nz
        inc     hl
        ld      a, (hl)
        cp      'V'
        ret     nz
        inc     hl
        ld      a, (hl)
        cp      'L'
        ret     nz
        ld      hl, tscm_loadbuf + 8
        ld      de, ovl_table
        ld      bc, 52   ; 13 modules x 4
        ldir
        ; bootstrap: load the init module (8) from disk
        ; and let it stage the backing (EMM/GRAM/disk).
        ; Keeping the staging code in a module frees
        ; resident room for the cons arena.
        ; Prewarm EPADR while the seat is still free:
        ; with FS2MOD resident, EPOOL is evicted, and
        ; an EPADR reload from inside module 8 (which
        ; runs in the FSMVEN seat) would make the
        ; nucleus reload .FSMVEN over the running
        ; module.  Resident here, the reload is safe;
        ; module 8 then finds EPOOL already resident.
        call    C_EPADR
        ld      a, 3
        ld      (ovl_mode), a
        ld      a, 8
        call    ovl_ensure
        call    OVL_SEAT + 3            ; ovl_stage_all
        xor     a
        ld      (ovl_cur), a
        ret

; ovl_fini: release the backing stage on exit.
ovl_fini:
        ld      a, (ovl_mode)
        cp      1
        jr      z, ovl_fini_emm
        cp      2
        jr      z, ovl_fini_gram
        ret
ovl_fini_emm:
        xor     a
        ld      (ovl_mode), a
        ld      hl, (ovl_head)
        push    af
        ld      a, 7
        ld      (cfio_svc), a
        pop     af
        call    ep_call_a
        ld      a, (ovl_slot)
        push    af
        ld      a, 5
        ld      (cfio_svc), a
        pop     af
        jp      ep_call_a
ovl_fini_gram:
        call    ovl_gram_rel            ; init module stub
        xor     a
        ld      (ovl_mode), a
        ret     nc
        jr      ovl_fg_cells
ovl_fg_cells:
        ; GRAMSV gone: clear our ownership cells and
        ; hide the plane directly (the fd_x1 form).
        ld      a, (GRAMST)
        cp      'S'
        ret     nz
        xor     a
        ld      (GRAMST), a
        ld      (GRAMST + 1), a
        ld      (GRAMST + 2), a
        rst     008h
        db      060h                    ; DISP_GRAM hide
        ret

; exec launch glue (resident: the trampoline returns
; here, and the child may have evicted the seat).
pep_cont:
        jp      fix_from_int
exec_launch:
        ld      (TRAMP + TD_SAVEDSP), sp
        jp      TRAMP
exec_back:
        inc     sp
        inc     sp
        ld      a, (io_flags)
        or      a
        jr      z, ovl_eb_go
        ld      hl, (io_orig_co)
        ld      (C_CONOUT + 1), hl
        ld      hl, (io_orig_ki)
        ld      (C_KEYIN + 1), hl
        ld      hl, (TRAMP + TD_OUTLEN)
        ld      (io_outlen), hl
        ld      a, (TRAMP + TD_OVF)
        or      a
        jr      z, ovl_eb_go
        ld      a, 1
        ld      (io_status), a
ovl_eb_go:
        jp      eb_noio                 ; overlay stub

; ovl_plant_tramp: copy the trampoline template
; (exec-b module) to TRAMP.  The stub call restores
; the caller's module (exec-a) on return.
ovl_plant_tramp:
        jp      plant_tramp

        include "../build/tscm-ovl-stubs.inc"

ovl_mode:       db      0
ovl_cur:        db      0
ovl_want:       db      0
ovl_caller:     db      0
ovl_entry:      ds      2
ovl_ret_hl:     ds      2
ovl_ret_de:     ds      2
ovl_ret_bc:     ds      2
ovl_ret_af:     ds      2
ovl_ret_ix:     ds      2
ovl_ret_iy:     ds      2
ovl_table:      ds      52
ovl_start:      ds      2
ovl_fsize:      ds      2
ovl_drv:        db      0
ovl_off:        ds      2
ovl_size:       ds      2
ovl_dst:        ds      2
ovl_rem:        ds      2
ovl_slice:      db      0
ovl_secno:      db      0
ovl_take:       db      0
ovl_slot:       db      0
ovl_head:       ds      2
ovl_base:       ds      3
ovl_svbase:     ds      3
ovl_sector_cb:  ds      2
ovl_gtab:       ds      2
ovl_gidx:       db      0
ovl_gbank:      db      0
ovl_gdir:       db      0
ovl_gptr:       ds      2
ovl_goff:       ds      2
ovl_gcnt:       ds      2
ovl_scrn:       db      0
; .SHBODY snapshot cache state (misc snap_main):
; snap_mode 0 = probe/restore, 1 = save + enter shell.
; snap_hash is the body hash from the probe; it must
; survive the evaluation (exec_start/exec_size do not),
; so it lives here.  Everything else is recomputed in
; the save call.
snap_mode:      db      0
snap_hash:      ds      2
