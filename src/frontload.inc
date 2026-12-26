; frontload.inc - front-image loader, eviction and restore (roadmap 163-S2).
; (Nucleus side, X1 master only.) The CLI front is a separate
; TOSD file "SHELL" (recorded load address 04000h); the nucleus
; loads it at boot, keeps an eviction copy for restores, and
; falls back to a minimal monitor when the front is absent or
; broken. Included right after boot_x1.inc by tapeos.z80, so
; the boot code falls through into kern_boot_front.
; Tape standalone boot (2026-12-21): when the FD front load
; fails, the next tape program is tried as the front
; (front_load_tape), so an IPL CMT boot whose second program
; is .SHELL at 04000h (tos.cmt, MKTAPE tapes) reaches TMSH
; with no FD at all. The same path serves the restore media
; tier and the monitor F retry, with the tape head wherever
; the last tape operation left it.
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
        ; Default FS module first (spec 3.7.3): FS2MOD takes
        ; the driver area (0D000h) so it stays resident
        ; across a data-disk swap; EPOOL then loads lazily
        ; on the first EPADR call (epadr.inc). Without
        ; FS2MOD on the boot disk, EPOOL loads here as
        ; before. Both failures are tolerated.
        call    fsm_ensure_default
        IF      DEFINED EMMPOOL
        call    c, epool_load           ; EMM pool driver
        ENDIF
        call    front_load_any
        jp      c, kern_monitor
        call    front_evict_emm         ; golden copy (failure is
                                        ; tolerated: the media tier
                                        ; still works)
fe_go_front:
        ld      hl, kern_front_failed
        push    hl
        jp      FRONT_ENTRY

; ---------------------------------------------------------------
; front_load_any: load the front image, trying ".INIT" first
; (init separation: the external init file is the front, and
; it launches the selected shell), then ".SHELL" (the
; standard shell TMSH direct, the pre-init boot form; disks
; without .INIT boot exactly as before), then the next tape
; program (front_load_tape: the tape standalone boot form).
; front_load: hl = NUL-terminated name text; load that TOSD
; file to its recorded load address (04000h).
; front_load_tape: read the next tape program's info block;
; adopt it as the front only when its recorded load address
; is FRONT_BASE and the loaded image carries the two entry
; JPs (fe_imgok). After an IPL CMT boot the tape head sits
; right after the nucleus data block, so the second program
; (.SHELL on tos.cmt / MKTAPE tapes) is the one read. A tape
; with no next program (tapeos.cmt) or a next program that
; is not a front image fails like a missing FD front, after
; the tape read timeout (about a second with no signal).
; -> carry clear: loaded, (front_len) set, (front_loaded)
; = 1. carry set: failure (front_loaded = 0).
; ---------------------------------------------------------------
front_load_any:
        ld      hl, fe_initname
        call    front_load
        ret     nc
        ld      hl, fe_name
        call    front_load
        ret     nc
        ; fall into front_load_tape
front_load_tape:
        ld      hl, TAPEBUF
        call    C_TINF                  ; next program's info block
        ret     c                       ; no next program / read error
        ld      de, (TAPEBUF + 012h)    ; size
        ld      hl, (TAPEBUF + 014h)    ; recorded load address
        ld      a, h
        cp      FRONT_BASE / 256
        jr      nz, frl_bad             ; not a front image
        ld      a, l
        or      a
        jr      nz, frl_bad
        ld      hl, FRONT_BASE
        call    C_TDAT                  ; de = size, preserved
        jr      c, frl_bad
        ex      de, hl                  ; hl = size
        jr      frl_common
front_load:
        call    mon_name                ; name text -> NAMEBUF
        call    fr_load_byname          ; carry clear on success
        jr      c, frl_bad
        ld      hl, (fr_ptr)
        ld      de, FRONT_BASE
        sbc     hl, de                  ; carry is clear here
        jr      nz, frl_bad             ; wrong load address
        ld      hl, (fr_size)
