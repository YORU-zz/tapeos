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
; TMSH TOS specification (2026-12-21): the pool starts
; at size 0 and auto-grows on demand (poolgrow.inc);
; N I is abolished and resident execution moved to
; G name (cg_name below), so N R is abolished too.
;   N            list resident images + free blocks
;                (size 0 lists as MEMORY 0000 BLOCKS)
;   N S name a l store memory a..a+l-1 under name
;                (grows the pool to fit, exactly)
;   N W name a   write the image back to address a
;                without running it (roadmap 147). The
;                recorded load address is not changed.
;   N F name     free the image, compact the pool and
;                return the tail blocks to MM0:
;   N I / N R    abolished: explicit guidance message
; ---------------------------------------------------------------
cmd_mem:
        call    skip_sp
        ld      a, (hl)
        or      a
        jr      z, cmn_list
        call    upcase
        cp      'I'
        jr      z, cmn_no_i
        cp      'R'
        jr      z, cmn_no_r
        ld      (mm_sub), a             ; S / W / F all take
        inc     hl                      ; a name argument
        call    skip_sp
        call    parse_name
        jp      c, err_exit
        ld      a, (mm_sub)
        cp      'S'
        jp      z, cmn_store
        cp      'W'
        jp      z, cmn_write
        cp      'F'
        jp      z, cmn_free
        jp      err_exit
cmn_no_i:
        ld      hl, msg_no_ni
        jp      cmn_msg
cmn_no_r:
        ld      hl, msg_no_nr
cmn_msg:
        call    C_PRTMSG
        jp      shell_loop

cmn_list:
        call    C_MDIR                  ; live pool?
        jr      nc, cmn_list_go
        ld      hl, 0                   ; size 0 is a state,
        jp      cmn_tail                ; not an error
cmn_list_go:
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
        ldir                            ; the first space);
        push    hl                      ; hl = entry + 10,
        call    prt_name                ; prt_name clobbers hl
        pop     hl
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

; cmn_tail: print "MEMORY " + HEX16(hl) + the shared
; " BLOCKS (X256 BYTES)" suffix and return to the shell.
; Used by N (list).
cmn_tail:
        push    hl
        ld      hl, msg_mmpre
        call    C_PRTMSG
        pop     hl
        call    C_HEX16
        ld      hl, msg_rdsuf
        call    C_PRTMSG
        jp      shell_loop

cmn_store:                              ; name in NAMEBUF
        call    skip_sp
        call    parse_hex               ; de = address
        jp      c, err_exit
        ld      (mm_src), de            ; scratch (IOCS idle)
        call    skip_sp
        call    parse_hex               ; de = length
        jp      c, err_exit
        ld      a, d
        or      e
        jp      z, err_exit             ; length 0
        ld      (cmn_len), de
        ; pre-checks so a refused store does not grow
        ; the pool first: duplicate name / directory full
        call    pg_tmem
        jr      nz, cmn_grow
        ld      hl, NAMEBUF
        call    SVC_MM_FIND
        jp      nc, err_exit            ; duplicate name
        ld      hl, MEMDIR + 16
        ld      b, 8
cmn_dirck:
        ld      a, (hl)
        or      a
        jr      z, cmn_grow             ; a free slot exists
        ld      de, 16
        add     hl, de
        djnz    cmn_dirck
        jp      err_exit                ; directory full
cmn_grow:
        ld      hl, (cmn_len)           ; need = ceil(len/256)
        dec     hl
        ld      a, h
        inc     a
        call    pg_ensure               ; auto-grow (exact)
        jr      c, cmn_nogrow
        ld      bc, (cmn_len)
        ld      de, (mm_src)
        ld      hl, NAMEBUF
        call    C_MSTORE
        jp      c, err_exit
        call    prt_name
        ld      hl, msg_fdsave          ; " SAVED"
        call    C_PRTMSG
        jp      shell_loop
cmn_nogrow:
        ld      hl, msg_nogrow
        jp      cmn_msg
cmn_len:
        dw      0

cmn_free:                               ; name in NAMEBUF
        ld      hl, NAMEBUF
        call    C_MFREE
        jp      c, err_exit
        call    pg_shrink              ; compact + return
        jp      shell_loop              ; tail to MM0:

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
        ld      hl, (mm_tgt)            ; HL = the entry address
                                        ; (the old N R
                                        ; convention, roadmap
                                        ; 147: the module reads
                                        ; its own load address
                                        ; from HL)
        ld      de, (cg_args)           ; G name argument text
        call    SVC_EXEC_ADDR           ; launch; the target's
                                        ; RET returns to the front
                                        ; (single image) or to the
                                        ; nucleus restore entry
                                        ; (separated, roadmap 163-S2)
        jp      shell_loop

