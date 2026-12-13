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
; the IOCS jump table itself. The table lives in RAM
; (X1/PC-8801 0xE400, MZ 0xC400) as 3-byte JP entries,
; so stdio_init saves the KEYIN (1) and CONOUT (2)
; targets and patches the two entries to the library
; trampolines; stdio_exit restores them. PRTMSG, CRLF
; and GETLIN call through the same table, so they are
; redirected together with the primitive entries.
; This is a different layer from the RMM polling hook
; (roadmap 104, spec 2.9): that hook lives inside the
; nucleus KEYIN wait loop, and console mode here calls
; the saved original entry, so POLLVEC keeps being
; driven exactly as before (the spec 2.9 obligation
; on a layer that replaces the KEYIN entry).
;
; The including program defines, before the include:
;   IOCS_BASE   IOCS table address (0xE400 / 0xC400)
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
;   stdio_init      save + patch entries, modes =
;                   console, buffers empty. Calling
;                   it again while active is a no-op
;                   (the trampolines are never saved
;                   as the "originals").
;   stdio_exit      restore entries and modes.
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

stdio_init:
        ld      a, (stdio_active)
        or      a
        ret     nz                      ; already installed
        ld      hl, (STDIO_KEYIN + 1)
        ld      (stdio_orig_in), hl
        ld      hl, (STDIO_CONOUT + 1)
        ld      (stdio_orig_out), hl
        ld      hl, stdio_keyin
        ld      (STDIO_KEYIN + 1), hl
        ld      hl, stdio_conout
        ld      (STDIO_CONOUT + 1), hl
        xor     a
        ld      (stdio_in_mode), a
        ld      (stdio_out_mode), a
        ld      (stdio_in_len), a
        ld      (stdio_in_pos), a
        ld      (stdio_out_len), a
        ld      (stdio_ovf), a
        inc     a
        ld      (stdio_active), a
        ret

stdio_exit:
        ld      a, (stdio_active)
        or      a
        ret     z
        ld      hl, (stdio_orig_in)
        ld      (STDIO_KEYIN + 1), hl
        ld      hl, (stdio_orig_out)
        ld      (STDIO_CONOUT + 1), hl
        xor     a
        ld      (stdio_active), a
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
