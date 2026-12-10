; cmd_mem.inc - shell command N, memory images (shell front, roadmap 163)
; (X1 classic only; the pool nucleus lives in extiocs_x1.inc).
; Split out of extiocs_x1.inc in roadmap 163-S1: this file is
; the N command's UI (parse arguments, report). It reaches the
; pool nucleus only through the service table (spec 11):
; SVC_MM_FREE / SVC_MM_FIND / SVC_MM_BLK / SVC_MM_FAT, and
; the pool's IOCS seats MINIT / MDIR / MSTORE / MFREE (17-19,
; 27). The directory walk reads the documented pool layout
; (spec 2.5: MEMBASE, 8 entries x 16 bytes at +16, TOSD
; entry format) from the address MDIR returns. The mm_*
; scratch cells it shares with the nucleus (mm_nptr,
; mm_src, mm_ent, mm_b, mm_rem, mm_ptr, mm_tgt, mm_sub)
; are listed in spec 11; the front sets them immediately
; before a service call and never relies on them across one.
; ---------------------------------------------------------------
; Shell command N - memory images (ep.31 shell side)
;   N            list resident images + free blocks
;   N I [n]      initialise the pool (n blocks, hex;
;                default = MEMMAXB). Reformats.
;   N S name a l store memory a..a+l-1 under name
;   N R name     load the image to its recorded address
;                and call it (RET returns, as with G).
;                HL convention (roadmap 147): the image is
;                called with HL = the address it was loaded
;                to (its entry point), so a module can
;                locate itself without stack tricks.
;   N W name a   write the image back to address a
;                without running it (roadmap 147). The
;                recorded load address is not changed.
;   N F name     free the image
; ---------------------------------------------------------------
cmd_mem:
        call    skip_sp
        ld      a, (hl)
        or      a
        jr      z, cmn_list
        call    upcase
        cp      'I'
        jp      z, cmn_init
        ld      (mm_sub), a             ; S / R / F all take
        inc     hl                      ; a name argument
        call    skip_sp
        call    parse_name
        jp      c, err_exit
        ld      a, (mm_sub)
        cp      'S'
        jp      z, cmn_store
        cp      'R'
        jp      z, cmn_run
        cp      'W'
        jp      z, cmn_write
        cp      'F'
        jp      z, cmn_free
        jp      err_exit

cmn_list:
        call    C_MDIR                  ; initialised?
        jp      c, cmn_none
        call    SVC_MM_FREE            ; hl = free blocks
        push    hl
        ld      hl, MEMDIR + 16         ; first entry
        ld      b, 8
cmnl_lp:
        ld      a, (hl)
        or      a
        jr      z, cmnl_next
        push    bc
        ld      de, NAMEBUF             ; print the name via
        ld      bc, 10                  ; prt_name (trims at
        ldir                            ; the first space)
        call    prt_name                ; hl = entry + 10 now
        ld      a, ' '
        call    C_CONOUT
        inc     hl                      ; +12: size
        inc     hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)                 ; de = entry + 13,
        ex      de, hl                  ; hl = size; HEX16
        call    C_HEX16                 ; preserves hl, so
        ld      a, ' '                  ; de keeps the entry
        call    C_CONOUT                ; pointer throughout
        ex      de, hl                  ; hl = entry + 13
        inc     hl                      ; +14: load address
        ld      e, (hl)
        inc     hl
        ld      d, (hl)                 ; de = entry + 15
        ex      de, hl                  ; hl = load address
        call    C_HEX16
        call    C_CRLF
        pop     bc
        ex      de, hl                  ; hl = entry + 15
        inc     hl                      ; next entry
        djnz    cmnl_lp
        jr      cmnl_tail
cmnl_next:
        ld      de, 16
        add     hl, de
        djnz    cmnl_lp
cmnl_tail:
        pop     hl                      ; free blocks
        jr      cmn_tail
cmn_none:
        ld      hl, msg_mmnone
        call    C_PRTMSG
        jp      shell_loop

; cmn_tail: print "MEMORY " + HEX16(hl) + the shared
; " BLOCKS (X256 BYTES)" suffix and return to the shell.
; Used by N (list) and N I.
cmn_tail:
        push    hl
        ld      hl, msg_mmpre
        call    C_PRTMSG
        pop     hl
        call    C_HEX16
        ld      hl, msg_rdsuf
        call    C_PRTMSG
        jp      shell_loop