; ---------------------------------------------------------------
; cg_name: G name [args...] (hl = token start, cmd_core
; dispatch). Pool image first, MM0: index entry second
; (name collision: the pool wins). An optional MM0:
; prefix forces the MM0: side. Pool execution copies
; the image to its recorded address and calls it with
; HL = entry (the old N R convention) and the argument
; text after the name. MM0: execution is in place at
; the entry's start page (flat / RREL form); a TOSR
; image runs only at its origin page (entry offset
; applied) - off-origin TOSR is refused explicitly and
; DDMAP exec (SYS: copy + relocation) is the route,
; the stated empty cell of this command. The MM0:
; refcount is held across the run.
; ---------------------------------------------------------------
cg_name:
        push    hl
        ld      de, pin_w_mm0
        call    pin_prefix              ; optional MM0:
        jr      c, cg_plain
        pop     de                      ; discard saved ptr
        ld      a, 1
        ld      (cg_force), a
        jr      cg_parse
cg_plain:
        pop     hl
        xor     a
        ld      (cg_force), a
cg_parse:
        call    parse_name              ; NAMEBUF, hl past it
        jp      c, err_exit
        call    skip_sp
        ld      (cg_args), hl           ; argument text
        ld      a, (cg_force)
        or      a
        jr      nz, cg_mm0
        call    pg_tmem
        jr      nz, cg_mm0              ; no pool: MM0: side
        ld      hl, NAMEBUF
        call    SVC_MM_FIND
        jr      c, cg_mm0               ; not in pool: MM0:
        ld      a, 'G'
        ld      (mm_sub), a
        jp      cmn_run                 ; copy + call (above)
cg_mm0:
        call    pin_meta_ok
        jp      c, cg_absent
        call    pin_find
        jp      c, cg_absent
        ld      (pin_ent), hl
        ld      de, 14
        add     hl, de                  ; flags
        ld      a, (hl)
        and     2 + 16                  ; SYS / reservation
        jp      nz, cmd_mdel_reserved   ; shared refusal
        ld      hl, (pin_ent)
        ld      de, 10
        add     hl, de
        ld      a, (hl)                 ; start page
        ld      (cg_home + 1), a
        xor     a
        ld      (cg_home), a
        inc     hl
        inc     hl                      ; +12 size
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      (cg_size), de
        ; TOSR trailer check (in place, no copy)
        ld      hl, (cg_home)
        ld      (cg_entry), hl          ; flat entry default
        ld      hl, (cg_size)
        ld      de, 32
        or      a
        sbc     hl, de
        jr      c, cg_run               ; too small: flat
        ld      hl, (cg_home)
        ld      de, (cg_size)
        add     hl, de
        ld      de, 0 - 16
        add     hl, de                  ; trailer
        ld      (cg_trl), hl
        ld      a, (hl)
        cp      'T'
        jr      nz, cg_run
        inc     hl
        ld      a, (hl)
        cp      'R'
        jr      nz, cg_run
        inc     hl
        ld      a, (hl)
        cp      1
        jr      nz, cg_run
        ; body + bitmap + 16 must equal size, no ext refs
        ld      hl, (cg_trl)
        ld      de, 8
        add     hl, de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      (cg_body), de
        inc     hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)                 ; de = bitmap bytes
        inc     hl
        ld      a, (hl)
        inc     hl
        or      (hl)
        jr      nz, cg_off              ; ext refs: refuse
        ld      hl, (cg_body)
        add     hl, de
        ld      de, 16
        add     hl, de
        ld      de, (cg_size)
        or      a
        sbc     hl, de
        jr      nz, cg_run              ; size mismatch: flat
        ; TOSR confirmed: origin page must be the home page
        ld      hl, (cg_trl)
        ld      de, 4
        add     hl, de
        ld      a, (cg_home + 1)
        cp      (hl)
        jr      nz, cg_off              ; off origin: refuse
        inc     hl                      ; +5 entry offset
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      hl, (cg_home)
        add     hl, de
        ld      (cg_entry), hl
cg_run:
        ld      hl, (pin_ent)
        ld      de, 16
        add     hl, de                  ; refcount
        inc     (hl)
        ld      hl, (cg_entry)
        ld      de, (cg_args)
        call    SVC_EXEC_ADDR
        ld      hl, (pin_ent)
        ld      de, 16
        add     hl, de
        ld      a, (hl)
        or      a
        jr      z, cg_done
        dec     (hl)
cg_done:
        jp      shell_loop
cg_absent:
        ld      hl, pin_msg_absent
        jp      cmn_msg
cg_off:
        ld      hl, msg_tosr_off
        jp      cmn_msg
cg_force: db    0
cg_args:  dw    0
cg_home:  dw    0
cg_size:  dw    0
cg_entry: dw    0
cg_trl:   dw    0
cg_body:  dw    0

; front messages (moved here with the N command)
msg_mmpre:
        db      "MEMORY ", 0
msg_no_ni:
        db      "N I REMOVED - POOL AUTO-GROWS", 13, 10, 0
msg_no_nr:
        db      "N R REMOVED - USE G NAME", 13, 10, 0
msg_nogrow:
        db      "POOL CANNOT GROW", 13, 10, 0
msg_tosr_off:
        db      "TOSR OFF ORIGIN - DDMAP EXEC", 13, 10, 0

PG_FULL equ     1                       ; compact + shrink
        include "src/poolgrow.inc"
