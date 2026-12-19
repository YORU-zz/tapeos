; rmminst.inc - shared installer body for the resident
; modules (roadmap 104): RMM / BLINK / KEYMON. The
; includer (a TOSD program at 0x4000) defines:
;   IOCS_BASE, INST_BLOCKS (resident body size in
;   256-byte blocks), and labels inst_name (10 bytes, space
;   padded), inst_magic (3 bytes), inst_body /
;   inst_body_end (the resident body), inst_patches
;   (0-terminated words: offsets of absolute call/jp
;   operands inside the body, relocated by the base
;   delta after copying), and includes src/arglib.inc,
;   src/nmlib.inc and src/rmmlib.inc before this file.
;
; Installation follows the roadmap-140 initialisation
; protocol: ENSURE the named MM-pool area; copy the
; body in only when the area was just created or its
; magic does not match, so re-running an installer
; never destroys registrations or module state.
; Updating a body is therefore explicit: stop /
; unregister, free the area (N F name), install again.
; Vector migration (judgement 5): a successful
; install also publishes the body base into the
; dd-mmap vector table (meta v3 at 0x1A00, slots at
; +32, kind 2 = ENSURE resident) when a valid
; DDMAP ledger is live, reusing a slot that already
; holds this base.  No ledger: silently skipped
; (the gate/name form stays canonical there).
; A multi-block body needs its FAT chain contiguous
; (a chain is not linear beyond the first block); a
; fragmented allocation is freed again and reported
; as error 12 (the pool wants re-initialising).

C_CONOUT        equ     IOCS_BASE + 3 * 2
C_PRTMSG        equ     IOCS_BASE + 3 * 3
C_CRLF          equ     IOCS_BASE + 3 * 4
C_HEX16         equ     IOCS_BASE + 3 * 9
POLLVEC         equ     0e353h          ; spec 2.9 seat (X1)

; inst_ensure: -> HL = resident body base, carry clear.
; Carry set + A = error code (1 = no name service,
; 8 = MM pool not initialised, others spec 2.7).
inst_ensure:
        ld      hl, inst_name
        xor     a                       ; kind 0: MM pool
        ld      de, INST_BLOCKS
        call    nm_ensure
        ret     c
        ld      (inst_base), hl
        ld      (inst_created), a
        IF      INST_BLOCKS > 1
        call    inst_contig
        jr      c, ie_frag
        ENDIF
        ld      a, (inst_created)
        or      a
        jr      z, ie_copy              ; just created: install
        ; existed: keep the body (and its state) when the
        ; magic matches, install over it otherwise
        ld      hl, (inst_base)
        ld      de, inst_magic
        ld      b, 3
ie_magic:
        ld      a, (de)
        cp      (hl)
        jr      nz, ie_copy
        inc     hl
        inc     de
        djnz    ie_magic
        call    inst_vector_publish
        ld      hl, (inst_base)
        or      a
        ret
        IF      INST_BLOCKS > 1
ie_frag:
        ld      a, (inst_created)
        or      a
        jr      nz, ie_frag2            ; pre-existing: keep it
        ld      hl, inst_name           ; just created: free the
        xor     a                       ; fragmented chain again
        call    nm_free
ie_frag2:
        ld      a, 12
        scf
        ret

; inst_contig: carry set unless the named area's FAT
; chain is INST_BLOCKS consecutive blocks. Walks the
; documented pool layout (spec 2.5: directory entries
; at MEMBASE+16, FAT at MEMBASE+256).
inst_contig:
        ld      hl, 09010h              ; MEMDIR + 16
        ld      b, 8
ic_loop:
        push    bc
        push    hl
        ld      de, inst_name
        ld      b, 10
ic_cmp:
        ld      a, (de)
        cp      (hl)
        jr      nz, ic_next
        inc     hl
        inc     de
        djnz    ic_cmp
        pop     hl                      ; entry found
        pop     bc
        inc     hl
        inc     hl
        inc     hl
        inc     hl
        inc     hl
        inc     hl
        inc     hl
        inc     hl
        inc     hl
        inc     hl                      ; +10 start block
        ld      a, (hl)                 ; start block (low)
        ld      c, a
        ld      b, INST_BLOCKS - 1
ic_chain:
        ld      h, 091h                 ; MEMFAT page
        add     a, a
        ld      l, a
        ld      e, (hl)
        inc     hl
        ld      d, (hl)                 ; de = FAT[block]
        inc     c
        ld      a, 080h                 ; link = 8000h | next
        cp      d
        jr      nz, ic_bad
        ld      a, e
        cp      c
        jr      nz, ic_bad
        ld      a, c
        djnz    ic_chain
        or      a                       ; carry clear: contiguous
        ret
ic_bad:
        scf
        ret
