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
        ld      hl, msg_prompt
        call    C_PRTMSG
        ld      hl, LINEBUF
        ld      b, SCRW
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
        IF      DEFINED HAS_DATE
        cp      'C'
        jp      z, cmd_date
        ENDIF
        ld      hl, msg_err
        call    C_PRTMSG
        jp      shell_loop

        include "src/seq.inc"

cmd_help:
        ld      hl, msg_help
        call    C_PRTMSG
        jp      shell_loop

cmd_ver:
        ld      hl, msg_ver
        call    C_PRTMSG
        jp      shell_loop

err_exit:
        ld      hl, msg_err
        call    C_PRTMSG
        jp      shell_loop


; ---------------------------------------------------------------
; gl_boot (roadmap 175): load the GTLEDIT line-editing engine
; into its work-page seat (GTLED_SEAT) from the current drive,
; once, before the first prompt. Silent on failure - GETLIN
; then stays the classic append + backspace input (it gates
; engine calls on the seat magic). The engine file carries
; its machine's seat address as its load address; the magic
; is verified against the name string and the cur_x pointer
; is patched here, because the position-fixed engine cannot
; name the (relocatable) image's variables itself (cur_y is
; cur_x + 1 in every machine's data block).
; ---------------------------------------------------------------
gl_boot:
        ld      hl, gl_name
        call    parse_name              ; NAMEBUF = "GTLEDIT"
        call    SVC_FS_LOAD
        ret     c                       ; no engine: classic input
        ld      hl, GTLED_SEAT
        ld      de, gl_name             ; "GTLE" is the name's head
        ld      b, 4
glb_vlp:
        ld      a, (de)
        cp      (hl)
        ret     nz                      ; not the engine: ignore it
        inc     hl
        inc     de
        djnz    glb_vlp
        ld      hl, cur_x
        ld      (GTLED_SEAT + 8), hl    ; engine's cur_x pointer
        ret
gl_name:
        db      ".GTLEDIT", 0
