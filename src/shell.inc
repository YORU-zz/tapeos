; shell.inc - monitor shell main loop and dispatch
; (common layer. Tape commands are X1-only; the TOSD file
; commands F/W/R/U/I are common since M7 stage 4; K exists
; only on targets that define HAS_KANJI).
; Roadmap 163-S1: this file is the CLI front. It registers
; its service table at startup (C_SHLSVC) and reaches the
; service nucleus only through that table (spec 11); it
; never calls a nucleus routine directly. The front's own
; helpers (parse_*, skip_sp, upcase) live in helpers.inc.
; ---------------------------------------------------------------
; Roadmap 163: register the front's service table before
; anything uses it (the core fills the entries; see
; shellsvc.inc and spec 11). A version/capacity mismatch
; is a fatal, explicit error (svc_bad): the front cannot
; run against a core whose services it does not know.
; Roadmap 163-S2: in the separated build the front returns
; to the nucleus on a mismatch (the nucleus prints the
; error and falls back to its minimal monitor); the
; single-image builds keep the halt (svc_bad).
front_start:
        IF      DEFINED FRONT_SEPARATE
        IF      DEFINED TARGET_X1
        ; Roadmap 194: boot banner (moved from the nucleus,
        ; which is full; front_start is the boot entry only,
        ; front_reentry does not reprint it).
        ld      a, 01h                  ; blue
        ld      (cur_attr), a
        ld      hl, msg_title
        call    C_PRTMSG
        ld      a, 07h                  ; white
        ld      (cur_attr), a
        ld      hl, msg_sub
        call    C_PRTMSG
        ENDIF
        ENDIF
        xor     a
        ld      (SEQBUF), a             ; no pending ';' rest
        IF      DEFINED FRONT_SEPARATE
        IF      DEFINED HAS_LASTPROG
        ld      (LASTPROG), a           ; no G 4000 reload
                                        ; record at boot (the
                                        ; ENVST tail hole may
                                        ; hold garbage; front_
                                        ; reentry keeps it)
        ENDIF
        ENDIF
        ld      hl, SVCTBL
        ld      a, SVC_VERSION
        ld      b, SVC_NENT
        call    C_SHLSVC
        IF      DEFINED FRONT_SEPARATE
        jr      nc, front_ok
        ret
front_ok:
        ELSE
        jp      c, svc_bad
        ENDIF
; Roadmap 175: one-time GTLEDIT engine load (gl_boot, at the
; end of this file). Boot falls in here; the command handlers
; return to shell_loop below, not to this call.
        call    gl_boot
        IF      DEFINED YAHBI_AUTORUN
; Roadmap 185: YAHBI standalone-package front variant
; (front_yahbi.z80). Queue "r YAHBI;g 4000" for the shell
; loop's ';' handling: the r load overwrites this front
; and exits through the nucleus monitor, which runs the
; g segment. Existence is checked first so a disk without
; YAHBI boots to a usable shell instead of queueing a
; g into the front's own bytes. Boot entry only:
; front_reentry does not pass here, so a program return
; does not re-run the autorun.
        ld      hl, ar_yahbi_name
        call    parse_name              ; NAMEBUF = "YAHBI"
        jr      c, shell_loop
        call    SVC_FS_BEGIN
        jr      c, shell_loop
        call    SVC_FS_FIND
        jr      c, shell_loop
        ld      hl, ar_yahbi_cmd
        ld      de, SEQBUF
        ld      b, 47
        call    seq_copy
        jr      shell_loop
ar_yahbi_name:
        db      "YAHBI", 0
ar_yahbi_cmd:
        db      "r YAHBI;g 4000", 0
        ENDIF

; ---------------------------------------------------------------
; Shell main loop
; ---------------------------------------------------------------
shell_loop:
        ; ';' sequential execution: a pending rest of line
        ; (SEQBUF, saved by seq_split) runs next, without a
        ; prompt. Handlers return here, so segments run one
        ; after another until the rest is exhausted; an
        ; error in one segment does not stop the rest.
        call    seq_take
        jr      c, seq_dispatch
