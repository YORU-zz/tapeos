; boot_x1.inc - X1 entry point (loaded by the compatible
; IPL from FDD at LOADADDR; the IPL is already disconnected).
        org     LOADADDR

start:
        di
        ld      sp, STACKTOP

        ; --- signature for the verification harness ---
        ld      hl, sig_text
        ld      de, SIGADDR
        ld      bc, 15
        ldir

        ; --- clear evidence areas ---
        ld      hl, LASTCMD
        ld      b, 32
        IF      DEFINED FRONT_SEPARATE
        call    clrz                    ; a = 0 on return
        ELSE
        xor     a
clr1:
        ld      (hl), a
        inc     hl
        djnz    clr1
        ld      (KEYLOGN), a
        ENDIF
        ld      (GTLED_PTR), a          ; no GTLEDIT engine yet
        ld      (GTLED_PTR + 1), a      ; (2026-12-23 pointer cell)
        ld      (GTLED_INHIBIT), a
        ld      hl, KBHEAD              ; KBHEAD..GTLIN_ACT are
        ld      b, 6                    ; contiguous: key ring
        IF      DEFINED FRONT_SEPARATE
        call    clrz                    ; empty, POLLVEC inactive
                                        ; (roadmap 104), no GETLIN
                                        ; wait in progress
        ELSE
clrkb:
        ld      (hl), a
        inc     hl
        djnz    clrkb
        ENDIF
        ld      hl, SCRH + SCRW * 256   ; text size 40x25 at
        ld      (scr_h), hl             ; boot (roadmap 232;
                                        ; rows follow the font
                                        ; cell height, spec 13.6;
                                        ; scr_h/scr_w are adjacent)
        IF      DEFINED FRONT_SEPARATE
        ld      hl, 07h                 ; cur_attr = 7 (white,
                                        ; 194: shared cell) and
                                        ; KEYLOGN = 0 (adjacent)
        ld      (cur_attr), hl
        xor     a
        ld      (fd_media), a           ; 2D selection (194: cell
                                        ; is a work-page hole in
                                        ; the nucleus build)
        ENDIF

        IF      DEFINED FRONT_SEPARATE
        ; --- initialise the shared cells (work RAM, 0E900h) ---
        ; The shared cells moved out of the image (roadmap
        ; 163-S2) have no image initial values; work RAM is
        ; undefined at boot. Clear all (34 bytes: through
        ; fw_load at +32, roadmap 110; the rd_back group
        ; at +29..31 is cleared either way), then
        ; fs_nblk = 1.
        ld      hl, FRONT_CELL
        ld      b, 39                   ; + fr_ovr, fs_mode, rd_gbank/gsav
        call    clrz
        ; Roadmap 232 nucleus shrink: state cells moved to
        ; the GTLEDIT seat tail hole (0E2E0h..0E2FFh; the
        ; engine file is 352 bytes in the 384-byte X1 seat
        ; span, so the tail is never loaded over). Clear
        ; them like the shared cells above. The RD1 shadow
        ; (0E4C0h, 9B) and the scheduler tables (0EA10h,
        ; 101B, debug-mailbox hole past INIT cells) moved
        ; out of the image for the 2026-12-17 RAMDISK work.
        ld      hl, 0e2e0h
        ld      b, 32
        call    clrz
        ld      hl, rd_unit
        ld      b, 9
        call    clrz
        ld      hl, 0ea10h
        ld      b, 101
        call    clrz
        ld      a, 1
        ld      (fs_nblk), a
        jr      boot_iocs
; clrz: zero b bytes at hl. Destroys af/b/hl.
clrz:
        xor     a
clrz_l:
        ld      (hl), a
        inc     hl
        djnz    clrz_l
        ret
boot_iocs:
        ENDIF

        ; --- build the IOCS jump table at IOCS_BASE ---
        ; iocs_template holds entry addresses (dw); the JP
        ; opcodes are generated here (2026-12-17 nucleus
        ; shrink: dw + loop beats JP in the image;
        ; 37 entries since CURGET seat 36, 2026-12-25).
        ld      hl, iocs_template
        ld      de, IOCS_BASE
        ld      b, 37
boot_jp:
        ld      a, 0c3h
        ld      (de), a
        inc     de
        ldi
        ldi
        inc     bc                      ; undo the ldi bc
        inc     bc                      ; decrements; b counts
        djnz    boot_jp

        ; --- system-call vector (roadmap 247, spec 12) ---
        ; Page 0 is RAM once the IPL has disconnected.
        ; 0008h: RST 08H + inline number -> syscall_entry.
        ; Planted whether or not the debug stub is built.
        ld      a, 0c3h                 ; JP
        ld      (00008h), a
        ld      hl, syscall_entry
        ld      (00009h), hl

        IF      DEFINED DBGSTUB
        ; --- resident debug stub: page-0 vectors + mailbox ---
        ; Page 0 is RAM once the IPL has disconnected.
        ; 0030h: breakpoint (RST 30H), 0038h: IM 1 key
        ; interrupt, 0066h: NMI (defensive). The mailbox
        ; addresses are literals here; they must match the
        ; DBG_MB_* equates in dbgstub.inc.
        ld      (00030h), a             ; a = 0C3h still (JP)
        ld      hl, dbg_bp
        ld      (00031h), hl
        ld      (00038h), a
        ld      hl, dbg_int
        ld      (00039h), hl
        ld      (00066h), a
        ld      (00067h), hl            ; hl = dbg_int still
        xor     a
        ld      (0ea08h), a             ; fe_tier1 = tier 1 invalid
        ld      (0ea00h), a             ; MB_FLAG = idle
        ld      (0ea01h), a             ; MB_STATE = shell
        ld      (0ea02h), a             ; MB_OLEN = 0
        ld      hl, 'D' + 'B' * 256
        ld      (0ea04h), hl
        ld      hl, 'S' + 'T' * 256
        ld      (0ea06h), hl
        ENDIF

        IF      DEFINED KPROF
        call    kp_init                 ; profiler table +
                                        ; CTC ch3 (docs/kprof.md)
        ds      48                      ; NOP sled: keep the
                                        ; cursor-hook contract
                                        ; seat (address ledger)
                                        ; where the debug-stub
                                        ; boot block puts it in
                                        ; the standard build, so
                                        ; HOOKSV chaining works
                                        ; in the profiler build
        ENDIF

        ; --- screen + banner, through the table from the start ---
        call    clear_gram              ; M3: erase IPL leftovers in GVRAM
        ; GRAM display convention (roadmap 86, spec 2.11):
        ; the graphics plane is hidden by default. Zero
        ; the graphics palette (1000h/1100h/1200h B/R/G)
        ; so every graphics colour renders black; a
        ; program that draws into GRAM restores the
        ; default palette (GRAMON) and zeroes it again
        ; before returning (GRAMOFF).
        xor     a
        call    disp_gram               ; graphics plane hidden
        call    C_CLRSCR

        IF      NOT DEFINED NUCLEUS
        ld      a, 01h                  ; blue (was red; user
                                        ; request 2026-11-25)
        ld      (cur_attr), a
        ld      hl, msg_title
        call    C_PRTMSG

        ld      a, 07h                  ; white
        ld      (cur_attr), a
        ld      hl, msg_sub
        call    C_PRTMSG
        ENDIF
        ; Roadmap 194: the separated nucleus is full, so the
        ; banner strings and their printing moved to the
        ; front image (front_start in shell.inc, which
        ; already carried its own copy of the strings). The
        ; single-image builds print here as before. When no
        ; front is present the minimal monitor prompt now
        ; appears without the banner.

        ; fall into the shell loop