ic_next:
        pop     hl
        pop     bc
        ld      de, 16
        add     hl, de
        djnz    ic_loop
        scf                             ; not found: treat as bad
        ret
        ENDIF

ie_copy:
        ld      hl, inst_body
        ld      de, (inst_base)
        ld      bc, inst_body_end - inst_body
        ldir
        ; relocate absolute call/jp operands in the copy
        ld      hl, (inst_base)
        ld      de, inst_body
        or      a
        sbc     hl, de
        ld      (inst_delta), hl        ; base - assembled addr
        ld      hl, inst_patches
ie_patch:
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        inc     hl
        ld      a, d
        or      e
        jr      z, ie_patched
        push    hl
        ld      hl, (inst_base)
        add     hl, de                  ; operand address
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        push    hl
        ld      hl, (inst_delta)
        add     hl, de                  ; relocated operand
        ex      de, hl
        pop     hl
        ld      (hl), d
        dec     hl
        ld      (hl), e
        pop     hl
        jr      ie_patch
ie_patched:
        call    inst_vector_publish
        ld      hl, (inst_base)
        or      a
        ret

; inst_vector_publish: publish (inst_base) into
; the dd-mmap vector table when live.  Preserves
; nothing but the stack; callers reload HL.
inst_vector_publish:
        ld      hl, 01a00h
        ld      de, inst_ddsig
        ld      b, 4
ivp_sig:
        ld      a, (de)
        cp      (hl)
        ret     nz
        inc     hl
        inc     de
        djnz    ivp_sig
        ld      a, (01a04h)             ; meta version
        cp      3
        ret     nz
        ld      hl, 01a20h              ; vector slots
        ld      b, 8
ivp_lp:
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        dec     hl
        ld      a, d
        or      e
        jr      z, ivp_take             ; empty slot
        push    hl
        ld      hl, (inst_base)
        or      a
        sbc     hl, de
        pop     hl
        jr      z, ivp_take             ; already ours
        push    de
        ld      de, 4
        add     hl, de
        pop     de
        djnz    ivp_lp
        ret                             ; table full
ivp_take:
        di
        ld      de, (inst_base)
        ld      (hl), e
        inc     hl
        ld      (hl), d
        inc     hl
        ld      (hl), 0                 ; generation
        inc     hl
        ld      (hl), 2                 ; kind: ENSURE
        ei
        ret
inst_ddsig:     db      "DDMM"

; inst_arg_is: HL = expected word (0-terminated,
; uppercase) -> Z set when argv[0] equals it
; (case-insensitive), NZ otherwise (incl. no args).
inst_arg_is:
        ld      (inst_word), hl
        call    get_argc
        or      a
        jr      z, iai_no
        xor     a
        call    arg_nth                 ; hl = argv[0]
        ld      de, (inst_word)
iai_loop:
        ld      a, (de)
        or      a
        jr      z, iai_end
        ld      b, a
        ld      a, (hl)
        call    inst_upcase
        cp      b
        jr      nz, iai_no
        inc     hl
        inc     de
        jr      iai_loop
iai_end:
        ld      a, (hl)
        or      a                       ; z = exact match
        ret
iai_no:
        or      1                       ; nz
        ret

inst_upcase:
        cp      'a'
        ret     c
        cp      'z' + 1
        ret     nc
        sub     020h
        ret

; inst_err: A = error code; print the reason line.
; The caller returns to the shell afterwards.
inst_err:
        cp      1
        jr      z, ie_nosvc
        cp      8
        jr      z, ie_nopool
        cp      12
        jr      z, ie_fragmsg
        push    af
        ld      hl, msg_insterr
        call    C_PRTMSG
        pop     af
        add     a, '0'
        call    C_CONOUT
        jp      C_CRLF
ie_nosvc:
        ld      hl, msg_instnosvc
        jp      C_PRTMSG
ie_nopool:
        ld      hl, msg_instnopool
        jp      C_PRTMSG
ie_fragmsg:
        ld      hl, msg_instfrag
        jp      C_PRTMSG

; inst_ready: HL = base, DE = title message; print
; "<title>READY AT XXXX".
inst_ready:
        push    hl
        ex      de, hl
        call    C_PRTMSG
        ld      hl, msg_instready
        call    C_PRTMSG
        pop     hl
        call    C_HEX16
        jp      C_CRLF

msg_insterr:
        db      "ERR ", 0
msg_instnosvc:
        db      "NO NAME SERVICE", 13, 10, 0
msg_instnopool:
        db      "NO MEMORY POOL (N I FIRST)", 13, 10, 0
msg_instfrag:
        db      "POOL FRAGMENTED (N I FIRST)", 13, 10, 0
msg_instready:
        db      "READY AT ", 0

inst_base:      dw      0
inst_created:   db      0
inst_delta:     dw      0
inst_word:      dw      0