shell_prompt:
        IF      DEFINED EMMPOOL
        call    hist_ensure             ; reload .HISTMOD if a
                                        ; pool-seat module evicted
                                        ; it (history, below)
        ENDIF
        ld      hl, msg_prompt
        call    C_PRTMSG
        ld      hl, LINEBUF
        ld      b, 63                   ; B23: cap follows
        ld      a, (scr_w)              ; columns, capped
        cp      b                       ; at 63 (LINEBUF)
        jr      nc, sp_cap
        ld      b, a
sp_cap:
        call    C_GETLIN                ; a = length

        ; copy the raw line to LASTCMD (harness evidence)
        ld      hl, LINEBUF
        ld      de, LASTCMD
        ld      b, 32
cp_lp:
        ld      a, (hl)
        ld      (de), a
        or      a
        jr      z, cp_done
        inc     hl
        inc     de
        djnz    cp_lp
cp_done:
seq_dispatch:
        call    seq_split               ; ';' -> SEQBUF rest
        ld      hl, LINEBUF
        call    skip_sp
        ld      a, (hl)
        or      a
        jr      z, shell_loop           ; empty line
        IF      DEFINED EMMPOOL
        ; TMSH built-in PIN / UNPIN words (dd-mmap
        ; MM0: swap lock, cmd_pin.inc); anything else
        ; falls through to the single-letter dispatch.
        call    pin_dispatch
        jr      nc, shell_loop
        ld      a, (hl)                 ; dispatch clobbers a
        ENDIF
        ; Word boundary (2026-12-21): a letter right
        ; after the command letter makes the whole
        ; token a word, not a single-letter command
        ; with glued arguments - "cd mm0:" must not
        ; run C, nor "dir" run D (the dump). PIN /
        ; UNPIN above are the only word commands.
        ; Glued hex ("d2000", "g4000", "u1") and a
        ; space / EOL / ';' after the letter keep
        ; working exactly as before.
        inc     hl                      ; hl -> 2nd char
        ld      a, (hl)
        call    upcase
        cp      'A'
        jr      c, word_ok
        cp      'Z' + 1
        jp      c, err_exit             ; word: not a command
word_ok:
        dec     hl                      ; hl -> command letter
        ld      a, (hl)
        inc     hl                      ; hl -> args
        call    upcase
        cp      'H'
        jp      z, cmd_help
        cp      'D'
        jp      z, cmd_dump
        ; E/M (examine/modify, byte write) moved to the
        ; external MON command; the built-in monitor is
        ; the minimal rescue pair D + G/J only.
        cp      'G'
        jp      z, cmd_go
        cp      'J'
        jp      z, cmd_go
        cp      'V'
        jp      z, cmd_ver
        IF      DEFINED DBGSTUB
        cp      'X'
        call    z, SVC_DBG
        ENDIF
        IF      DEFINED EXTIOCS
        cp      'N'
        jp      z, cmd_mem
        ENDIF
        IF      DEFINED TARGET_X1
        cp      'T'
        jp      z, cmd_tape
        cp      'S'
        jp      z, cmd_save
        cp      'A'
        jp      z, cmd_append
        ENDIF
        IF      DEFINED HAS_TAPE
        cp      'T'
        jp      z, cmd_tape
        cp      'S'
        jp      z, cmd_save
        cp      'A'
        jp      z, cmd_append
        ENDIF
        cp      'L'
        jp      z, cmd_scm
        cp      'F'
        jp      z, cmd_fdlist
        cp      'W'
        jp      z, cmd_fdwrite
        cp      'R'
        jp      z, cmd_fdread
        cp      'U'
        jp      z, cmd_usedrv
        cp      'I'
        jp      z, cmd_raminit
        IF      DEFINED EMMPOOL
        cp      'Z'
        jp      z, cmd_pool
        ENDIF
        IF      DEFINED HAS_KANJI
        cp      'K'
        jp      z, cmd_kanji
        ENDIF
        ; TMSH TOS specification (2026-12-21): the old
        ; C (date) is Q now; C / B are the range copy /
        ; pattern fill (cmd_core.inc), M deletes an
        ; MM0: index entry (cmd_pin.inc, EMMPOOL only).
        IF      DEFINED HAS_DATE
        cp      'Q'
        jp      z, cmd_date
        ENDIF
        cp      'C'
        jp      z, cmd_copy_range
        cp      'B'
        jp      z, cmd_fill
        IF      DEFINED EMMPOOL
        cp      'M'
        jp      z, cmd_mdel
        ENDIF
        jr      err_exit

        include "src/seq.inc"

