; frontload.inc - front-image loader, eviction and restore (roadmap 163-S2).
; (Nucleus side, X1 master only.) The CLI front is a separate
; TOSD file "SHELL" (recorded load address 04000h); the nucleus
; loads it at boot, keeps an eviction copy for restores, and
; falls back to a minimal monitor when the front is absent or
; broken. Included right after boot_x1.inc by tapeos.z80, so
; the boot code falls through into kern_boot_front.
;
; Eviction design (corrected during implementation: the
; front image is already overwritten by the time a program
; is launched, so a launch-time copy would save program
; bytes, not the front):
; - Boot: after loading the front, the nucleus writes a
;   golden copy to EMM block 01C0h (address 01C000h, the
;   unallocated region past the SCED buffers). The copy is
;   verified by reading back the image header.
; - Launch (svc_exec_addr / stub G): if the in-memory front
;   image is still intact (registered: the two JPs + "SS"),
;   the nucleus also writes a RAMDISK-tier copy to the
;   blocks just past the configured RAMDISK ([N, N+k),
;   N = (rd_blocks)); if the image is already overwritten
;   (a program loaded at 04000h), the golden copy stands.
; - Restore (kern_return): RAMDISK tier, then the EMM golden
;   copy, then the media file. Each tier is verified by the
;   image header (the two entry JPs) before it is accepted.
;   A clobbered tier falls through to the next; all tiers
;   failing lands in the minimal monitor.
; ---------------------------------------------------------------
FRONT_BASE      equ     04000h          ; front image load address
FRONT_ENTRY     equ     FRONT_BASE      ; boot entry (front_start)
FRONT_REENTRY   equ     FRONT_BASE + 3  ; restore entry (front_reentry)
FRONT_END_RSVD  equ     05000h          ; reserved front area end
                                        ; (the image is ~2.8 KB; the
                                        ; front's own overlap check
                                        ; uses this bound)
EMM_EV_BLK      equ     01c0h           ; EMM eviction block (01C000h)

; ---------------------------------------------------------------
; kern_boot_front: boot entry (fall-through from boot_x1.inc).
; Load the front, write the golden EMM copy, jump to it.
; On any failure, fall back to the minimal monitor.
; ---------------------------------------------------------------
kern_boot_front:
        IF      DEFINED EMMPOOL
        call    epool_load              ; EMM pool driver
                                        ; (failure tolerated:
                                        ; EPADR then reports
                                        ; the pool absent)
        ENDIF
        call    front_load
        jp      c, kern_monitor
        call    front_evict_emm         ; golden copy (failure is
                                        ; tolerated: the media tier
                                        ; still works)
        ld      hl, kern_front_failed
        push    hl
        jp      FRONT_ENTRY

; ---------------------------------------------------------------
; front_load: load the TOSD file "SHELL" to its recorded load
; address (04000h). -> carry clear: loaded, (front_len) set,
; (front_loaded) = 1. carry set: failure (front_loaded = 0).
; ---------------------------------------------------------------
front_load:
        ld      hl, fe_name
        ld      de, NAMEBUF
        ld      bc, 10
        ldir
        call    fr_load_byname
        jr      c, frl_bad
        ld      hl, (fr_ptr)
        ld      de, FRONT_BASE
        or      a
        sbc     hl, de
        jr      nz, frl_bad             ; wrong load address
        ld      hl, (fr_size)
        ld      (front_len), hl
        ld      a, 1
        ld      (front_loaded), a
        xor     a
        ld      (fe_prog), a            ; the front is resident again
        ld      a, (FRONT_BASE)
        cp      0c3h
        jr      nz, frl_bad
        ld      a, (FRONT_BASE + 3)
        cp      0c3h
        jr      nz, frl_bad
        or      a                       ; carry clear
        ret
frl_bad:
        xor     a
        ld      (front_loaded), a
        scf
        ret