frl_common:
        ld      (front_len), hl
        ld      a, 1
        ld      (front_loaded), a
        xor     a
        ld      (fe_prog), a            ; the front is resident again
        call    fe_imgok                ; the two entry JPs?
        jr      c, frl_bad
        ret                             ; carry clear (fe_imgok)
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
        jr      fem_out                 ; carry clear (cp equal)
fem_bad:
        xor     a
        ld      (fe_emmok), a
        scf
fem_out:
        pop     hl
        pop     de
        pop     bc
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
        call    fe_imgok
        jr      c, fev_done
        ld      hl, FRONT_BASE + 7
        ld      a, (hl)
        cp      'S'
        jr      nz, fev_done
        dec     hl
        cp      (hl)                    ; "SS" header?
        jr      nz, fev_done
        call    fe_room                 ; b = k, de = N, hl = base
        jr      c, fev_done
        call    fe_wrblocks
        ld      a, 1
        ld      (fe_tier1), a           ; tier 1 holds this front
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
        ld      a, (fe_tier1)
        or      a
        jr      z, frs_emm              ; tier 1 stale/absent:
                                        ; init clears this before
                                        ; launching a shell or a
                                        ; resident, so a stale
                                        ; image never bypasses it
        call    fe_room
        jr      c, frs_emm              ; no room: skip tier 1
        call    fe_rdblocks
        call    fe_imgok
        jr      nc, frs_out             ; tier 1 accepted
frs_emm:
        ld      a, (fe_emmok)
        or      a
        jr      z, frs_media            ; no golden copy: skip tier 2
        call    fe_blks                 ; b = k
        ld      hl, FRONT_BASE
        ld      de, EMM_EV_BLK
        call    fe_rdblocks
        call    fe_imgok
        jr      nc, frs_out             ; tier 2 accepted
