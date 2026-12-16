; stdiolib.inc - standard I/O library for TOSD programs
; (roadmap 103, interface-spec section 2.12). TapeOS has
; no console device: programs call the IOCS KEYIN /
; CONOUT entries directly. This library interposes on
; those two entries so an extended shell (TSCMSH,
; roadmap 88) can switch the next program's input and
; output before launching it - the receiving end for
; redirection and pipes, whose shell-side semantics
; stay with the shell.
;
; Insertion point (decided 2026-12-14, see the report):
; the IOCS jump table itself. Since the hook-manager
; consumer migration (2026-12-16, spec 2.15) the
; library registers its KEYIN / CONOUT trampolines
; with HOOKSV as a priority-200 stage (id 'S', the
; outermost session layer: file input/output does not
; pass the IME / JCON local stages) and console mode
; calls the "next" trampoline. Registration and
; unregistration are order-free, so stdio_exit can
; no longer orphan a stage installed after it (the
; legacy self-patch LIFO defect). When HOOKSV is not
; resident (no name service / MM pool, e.g. MZ), the
; hooklib fallback self-patches the two entries and
; stdio_exit refuses with carry + A = 11 while a
; later patcher sits on top, instead of silently
; orphaning it. PRTMSG, CRLF and GETLIN call through
; the same table, so they are redirected together
; with the primitive entries.
; This is a different layer from the RMM polling hook
; (roadmap 104, spec 2.9): that hook lives inside the
; nucleus KEYIN wait loop, and console mode here calls
; the saved original entry, so POLLVEC keeps being
; driven exactly as before (the spec 2.9 obligation
; on a layer that replaces the KEYIN entry).
;
; The including program defines, before the include:
;   IOCS_BASE   IOCS table address (0xE400 / 0xC400)
; and includes src/nmlib.inc and src/hooklib.inc
; before this file (the hook-manager client).
;
; Modes (input and output independently):
;   0 console   original IOCS entry (default)
;   1 buffer    output: capture into the 64-byte out
;               half of stdio_buf (overflow sets
;               stdio_ovf, excess dropped); input:
;               feed from the 64-byte in half, and at
;               end of feed fall back to the keyboard
;               (KEYIN has no EOF code to return)
;   2 custom    HL = handler address at set time.
;               Output handler: A = char, preserve
;               all registers. Input handler: return
;               A = code, preserve BC/DE/HL.
;
; Routines (destroy AF/BC/DE/HL unless noted):
;   stdio_init      register with HOOKSV (or the
;                   fallback self-patch), modes =
;                   console, buffers empty. Calling
;                   it again while active is a no-op.
;                   Carry + A = code when registration
;                   fails for a reason other than an
;                   absent manager (duplicate id /
;                   chain full); nothing is patched
;                   then and stdio stays inactive.
;   stdio_exit      unregister / restore, modes
;                   reset. Carry + A = 11 when the
;                   fallback path cannot restore
;                   because a later patcher is on
;                   top (stdio stays active).
;   stdio_set_out   A = mode, HL = handler (mode 2)
;   stdio_set_in    A = mode, HL = handler (mode 2)
;   stdio_feed      HL = source, BC = length: copy
;                   into the in buffer (max 64) and
;                   rewind. Does not change the mode.
;   stdio_outbuf    -> HL = capture buffer, A = length
;   stdio_out_clear empty the capture buffer + ovf
;
; The trampolines keep the IOCS register contract:
; CONOUT preserves BC/DE/HL (and A in console/capture
; mode), KEYIN returns A and preserves BC/DE/HL.

STDIO_KEYIN     equ     IOCS_BASE + 3 * 1
STDIO_CONOUT    equ     IOCS_BASE + 3 * 2

STDIO_ID        equ     'S'
STDIO_PRIO      equ     200

stdio_init:
        ld      a, (stdio_active)
        or      a
        ret     nz                      ; already installed
        ; KEYIN stage first; on failure nothing sticks
        ld      b, STDIO_ID
        ld      c, HOOK_KEYIN
        ld      d, STDIO_PRIO
        ld      hl, stdio_keyin
        call    hook_register
        jr      c, si_reg_err
        ld      (stdio_orig_in), hl     ; next trampoline
        ld      b, STDIO_ID
        ld      c, HOOK_CONOUT
        ld      d, STDIO_PRIO
        ld      hl, stdio_conout
        call    hook_register
        jr      c, si_conout_err
        ld      (stdio_orig_out), hl
        ld      a, 1
        ld      (stdio_via_hook), a
        jr      si_done
si_conout_err:
        push    af
        ld      b, STDIO_ID
        ld      c, HOOK_KEYIN
        call    hook_unregister         ; roll back
        pop     af
        scf
        ret
si_reg_err:
        cp      1
        jr      nz, si_fail             ; real error: report
        ; no HOOKSV resident: fallback self-patch.
        ; hook_fb_orig_* become the console targets.
        ld      hl, stdio_keyin
        ld      de, stdio_conout
        call    hook_fb_install
        ld      hl, (hook_fb_orig_in)
        ld      (stdio_orig_in), hl
        ld      hl, (hook_fb_orig_out)
        ld      (stdio_orig_out), hl
        xor     a
        ld      (stdio_via_hook), a