; ---------------------------------------------------------------
; front_evict_emm: write the golden copy of the front image
; to EMM block EMM_EV_BLK, then verify it by reading back
; the image header. -> carry clear: golden copy present
; ((fe_emmok) = 1). carry set: EMM write/verify failed.
; Preserves all registers except AF.
; ---------------------------------------------------------------
front_evict_emm:
        push    bc
        push    de
        push    hl
        call    fe_blks                 ; b = block count
        ld      hl, FRONT_BASE
        ld      de, EMM_EV_BLK
        call    fe_wrblocks
        ld      de, EMM_EV_BLK
        call    emm_setblk
        ld      bc, EMM_D
        in      a, (c)                  ; [0]
        cp      0c3h
        jr      nz, fem_bad
        in      a, (c)                  ; [1] (skipped)
        in      a, (c)                  ; [2] (skipped)
        in      a, (c)                  ; [3]
        cp      0c3h
        jr      nz, fem_bad
        ld      a, 1
        ld      (fe_emmok), a
        pop     hl
        pop     de
        pop     bc
        or      a                       ; carry clear
        ret
fem_bad:
        xor     a
        ld      (fe_emmok), a
        pop     hl
        pop     de
        pop     bc
        scf
        ret

; ---------------------------------------------------------------
; front_evict: save the front image to the RAMDISK tier
; (blocks [N, N+k), N = (rd_blocks)) if the in-memory image
; is intact and the RAMDISK is configured with room
; (N+k <= 256). If the image is already overwritten, skip:
; the boot-time EMM golden copy stands. Preserves all
; registers. Called before launching a program.
; ---------------------------------------------------------------
front_evict:
        push    af
        push    bc
        push    de
        push    hl
        ld      a, (FRONT_BASE)
        cp      0c3h
        jr      nz, fev_done
        ld      a, (FRONT_BASE + 3)
        cp      0c3h
        jr      nz, fev_done
        ld      a, (FRONT_BASE + 6)
        cp      'S'
        jr      nz, fev_done
        ld      a, (FRONT_BASE + 7)
        cp      'S'
        jr      nz, fev_done
        ld      hl, (rd_blocks)
        ld      a, h
        or      l
        jr      z, fev_done             ; RAMDISK unconfigured
        ld      (fe_nblk), hl           ; save N
        call    fe_blks                 ; b = k
        ld      hl, (fe_nblk)
        ld      d, 0
        ld      e, b
        add     hl, de                  ; hl = N + k
        ld      de, 257
        or      a
        sbc     hl, de
        jr      nc, fev_done            ; N + k >= 257: no room
        call    fe_blks                 ; b = k
        ld      hl, FRONT_BASE
        ld      de, (fe_nblk)           ; de = N (first block)
        call    fe_wrblocks
fev_done:
        pop     hl
        pop     de
        pop     bc
        pop     af
        ret

; ---------------------------------------------------------------
; front_restore: restore the front image to FRONT_BASE from
; the best available tier: RAMDISK eviction, EMM golden copy,
; media (SHELL file on drive 0). Each tier is verified by the
; image header before it is accepted. -> carry clear:
; restored. carry set: all tiers failed. Preserves all
; registers except AF.
; ---------------------------------------------------------------
front_restore:
        push    bc
        push    de
        push    hl
        ld      hl, (front_len)
        ld      a, h
        or      l
        jr      z, frs_media            ; front never loaded:
                                        ; no eviction/golden copy
                                        ; exists, and tier 1 would
                                        ; copy a RAMDISK block
                                        ; over the program at
                                        ; FRONT_BASE
        ld      hl, (rd_blocks)
        ld      a, h
        or      l
        jr      z, frs_emm              ; no RAMDISK: skip tier 1
        ld      (fe_nblk), hl
        call    fe_blks                 ; b = k
        ld      hl, (fe_nblk)
        ld      d, 0
        ld      e, b
        add     hl, de                  ; hl = N + k
        ld      de, 257
        or      a
        sbc     hl, de
        jr      nc, frs_emm             ; N + k >= 257: skip tier 1
        call    fe_blks                 ; b = k
        ld      hl, FRONT_BASE
        ld      de, (fe_nblk)
        call    fe_rdblocks
        call    fe_imgok
        jr      nc, frs_done            ; tier 1 accepted
frs_emm:
        ld      a, (fe_emmok)
        or      a
        jr      z, frs_media            ; no golden copy: skip tier 2
        call    fe_blks                 ; b = k
        ld      hl, FRONT_BASE
        ld      de, EMM_EV_BLK
        call    fe_rdblocks
        call    fe_imgok
        jr      nc, frs_done            ; tier 2 accepted
frs_media:
        ld      a, (cur_drv)
        push    af                      ; save the drive
        xor     a
        ld      (cur_drv), a            ; drive 0 (FD)
        call    front_load
        pop     bc                      ; b = saved drive (pop af
        ld      a, b                    ; would clobber front_load's
        ld      (cur_drv), a            ; carry with the saved flags:
        jr      c, frs_fail             ; restore always "succeeded")