cmn_init:
        inc     hl                      ; past the subcommand
        call    skip_sp
        call    parse_hex               ; de = blocks
        jr      c, cmni_def
        ex      de, hl                  ; hl = requested
        jr      cmni_go
cmni_def:
        ld      hl, MEMMAXB
cmni_go:
        call    C_MINIT                 ; hl = granted
        jp      c, err_exit
        jr      cmn_tail                ; "MEMORY 0040 BLOCKS..."

cmn_store:                              ; name in NAMEBUF
        call    skip_sp
        call    parse_hex               ; de = address
        jp      c, err_exit
        ld      (mm_src), de            ; scratch (IOCS idle)
        call    skip_sp
        call    parse_hex               ; de = length
        jp      c, err_exit
        ld      b, d
        ld      c, e                    ; bc = length
        ld      de, (mm_src)
        ld      hl, NAMEBUF
        call    C_MSTORE
        jp      c, err_exit
        call    prt_name
        ld      hl, msg_fdsave          ; " SAVED"
        call    C_PRTMSG
        jp      shell_loop

cmn_free:                               ; name in NAMEBUF
        ld      hl, NAMEBUF
        call    C_MFREE
        jp      c, err_exit
        jp      shell_loop

cmn_write:                              ; name in NAMEBUF
        call    skip_sp
        call    parse_hex               ; de = address
        jp      c, err_exit
        ld      (mm_src), de            ; write-back target
                                        ; (scratch; the copy
                                        ; path does not use it)
        ; fall through to the shared find + copy in cmn_run;
        ; mm_sub = 'W' reroutes the destination there and
        ; stops the copy path before the call.

cmn_run:                                ; name in NAMEBUF
        call    C_MDIR                  ; initialised?
        jp      c, err_exit
        ld      hl, NAMEBUF
        call    SVC_MM_FIND
        jp      c, err_exit
        ld      (mm_ent), hl
        ld      de, 10
        add     hl, de
        ld      a, (hl)                 ; start block
        ld      (mm_b), a
        inc     hl
        inc     hl                      ; +12: size
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      (mm_rem), de            ; bytes to copy
        inc     hl                      ; +14: load address
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      (mm_ptr), de            ; destination pointer
        ld      (mm_tgt), de            ; and the jump target
        ld      a, (mm_sub)             ; N W: the destination
        cp      'W'                     ; is the given address,
        jr      nz, cmnr_dst            ; not the recorded one
        ld      de, (mm_src)
        ld      (mm_ptr), de
        ld      (mm_tgt), de
cmnr_dst:
cmnr_lp:
        ld      hl, (mm_rem)
        ld      a, h
        or      a
        jr      nz, cmnr_full
        ld      b, h                    ; b = 0 (h is 0 here)
        ld      c, l
        jr      cmnr_cp
cmnr_full:
        ld      bc, 256
cmnr_cp:
        push    bc
        ld      a, (mm_b)
        call    SVC_MM_BLK              ; hl = source block
        ld      de, (mm_ptr)
        ldir
        ld      (mm_ptr), de
        pop     bc
        ld      hl, (mm_rem)
        or      a
        sbc     hl, bc
        ld      (mm_rem), hl
        ld      a, h
        or      l
        jr      z, cmnr_go
        ld      a, (mm_b)
        call    SVC_MM_FAT               ; hl = FAT value
        ld      a, h
        cp      080h
        jp      nz, err_exit            ; not a link: the
        ld      a, l                    ; chain is too short
        ld      (mm_b), a
        jr      cmnr_lp
cmnr_go:
        ld      a, (mm_sub)             ; N W stops here: the
        cp      'W'                     ; image is written back,
        jp      z, shell_loop           ; not run
        xor     a                       ; n r: no arguments
        ld      (ARGBUF), a             ; (roadmap 82: clear the
                                        ;  buffer, like the G demo)
        ld      hl, (mm_tgt)            ; HL = the entry address
                                        ; (the N R convention,
                                        ; roadmap 147: the module
                                        ; reads its own load
                                        ; address from HL)
        ld      de, ARGBUF              ; empty argument text
        call    SVC_EXEC_ADDR           ; launch; the target's
                                        ; RET returns to the front
                                        ; (single image) or to the
                                        ; nucleus restore entry
                                        ; (separated, roadmap 163-S2)
        jp      shell_loop

; front messages (moved here with the N command)
msg_mmpre:
        db      "MEMORY ", 0
msg_mmnone:
        db      "NO MEMORY POOL", 13, 10, 0