frs_media:
        ld      a, (cur_drv)
        push    af                      ; save the drive
        xor     a
        ld      (cur_drv), a            ; drive 0 (FD)
        call    front_load_any
        pop     bc                      ; b = saved drive (pop af
        ld      a, b                    ; would clobber front_load's
        ld      (cur_drv), a            ; carry with the saved flags:
                                        ; restore always "succeeded";
                                        ; pop/ld keep the carry, so
                                        ; front_load_any's carry is
                                        ; the result either way, as
                                        ; is fe_imgok's on the tiers)
frs_out:
        pop     hl
        pop     de
        pop     bc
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
        xor     a
        ld      (0e080h), a     ; ENV self-path clear
                                ; (2026-12-24): no stale
                                ; value reaches the prompt;
                                ; nested returning exec
                                ; restores it from the
                                ; caller's snapshot instead
        ld      a, (fe_prog)
        or      a
        ; A program resident at FRONT_BASE (it overwrote the
        ; front on an overlapping R load) must not be erased
        ; by a front restore: enter the monitor quietly (no
        ; banner: the prompt looks like the shell's); the
        ; user runs the program with G, and the launch clears
        ; fe_prog so the front is restored on return.
        jr      nz, mon_loop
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
        ld      b, 63                   ; B23: cap follows
        ld      a, (scr_w)              ; columns, capped
        cp      b                       ; at 63 (LINEBUF)
        jr      nc, mon_cap
        ld      b, a
mon_cap:
        call    C_GETLIN
mon_seq:
        call    seq_split               ; ';' -> SEQBUF rest
        ld      hl, LINEBUF
        call    skip_sp
mon_cmd:
        ld      a, (hl)
        or      a
        jr      z, mon_loop             ; empty line
        call    upcase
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
        jr      mon_q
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
        call    skip_sp
        call    parse_hex               ; -> DE = address, HL = args text
        jr      c, mon_q
        ex      de, hl                  ; HL = address, DE = args text
        call    svc_exec_addr           ; arg_build parses the text
        jr      mon_loop                ; (safe fallback)
mon_f:
        call    front_load_any
        jr      c, mon_q
        call    front_evict_emm         ; refresh the golden copy
        jp      fe_go_front
mon_h:
        ld      hl, msg_monhelp
        jr      mon_print
mon_q:
        ld      hl, msg_monq
mon_print:
        call    C_PRTMSG
        jp      mon_loop

; mon_name: parse a file name (up to 10 chars, case preserved,
; space-padded) into NAMEBUF. HL = rest of line (or a
; NUL-terminated name text: front_load / epool_load).
; Carry = no name. Preserves HL; destroys AF/BC/DE (no
; caller holds BC/DE live across it).
mon_name:
        push    hl
        call    skip_sp
mn_go:
        ld      a, (hl)
        or      a
        jr      z, mn_bad
        ld      de, NAMEBUF
        ld      b, 10
mn_lp:
        ld      a, (hl)
        cp      ' ' + 1                 ; NUL / space / control
        jr      c, mn_pad               ; ends the name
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
        or      a                       ; carry clear
        pop     hl
        ret
mn_bad:
        scf
        pop     hl                      ; pop keeps the carry
        ret

; ---------------------------------------------------------------
; EMM block helpers (the EMM port pair is in fd_x1.inc).
; ; fe_room: RAMDISK eviction tier geometry. Carry set =
; unconfigured / no room. Else b = block count, de = first
; block N, hl = FRONT_BASE.
fe_room:
        xor     a
        call    rd_sel                  ; eviction tier is
                                        ; RD0 classic area
        ld      hl, (rd_blocks)
        ld      a, h
        or      l
        jr      z, fer_bad              ; RAMDISK unconfigured
        ld      (fe_nblk), hl
        call    fe_blks                 ; b = k
        ld      hl, (fe_nblk)
        ld      d, 0
        ld      e, b
        add     hl, de                  ; hl = N + k
        ld      de, 257
        or      a
        sbc     hl, de
        jr      nc, fer_bad             ; N + k >= 257: no room
        ld      hl, FRONT_BASE          ; b = k still (untouched)
        ld      de, (fe_nblk)
        or      a
        ret
fer_bad:
        scf
        ret

; fe_blks: B = ceil((front_len) / 256). Destroys AF/DE/HL.
; fe_wrblk / fe_rdblk: one 256-byte block HL <-> EMM block
; DE. Preserves BC/DE/HL. Destroys AF/E. Direction is
; decided once (fe_dir) and the byte count is the E
; register wrapping (B holds the port high byte 0D03h);
; the old per-byte fe_dir/fe_cnt memory traffic is gone.
; fe_wrblocks / fe_rdblocks: B blocks HL <-> EMM blocks from
; DE. Destroys AF/B/DE/HL (no caller holds HL/DE live across
; them). (HL is block-aligned, so inc h advances it by 256.)
; fe_imgok: carry clear iff the in-memory front image header
; holds the two entry JPs. Only the JPs are checked: the
; table's 'SS' header is written by i_shlsvc at
; registration, so it is absent from the file image and
; from the EMM golden copy (written before registration).
; front_evict (which must tell a registered front from a
; program) uses the full four-byte check instead.
; Destroys AF/HL.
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
        xor     a                       ; direction: write
        jr      feb_blk
fe_rdblk:
        ld      a, 1                    ; direction: read
feb_blk:
        ld      (fe_dir), a
        push    bc
        push    de
        push    hl
        call    emm_setblk
        ld      bc, EMM_D
        ld      e, 0                    ; 256 bytes (wraps)
        ld      a, (fe_dir)
        or      a
        jr      nz, feb_rd
feb_wr:
        ld      a, (hl)
        inc     hl
        out     (c), a
        dec     e
        jr      nz, feb_wr
        jr      feb_done
feb_rd:
        in      a, (c)
        ld      (hl), a
        inc     hl
        dec     e
        jr      nz, feb_rd
feb_done:
        pop     hl
        pop     de
        pop     bc
        ret
fe_wrblocks:
        ld      ix, fe_wrblk
        jr      fe_blocks
fe_rdblocks:
        ld      ix, fe_rdblk
fe_blocks:
feb_lp:
        call    feb_call
        inc     h                       ; HL += 256 (aligned)
        inc     de                      ; next EMM block
        djnz    feb_lp
        ret
feb_call:
        jp      (ix)
fe_imgok:
        ld      hl, FRONT_BASE + 3
        ld      a, (hl)
        cp      0c3h
        jr      nz, fei_bad
        ld      hl, FRONT_BASE
        cp      (hl)                    ; both JPs present?
        ret     z                       ; carry clear on equal
fei_bad:
        scf
        ret

; ---------------------------------------------------------------
; Data (nucleus-private; the front never touches these).
; Roadmap 232 nucleus shrink: the state cells live in the
; GTLEDIT seat tail hole (boot-cleared, boot_x1.inc), like
; the 194 scratch-cell moves. fe_prog = 1 while a program
; is resident at FRONT_BASE (the front was overwritten by
; an overlapping R load); the nucleus must NOT restore
; the front yet - the user runs the program with G from
; the monitor, and the front is restored when the program
; returns (roadmap 163-S2).
; ---------------------------------------------------------------
front_len       equ     0e2e0h         ; front image length (2B)
front_loaded    equ     0e2e2h         ; 1 = a front is loaded
fe_prog         equ     0e2e3h
fe_emmok        equ     0e2e4h         ; 1 = EMM golden copy present
fe_nblk         equ     0e2f4h         ; RAMDISK eviction start (2B)
fe_cnt          equ     0e2f6h         ; (hole cell; the EMM
                                        ; block copy counts in
                                        ; E now, kept named)
fe_dir          equ     0e367h         ; block-copy direction
                                        ; (rt_buf tail byte;
                                        ; RTGET scratch is not
                                        ; live across an eviction)
fe_tier1        equ     0ea08h         ; 1 = RAMDISK tier holds the
                                        ; current front (boot-cleared
                                        ; mailbox hole cell, boot-
                                        ; cleared; init clears it
                                        ; before a launch that must
                                        ; return to init, spec 11.0)
fe_initname:
        db      ".INIT", 0
fe_name:
        db      ".SHELL", 0
        IF      DEFINED EMMPOOL
; ---------------------------------------------------------------
; epool_load: load the TOSD file "EPOOL" (the EMM pool
; driver, roadmap 121) to its recorded address
; (EP_DRVBASE) and register its service table in
; (ep_drvtab) for IOCS 34 EPADR. Failure leaves
; (ep_drvtab) = 0 and is tolerated by the caller.
; ---------------------------------------------------------------
epool_load:
        ld      hl, 0
        ld      (ep_drvtab), hl         ; absent until verified
        ld      hl, fe_epname
        call    mon_name                ; name text -> NAMEBUF
        call    fr_load_byname          ; carry clear on success
        ret     c
        ld      hl, (fr_ptr)
        ld      de, EP_DRVBASE
        sbc     hl, de                  ; carry is clear here
        jr      nz, epl_bad             ; wrong load address
        ld      a, (EP_DRVBASE)         ; table version byte
        cp      EP_VERSION
        jr      nz, epl_bad
        ld      hl, EP_DRVBASE
        ld      (ep_drvtab), hl
        ret                             ; carry clear (cp equal)
epl_bad:
        scf
        ret
ep_drvtab       equ     0e2e5h         ; EPOOL service table (2B,
                                        ; 232 shrink hole cell)
fe_epname:
        db      ".EPOOL", 0
        ENDIF
msg_frontfail:
        db      "SVC MISMATCH", 13, 10, 0
msg_mon:
        db      "NO FRONT", 13, 10, 0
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
        db      "R name, G/J addr, F, H", 0
msg_monq:
        db      "?", 0