frs_done:
        pop     hl
        pop     de
        pop     bc
        or      a                       ; carry clear
        ret
frs_fail:
        pop     hl
        pop     de
        pop     bc
        scf
        ret

; ---------------------------------------------------------------
; kern_return: program-return entry (the target's RET lands
; here; svc_exec_addr plants it as the return address).
; Reset the stack (the program may have trashed it), restore
; the front, and re-enter it. All restore tiers failing
; lands in the minimal monitor.
; ---------------------------------------------------------------
kern_return:
        ld      sp, STACKTOP
        ld      a, (fe_prog)
        or      a
        jr      z, krt_restore
        ; A program is resident at FRONT_BASE (it overwrote the
        ; front on an overlapping R load). Do NOT restore the
        ; front - that would erase the program. Enter the
        ; monitor quietly (no banner: the prompt looks like
        ; the shell's); the user runs the program with G, and
        ; the launch clears fe_prog so the front is restored
        ; when the program returns.
        jr      mon_loop
krt_restore:
        call    front_restore
        jr      c, kern_monitor
        ld      hl, kern_front_failed
        push    hl
        jp      FRONT_REENTRY

; ---------------------------------------------------------------
; kern_front_failed: the front's registration failed
; (version/capacity mismatch). Print the explicit error and
; fall back to the minimal monitor (the user can retry with F).
; ---------------------------------------------------------------
kern_front_failed:
        ld      hl, msg_frontfail
        call    C_PRTMSG

; ---------------------------------------------------------------
; kern_monitor: minimal monitor (front absent / broken).
; Commands: R name (load + run), G addr (run), F (retry the
; front load), H (help). Reads lines with GETLIN; parses
; names and hex addresses itself (the front's helpers live
; in the front image and cannot be used here).
; ---------------------------------------------------------------
kern_monitor:
        ld      hl, msg_mon
        call    C_PRTMSG
mon_loop:
        call    seq_take                ; ';' rest pending?
        jr      c, mon_seq
        ld      hl, msg_monprompt
        call    C_PRTMSG
        ld      hl, LINEBUF
        ld      b, SCRW
        call    C_GETLIN
mon_seq:
        call    seq_split               ; ';' -> SEQBUF rest
        ld      hl, LINEBUF
mon_skip:
        ld      a, (hl)
        cp      ' '
        jr      nz, mon_cmd
        inc     hl
        jr      mon_skip
mon_cmd:
        or      a
        jr      z, mon_loop             ; empty line
        cp      'a'
        jr      c, mon_up
        cp      'z' + 1
        jr      nc, mon_up
        sub     'a' - 'A'               ; upcase
mon_up:
        cp      'R'
        jr      z, mon_r
        cp      'G'
        jr      z, mon_g
        cp      'J'
        jr      z, mon_g
        cp      'F'
        jr      z, mon_f
        cp      'H'
        jr      z, mon_h
        ld      hl, msg_monq
        call    C_PRTMSG
        jr      mon_loop
mon_r:
        inc     hl
        call    mon_name                ; -> NAMEBUF, carry = no name
        jr      c, mon_q
        call    fr_load_byname
        jr      c, mon_q
        xor     a
        ld      (ARGBUF), a             ; empty arguments
        ld      hl, (fr_ptr)
        ld      de, ARGBUF
        call    svc_exec_addr           ; launch (RET -> kern_return)
        jr      mon_loop                ; (safe fallback)
mon_g:
        inc     hl
        call    mon_hex                 ; -> DE = address, HL = args text
        jr      c, mon_q
        ex      de, hl                  ; HL = address, DE = args text
        call    svc_exec_addr           ; arg_build parses the text
        jr      mon_loop                ; (safe fallback)
mon_f:
        call    front_load
        jr      c, mon_q
        call    front_evict_emm         ; refresh the golden copy
        ld      hl, kern_front_failed
        push    hl
        jp      FRONT_ENTRY
mon_h:
        ld      hl, msg_monhelp
        call    C_PRTMSG
        jp      mon_loop
mon_q:
        ld      hl, msg_monq
        call    C_PRTMSG
        jp      mon_loop

; mon_name: parse a file name (up to 10 chars, upcased,
; space-padded) into NAMEBUF. HL = rest of line. Carry =
; no name. Preserves BC/DE/HL.
mon_name:
        push    bc
        push    de
        push    hl
mn_skip:
        ld      a, (hl)
        cp      ' '
        jr      nz, mn_go
        inc     hl
        jr      mn_skip
mn_go:
        or      a
        jr      z, mn_bad
        ld      de, NAMEBUF
        ld      b, 10
mn_lp:
        ld      a, (hl)
        or      a
        jr      z, mn_pad
        cp      ' '
        jr      z, mn_pad
        cp      'a'
        jr      c, mn_uc
        cp      'z' + 1
        jr      nc, mn_uc
        sub     'a' - 'A'
mn_uc:
        ld      (de), a
        inc     hl
        inc     de
        djnz    mn_lp
        jr      mn_done
mn_pad:
        ld      a, ' '
        ld      (de), a
        inc     de
        djnz    mn_pad
mn_done:
        pop     hl
        pop     de
        pop     bc
        or      a                       ; carry clear
        ret
mn_bad:
        pop     hl
        pop     de
        pop     bc
        scf
        ret

; mon_hex: parse hex digits (up to 4, either case) -> DE.
; HL = rest of line. Carry = no digits. Destroys AF/BC/HL.
; Leading blanks are skipped (the "g 4000" form).
mon_hex:
        ex      de, hl                  ; DE = line pointer
mh_skip:
        ld      a, (de)
        cp      ' '
        jr      nz, mh_first
        inc     de
        jr      mh_skip
mh_first:
        ld      hl, 0                   ; HL = accumulator
        ld      a, (de)
        call    mh_val
        ret     c                       ; no digits
mh_lp:
        ld      a, (de)
        or      a
        jr      z, mh_done
        cp      ' '
        jr      z, mh_done
        call    mh_val
        jr      c, mh_done
        add     hl, hl
        add     hl, hl
        add     hl, hl
        add     hl, hl
        ld      c, a
        ld      b, 0
        add     hl, bc
        inc     de
        jr      mh_lp
mh_done:
        ex      de, hl                  ; DE = value
        or      a                       ; carry clear
        ret
; mh_val: A = char -> A = hex value 0..15, carry clear;
; carry set if not a hex digit. Destroys AF.
mh_val:
        cp      '0'
        jr      c, mhv_bad
        cp      '9' + 1
        jr      c, mhv_num
        cp      'A'
        jr      c, mhv_bad
        cp      'F' + 1
        jr      c, mhv_up
        cp      'a'
        jr      c, mhv_bad
        cp      'f' + 1
        jr      nc, mhv_bad
        sub     'a' - 10
        or      a
        ret
mhv_num:
        sub     '0'
        or      a
        ret
mhv_up:
        sub     'A' - 10
        or      a
        ret
mhv_bad:
        scf
        ret

; ---------------------------------------------------------------
; EMM block helpers (the EMM port pair is in fd_x1.inc).
; fe_blks: B = ceil((front_len) / 256). Destroys AF/DE/HL.
; fe_wrblk / fe_rdblk: one 256-byte block HL <-> EMM block
; DE. Preserves BC/DE/HL. Destroys AF. Uses fe_cnt (B cannot
; count: it holds the port's high byte 0D03h).
; fe_wrblocks / fe_rdblocks: B blocks HL <-> EMM blocks from
; DE. Preserves HL/DE. Destroys B/AF. (HL is block-aligned,
; so inc h advances it by 256.)
; fe_imgok: carry clear iff the in-memory front image header
; holds the two entry JPs. Only the JPs are checked: the
; table's 'SS' header is written by i_shlsvc at
; registration, so it is absent from the file image and
; from the EMM golden copy (written before registration).
; front_evict (which must tell a registered front from a
; program) uses the full four-byte check instead.
; Destroys AF.
; ---------------------------------------------------------------
        include "src/seq.inc"

fe_blks:
        ld      hl, (front_len)
        ld      de, 255
        add     hl, de
        ld      a, h
        ld      b, a
        or      a
        ret     nz
        inc     b                       ; (front_len 0: 1 block, never 0;
                                        ; a 0 count would make djnz loop 256x)
        ret
fe_wrblk:
        push    bc
        push    de
        push    hl
        call    emm_setblk
        ld      bc, EMM_D
        xor     a
        ld      (fe_cnt), a
fwb_lp:
        ld      a, (hl)
        inc     hl
        out     (c), a
        ld      a, (fe_cnt)
        inc     a
        ld      (fe_cnt), a
        jr      nz, fwb_lp
        pop     hl
        pop     de
        pop     bc
        ret
fe_rdblk:
        push    bc
        push    de
        push    hl
        call    emm_setblk
        ld      bc, EMM_D
        xor     a
        ld      (fe_cnt), a
frb_lp:
        in      a, (c)
        ld      (hl), a
        inc     hl
        ld      a, (fe_cnt)
        inc     a
        ld      (fe_cnt), a
        jr      nz, frb_lp
        pop     hl
        pop     de
        pop     bc
        ret
fe_wrblocks:
        push    hl
        push    de
fwbs_lp:
        call    fe_wrblk
        inc     h                       ; HL += 256 (aligned)
        inc     de                      ; next EMM block
        djnz    fwbs_lp
        pop     de
        pop     hl
        ret
fe_rdblocks:
        push    hl
        push    de
frbs_lp:
        call    fe_rdblk
        inc     h
        inc     de
        djnz    frbs_lp
        pop     de
        pop     hl
        ret
fe_imgok:
        ld      a, (FRONT_BASE)
        cp      0c3h
        jr      nz, fei_bad
        ld      a, (FRONT_BASE + 3)
        cp      0c3h
        jr      nz, fei_bad
        or      a                       ; carry clear
        ret
fei_bad:
        scf
        ret

; ---------------------------------------------------------------
; Data (nucleus-private; the front never touches these).
; ---------------------------------------------------------------
front_len:
        dw      0                       ; front image length (bytes)
front_loaded:
        db      0                       ; 1 = a front is loaded
fe_prog:
        db      0                       ; 1 = a program is resident at
                                        ; FRONT_BASE (the front was
                                        ; overwritten by an overlapping
                                        ; R load); the nucleus must
                                        ; NOT restore the front yet -
                                        ; the user runs the program
                                        ; with G from the monitor, and
                                        ; the front is restored when
                                        ; the program returns (roadmap
                                        ; 163-S2)
fe_emmok:
        db      0                       ; 1 = EMM golden copy present
fe_nblk:
        dw      0                       ; RAMDISK eviction start block
fe_cnt:
        db      0                       ; EMM block-copy byte counter
fe_name:
        db      "SHELL     "
        IF      DEFINED EMMPOOL
; ---------------------------------------------------------------
; epool_load: load the TOSD file "EPOOL" (the EMM pool
; driver, roadmap 121) to its recorded address
; (EP_DRVBASE) and register its service table in
; (ep_drvtab) for IOCS 34 EPADR. Failure leaves
; (ep_drvtab) = 0 and is tolerated by the caller.
; ---------------------------------------------------------------
epool_load:
        ld      hl, fe_epname
        ld      de, NAMEBUF
        ld      bc, 10
        ldir
        call    fr_load_byname
        ret     c
        ld      hl, (fr_ptr)
        ld      de, EP_DRVBASE
        or      a
        sbc     hl, de
        jr      nz, epl_bad             ; wrong load address
        ld      a, (EP_DRVBASE)         ; table version byte
        cp      EP_VERSION
        jr      nz, epl_bad
        ld      hl, EP_DRVBASE
        ld      (ep_drvtab), hl
        or      a
        ret
epl_bad:
        scf
        ret
ep_drvtab:
        dw      0                       ; EPOOL service table
fe_epname:
        db      "EPOOL     "
        ENDIF
msg_frontfail:
        db      "SVC MISMATCH", 13, 10, 0
msg_mon:
        db      "NO FRONT - MINIMAL MONITOR", 13, 10, 0
; The monitor prompt is byte-identical to the shell front's
; (CRLF + "> ", data_x1.inc msg_prompt), and msg_monq /
; msg_monhelp carry no trailing CRLF like the front's
; msg_err / msg_help: the quiet monitor entry after an
; overlapping R load must be indistinguishable from the
; shell prompt, input start column included (roadmap 236;
; the old bare ">" made ">g 4000" follow "> r sci").
msg_monprompt:
        db      13, 10, "> ", 0
msg_monhelp:
        db      "R name: load + run, G/J addr [args]: run, F: retry front, H: help", 0
msg_monq:
        db      "?", 0