cmd_help:
        ld      hl, msg_help
        jr      prt_loop

cmd_ver:
        ld      hl, msg_ver
        jr      prt_loop

err_exit:
        ld      hl, msg_err
prt_loop:
        jp      prtmsg_loop


; ---------------------------------------------------------------
; gl_boot (roadmap 175): load the GTLEDIT line-editing engine
; into its work-page seat (GTLED_SEAT) from the current drive,
; once, before the first prompt. Silent on failure - GETLIN
; then stays the classic append + backspace input (it gates
; engine calls on the seat magic). The engine file carries
; its machine's seat address as its load address; the magic
; is verified against the name string and the cur_x pointer
; is re-patched here. The image presets that pointer to
; the shared cur_x cell (2026-12-22), so an explicit manual
; load after boot (R .GTLEDIT / R GTLEDIT) also works; the
; re-patch keeps this image's cur_x authoritative either
; way (cur_y is cur_x + 1 in every machine's data block).
; When .INIT already seated the engine (init separation:
; resident loading is init's job), the seat magic is already
; there: skip the duplicate media load and only re-patch the
; cur_x pointer (init patched the shared cell, this image's
; cur_x is the live one).  The check is the first three
; magic bytes, so the +3 history flag (file 'E', resident
; 1, latches 2/3) does not matter.  No magic, a bad load,
; or a non-engine file all keep the old behaviour exactly:
; load once, verify four bytes, else classic input.  The
; hist_ensure seat audit below is unchanged.
; ---------------------------------------------------------------
gl_boot:
        xor     a
        ld      (GTLED_PTR), a          ; unpublished until
        ld      (GTLED_PTR + 1), a      ; the engine is seated
        ld      b, 3
        call    glb_chk                 ; "GTL" already seated?
        jr      z, glb_patch            ; init seated it already
        ld      hl, gl_name
        call    parse_name              ; NAMEBUF = "GTLEDIT"
        call    SVC_FS_LOAD
        jr      c, gl_hist              ; no engine: classic input
        ld      b, 4
        call    glb_chk                 ; verify "GTLE"
        jr      nz, gl_hist             ; not the engine: ignore it
glb_patch:
        ld      hl, cur_x
        ld      (GTLED_SEAT + 8), hl    ; engine's cur_x pointer
        ld      hl, GTLED_SEAT
        ld      (GTLED_PTR), hl         ; publish the engine
                                        ; base (2026-12-23:
                                        ; GETLIN reaches it
                                        ; through the pointer)
gl_hist:
        IF      DEFINED EMMPOOL
        call    hist_ensure
        ENDIF
        ret
gl_name:
        db      ".GTLEDIT", 0
; glb_chk: B = 3 or 4; zero flag iff the seat starts
; with the first B bytes of "GTLE" (B=3 ignores the
; history-flag byte).  Destroys AF/BC/DE/HL.
glb_chk:
        ld      hl, GTLED_SEAT
        ld      de, gl_name + 1         ; "GTLE" past the dot
glb_mlp:
        ld      a, (de)
        cp      (hl)
        ret     nz
        inc     hl
        inc     de
        djnz    glb_mlp
        ret                             ; zero: resident

        IF      DEFINED EMMPOOL
; ---------------------------------------------------------------
; hist_ensure (command-line history, 2026-12-17): make the
; pool-seat history module .HISTMOD resident and mark the
; GTLEDIT seat flag (+3) 1, so the engine dispatches up /
; down / Enter to it (see gtledit.z80 / histmod.z80). Called
; at boot (gl_boot) and at every prompt: another pool-seat
; module (SCMCORE, CFIO, EDIS, GRAMSV, GWDRV) evicts it, and
; the prompt reload restores history with the lines intact
; in their EMM extent. Silent in every failure state.
; Guards, in order: no engine, no history; already resident,
; just mark; the EMM pool is made resident here at the prompt
; (EPADR reload), never from inside GETLIN - that reload
; would overwrite a running TISH body at 0C600h, so the
; module pauses history while the pool is evicted instead.
; A pool-absent failure latches as flag 3 (cheap resident
; re-check only, so a data disk is not seeked every prompt;
; history resumes when the pool is loaded again, e.g. by Z).
; A previous load failure latches (flag 2) so a
; data disk without .HISTMOD is not seeked at every prompt
; (swap back to a system disk and reboot to retry); live
; resident stages (HOOKSV/JCON/IME/RMM bodies in the pool,
; hook_pool_live) and an initialised main-memory pool
; ("TMEM" directory at 09000h) are never overwritten - the
; check repeats at the next prompt, so history starts once
; they are turned off.  Seat audit 2026-12-19: the same
; holds for a known pool-seat resident (pool header
; version 1 at 0901dh: SCMCORE definitions, an open CFIO,
; EDIS, GRAMSV, GWDRV) and for a RAMDISK backed by the
; pool itself (rd_back 1 = MM chain, 2 = GRAM composite
; segment B) - the automatic prompt reload must not be
; the load that destroys them; history simply pauses
; until the seat is free again.
; ---------------------------------------------------------------
hist_ensure:
        xor     a
        ld      (GTLED_INHIBIT), a      ; prompt: history
                                        ; inhibit ends here
        ld      ix, (GTLED_PTR)         ; engine header via
        ld      a, (ix)                 ; the published base
        cp      'G'
        ret     nz                      ; no engine: no history
        call    he_magic                ; module magic "HIS"?
        jr      nz, he_load
        jr      he_mark                 ; resident: mark + pool
he_load:
        ld      ix, (GTLED_PTR)
        ld      a, (ix + 3)
        cp      2
        ret     z                       ; load failed before: latch
        call    hook_pool_live          ; live resident stages?
        ret     c                       ; yes: never overwrite
        ld      hl, (09000h)            ; main-memory pool live?
        ld      de, 'T' + 'M' * 256
        or      a
        sbc     hl, de
        jr      nz, he_guard
        ld      hl, (09002h)
        ld      de, 'E' + 'M' * 256
        or      a
        sbc     hl, de
        ret     z                       ; "TMEM": pool directory
he_guard:
        ld      a, (rd_back)            ; RAMDISK on the pool?
        or      a
        ret     nz                      ; MM chain / composite B
        ld      a, (0901dh)             ; pool header version
        dec     a
        ret     z                       ; known resident: pause
he_go:
        ld      hl, he_name
        call    parse_name              ; NAMEBUF = "HISTMOD"
        call    SVC_FS_LOAD             ; to its recorded 09000h
        jr      c, he_fail
        call    he_magic                ; verify the magic
        jr      nz, he_fail
he_mark:
        ld      ix, (GTLED_PTR)
        ld      a, (ix + 3)
        cp      3
        jr      z, he_poolck            ; pool absent latch:
                                        ; cheap resident check
                                        ; only, no EPADR retry
        ld      a, 1                    ; mark the header, then
        ld      (ix + 3), a             ; make the EMM pool
        call    C_EPADR                 ; resident (reloads
        ret     nc                      ; EPOOL if FS2MOD
        ld      ix, (GTLED_PTR)         ; evicted it; the module
        ld      a, 3                    ; never reloads it from
        ld      (ix + 3), a             ; inside GETLIN, where
        ret                             ; inside GETLIN, where
                                        ; TISH may be running)
he_poolck:
        ld      a, (0d000h)             ; EPOOL seat version
        dec     a
        ret     nz
        ld      a, (0ec40h)             ; EP_STATE magic "EP"
        cp      'E'
        ret     nz
        ld      a, (0ec41h)
        cp      'P'
        ret     nz
        ld      ix, (GTLED_PTR)
        ld      a, 1                    ; pool is back (Z etc.)
        ld      (ix + 3), a
        ret
he_fail:
        ld      ix, (GTLED_PTR)
        ld      a, 2                    ; latch: no prompt retry
        ld      (ix + 3), a
        ret
he_name:
        db      ".HISTMOD", 0
; he_magic: zero flag iff the pool seat starts with the
; HISTMOD magic "HIS" at +3.  Destroys AF/DE/HL.
he_magic:
        ld      hl, (09003h)
        ld      de, 'H' + 'I' * 256
        or      a
        sbc     hl, de
        ret     nz
        ld      a, (09005h)
        cp      'S'
        ret
        ENDIF