si_done:
        xor     a
        ld      (stdio_in_mode), a
        ld      (stdio_out_mode), a
        ld      (stdio_in_len), a
        ld      (stdio_in_pos), a
        ld      (stdio_out_len), a
        ld      (stdio_ovf), a
        inc     a
        ld      (stdio_active), a
        or      a                       ; carry clear
        ret
si_fail:
        scf
        ret

stdio_exit:
        ld      a, (stdio_active)
        or      a
        ret     z
        ld      a, (stdio_via_hook)
        or      a
        jr      z, se_fallback
        ; manager path: order-free unregistration
        ld      b, STDIO_ID
        ld      c, HOOK_KEYIN
        call    hook_unregister
        ld      b, STDIO_ID
        ld      c, HOOK_CONOUT
        call    hook_unregister
        jr      se_done
se_fallback:
        call    hook_fb_remove
        ret     c                       ; A = 11: a later
                                        ; patcher is on top;
                                        ; stay active, do not
                                        ; orphan it
se_done:
        xor     a
        ld      (stdio_active), a
        ld      (stdio_via_hook), a
        ld      (stdio_in_mode), a
        ld      (stdio_out_mode), a
        ret

stdio_set_out:
        ld      (stdio_out_mode), a
        ld      (stdio_out_hnd), hl
        ret

stdio_set_in:
        ld      (stdio_in_mode), a
        ld      (stdio_in_hnd), hl
        ret

; stdio_feed: HL = source, BC = length (clamped to 64)
stdio_feed:
        ld      a, b
        or      a
        jr      nz, sf_clamp            ; length >= 256
        ld      a, c
        cp      65
        jr      c, sf_len
sf_clamp:
        ld      c, 64
sf_len:
        ld      a, c
        ld      (stdio_in_len), a
        xor     a
        ld      (stdio_in_pos), a
        ld      a, c
        or      a
        ret     z
        ld      de, stdio_buf + 64
        ld      b, 0
        ldir
        ret

stdio_outbuf:
        ld      hl, stdio_buf
        ld      a, (stdio_out_len)
        ret

stdio_out_clear:
        xor     a
        ld      (stdio_out_len), a
        ld      (stdio_ovf), a
        ret

; --- trampolines (the patched IOCS entries) ---

stdio_conout:
        push    af
        ld      a, (stdio_out_mode)
        or      a
        jr      z, sco_console
        dec     a
        jr      z, sco_capture
        pop     af                      ; A = char again
        push    hl
        ld      hl, (stdio_out_hnd)
        ex      (sp), hl                ; HL restored, handler
        ret                             ; on stack: tail-jump
sco_console:
        pop     af
        push    hl
        ld      hl, (stdio_orig_out)
        ex      (sp), hl
        ret
sco_capture:
        pop     af                      ; A = char
        push    bc
        push    hl
        ld      c, a                    ; c = char
        ld      a, (stdio_out_len)
        cp      64
        jr      nc, sco_full
        ld      hl, stdio_buf
        ld      b, 0
        push    bc
        ld      c, a
        add     hl, bc
        pop     bc
        ld      (hl), c
        inc     a
        ld      (stdio_out_len), a
        jr      sco_done
sco_full:
        ld      a, 1
        ld      (stdio_ovf), a
sco_done:
        ld      a, c                    ; A = char (preserved)
        pop     hl
        pop     bc
        ret

stdio_keyin:
        push    af
        ld      a, (stdio_in_mode)
        or      a
        jr      z, ski_console
        dec     a
        jr      z, ski_feed
        pop     af
        push    hl
        ld      hl, (stdio_in_hnd)
        ex      (sp), hl
        ret
ski_console:
        pop     af
        push    hl
        ld      hl, (stdio_orig_in)
        ex      (sp), hl
        ret
ski_feed:
        pop     af
        push    bc
        push    hl
        ld      a, (stdio_in_pos)
        ld      hl, stdio_in_len
        cp      (hl)
        jr      nc, ski_eof             ; feed exhausted
        ld      hl, stdio_buf + 64
        ld      c, a
        ld      b, 0
        add     hl, bc
        ld      c, (hl)                 ; c = fed code
        inc     a
        ld      (stdio_in_pos), a
        ld      a, c
        pop     hl
        pop     bc
        ret
ski_eof:
        pop     hl                      ; fall back to the
        pop     bc                      ; keyboard (original
        push    hl                      ; entry; POLLVEC is
        ld      hl, (stdio_orig_in)     ; driven inside it)
        ex      (sp), hl
        ret

; --- state + the 128-byte buffer array ---
stdio_active:   db      0
stdio_via_hook: db      0               ; 1 = HOOKSV stage,
                                        ; 0 = fallback patch
stdio_in_mode:  db      0
stdio_out_mode: db      0
stdio_in_len:   db      0
stdio_in_pos:   db      0
stdio_out_len:  db      0
stdio_ovf:      db      0
stdio_orig_in:  dw      0
stdio_orig_out: dw      0
stdio_in_hnd:   dw      0
stdio_out_hnd:  dw      0
stdio_buf:      ds      128             ; +0..63 capture,
                                        ; +64..127 feed
