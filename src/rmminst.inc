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
; Ledger migration (2026-12-19, inventory B5): an
; includer that defines INST_DD = 1 (RMM / BLINK /
; KEYMON) installs into the dd-mmap MM0: ledger
; instead when a live v3 ledger exists: a resident
; entry (kind 1) with a fixed INST_BLOCKS seat in
; the low free zone (0x0700-0x19FF, below the
; kernel, outside every program-load and pool-seat
; overwrite), pin flag set (no swap), so the load /
; work seat is ledger-accounted like an install.
; A live TMEM body is migrated (state copied,
; patches re-relocated, TMEM area freed); a ledger
; entry with matching magic is reused in place, a
; cleanup-reported entry is reinstalled fresh, and
; a zombie / foreign-kind / undersized entry is a
; defined refusal (7 / 11).  No live ledger, a full
; directory or no low-zone run degrades to the TMEM
; form below (the last with a printed note), so the
; bootstrap order (pool, RMM, BLINK before any
; DDMAP INIT) keeps working unchanged.  Other
; includers (HOOKSV / JCON / IME / HDDRV / MMLDRV /
; SEDRV) keep the TMEM form: their seats and hook
; operands are pool-shaped and out of B5 scope.
; Reference holds (acquire = movement prohibition)
; are taken by the mains: RMM while POLLVEC is
; armed, a module while registered; inst_hold /
; inst_unhold are the pair.  Final removal of the
; ledger form is stop / off, then DDMAP cleanup +
; del; of the pool form, stop / off, then N F.
;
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

        IF      NOT DEFINED INST_DD
INST_DD         equ     0
        ENDIF

C_CONOUT        equ     IOCS_BASE + 3 * 2
C_PRTMSG        equ     IOCS_BASE + 3 * 3
C_CRLF          equ     IOCS_BASE + 3 * 4
C_HEX16         equ     IOCS_BASE + 3 * 9
POLLVEC         equ     0e353h          ; spec 2.9 seat (X1)

; inst_ensure: -> HL = resident body base, carry clear.
; Carry set + A = error code (1 = no name service,
; 8 = MM pool not initialised, others spec 2.7).
inst_ensure:
        IF      INST_DD
        xor     a
        ld      (inst_home), a
        ld      (inst_migrated), a
        ld      a, 2
        ld      (inst_vkind), a
        xor     a
        ld      (inst_vgen), a
        call    inst_dd_live
        jp      z, inst_dd_ensure
        ENDIF
inst_tmem_ensure:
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
        ld      (inst_src), hl
        ld      hl, inst_body_end - inst_body
        ld      (inst_clen), hl
        ld      hl, (inst_base)
        ld      de, inst_body
        or      a
        sbc     hl, de
        ld      (inst_delta), hl        ; base - assembled addr
        call    inst_copy_patch
        call    inst_vector_publish
        ld      hl, (inst_base)
        or      a
        ret

; inst_copy_patch: copy (inst_clen) bytes from
; (inst_src) to (inst_base), then add (inst_delta)
; to every patch-table operand in the copy.
inst_copy_patch:
        ld      hl, (inst_src)
        ld      de, (inst_base)
        ld      bc, (inst_clen)
        ldir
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
        ld      a, (inst_vgen)
        ld      (hl), a                 ; generation
        inc     hl
        ld      a, (inst_vkind)
        ld      (hl), a                 ; kind: 1 ledger / 2 ENSURE
        ei
        ret
inst_ddsig:     db      "DDMM"


        IF      INST_DD
; ---------------------------------------------------------------
; dd-mmap ledger form (B5).  Meta v3 at 01A00h:
; bitmap at +64 (01A40h), directory at +96 (01A60h,
; 20 entries x 20B: name10 start size flags kind
; ref gen load).  The seat is INST_BLOCKS contiguous
; blocks in the low free zone 07h-19h, allocated
; top-down like a pinned install, entry kind 1
; (resident) with the pin flag.
; ---------------------------------------------------------------

; inst_dd_live: Z iff a v3 MM0: ledger is live.
inst_dd_live:
        ld      hl, 01a00h
        ld      de, inst_ddsig
        ld      b, 4
idd_live_lp:
        ld      a, (de)
        cp      (hl)
        ret     nz
        inc     hl
        inc     de
        djnz    idd_live_lp
        ld      a, (01a04h)             ; meta version
        cp      3
        ret

; inst_dd_find: -> HL = entry, carry clear; absent:
; carry set and (inst_empty) = first free slot or 0.
inst_dd_find:
        ld      hl, 0
        ld      (inst_empty), hl
        ld      hl, 01a60h
        ld      b, 20
idd_f_lp:
        ld      a, (hl)
        or      a
        jr      z, idd_f_empty
        push    bc
        push    hl
        ld      de, inst_name
        ld      b, 10
idd_f_cmp:
        ld      a, (de)
        cp      (hl)
        jr      nz, idd_f_miss
        inc     hl
        inc     de
        djnz    idd_f_cmp
        pop     hl
        pop     bc
        or      a
        ret
idd_f_miss:
        pop     hl
        pop     bc
        jr      idd_f_next
idd_f_empty:
        push    hl
        ld      hl, (inst_empty)
        ld      a, h
        or      l
        pop     hl
        jr      nz, idd_f_next
        ld      (inst_empty), hl
idd_f_next:
        ld      de, 20
        add     hl, de
        djnz    idd_f_lp
        scf
        ret

inst_dd_ensure:
        call    inst_dd_find
        jp      c, idd_new
        ld      (inst_ent), hl
        ld      de, 15
        add     hl, de                  ; +15 kind
        ld      a, (hl)
        cp      1                       ; resident only
        jr      nz, idd_refuse7
        dec     hl                      ; +14 flags
        ld      a, (hl)
        ld      (inst_flags), a
        and     8 + 16                  ; zombie / reservation
        jr      nz, idd_refuse7
        ld      hl, (inst_ent)
        ld      de, 12
        add     hl, de                  ; +12 size (bytes)
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      a, e
        or      a
        ld      a, d
        jr      z, idd_sz
        inc     a                       ; blocks, rounded up
idd_sz:
        cp      INST_BLOCKS
        jr      c, idd_refuse11
        ld      hl, (inst_ent)
        ld      de, 10
        add     hl, de                  ; +10 start block
        ld      a, (hl)
        ld      h, a
        ld      l, 0
        ld      (inst_base), hl
        ld      a, 1
        ld      (inst_home), a
        ld      (inst_vkind), a
        ld      hl, (inst_ent)
        ld      de, 17
        add     hl, de                  ; +17 generation
        ld      a, (hl)
        ld      (inst_vgen), a
        ld      a, (inst_flags)
        and     128                     ; cleanup reported?
        jr      nz, idd_reinstall
        ld      hl, (inst_base)         ; magic match keeps
        ld      de, inst_magic          ; body and state
        ld      b, 3
idd_magic:
        ld      a, (de)
        cp      (hl)
        jp      nz, idd_fresh_inplace
        inc     hl
        inc     de
        djnz    idd_magic
        call    inst_vector_publish
        ld      hl, (inst_base)
        or      a
        ret
idd_reinstall:
        ld      hl, (inst_ent)
        ld      de, 16
        add     hl, de                  ; +16 refcount
        ld      a, (hl)
        or      a
        jr      nz, idd_refuse7         ; still held
        dec     hl
        dec     hl                      ; +14 flags
        ld      a, (hl)
        and     07fh                    ; clear cleanup flag
        ld      (hl), a
        ld      hl, (inst_ent)
        ld      de, 17
        add     hl, de
        inc     (hl)                    ; generation++
        ld      a, (hl)
        ld      (inst_vgen), a
        jr      idd_fresh_inplace
idd_refuse7:
        ld      a, 7
        scf
        ret
idd_refuse11:
        ld      a, 11
        scf
        ret
idd_fresh_inplace:
        call    inst_dd_zero_seat
        ld      hl, inst_body
        ld      (inst_src), hl
        ld      hl, inst_body_end - inst_body
        ld      (inst_clen), hl
        ld      hl, (inst_base)
        ld      de, inst_body
        or      a
        sbc     hl, de
        ld      (inst_delta), hl
        call    inst_copy_patch
        call    inst_vector_publish
        ld      hl, (inst_base)
        or      a
        ret

idd_new:
        ld      hl, (inst_empty)
        ld      a, h
        or      l
        jp      z, idd_fallback         ; directory full
        call    inst_dd_alloc           ; a = start block
        jp      c, idd_fallback         ; no low-zone run
        ld      (inst_blk), a
        ld      h, a
        ld      l, 0
        ld      (inst_base), hl
        di                              ; entry creation is
        ld      hl, inst_name           ; one ledger act
        ld      de, (inst_empty)
        ld      bc, 10
        ldir                            ; name, de = +10
        ld      a, (inst_blk)
        ld      (de), a
        inc     de
        xor     a
        ld      (de), a                 ; start block
        inc     de
        ld      (de), a                 ; size low
        inc     de
        ld      a, INST_BLOCKS
        ld      (de), a                 ; size high (blocks)
        inc     de
        ld      a, 1
        ld      (de), a                 ; flags: pin
        inc     de
        ld      (de), a                 ; kind: resident
        inc     de
        xor     a
        ld      (de), a                 ; refcount
        inc     de
        ld      (de), a                 ; generation
        inc     de
        ld      hl, (inst_base)
        ld      a, l
        ld      (de), a
        inc     de
        ld      a, h
        ld      (de), a                 ; recorded load = base
        ei
        ld      hl, (inst_empty)
        ld      (inst_ent), hl
        ld      a, 1
        ld      (inst_home), a
        ld      (inst_vkind), a
        xor     a
        ld      (inst_vgen), a
        ; live TMEM body to migrate?
        ld      hl, inst_name
        xor     a                       ; kind 0: MM pool
        call    nm_find                 ; hl = old base
        jp      c, idd_fresh_inplace
        ld      a, e                    ; de = blocks
        cp      INST_BLOCKS
        jp      c, idd_fresh_inplace
        ld      (inst_oldbase), hl
        ld      de, inst_magic
        ld      b, 3
idd_mig_magic:
        ld      a, (de)
        cp      (hl)
        jp      nz, idd_fresh_inplace
        inc     hl
        inc     de
        djnz    idd_mig_magic
        ld      a, 1
        ld      (inst_migrated), a
        ld      hl, (inst_oldbase)
        ld      (inst_src), hl
        ld      hl, INST_BLOCKS * 256
        ld      (inst_clen), hl
        ld      hl, (inst_base)
        ld      de, (inst_oldbase)
        or      a
        sbc     hl, de
        ld      (inst_delta), hl        ; new - old
        call    inst_copy_patch
        ld      hl, (inst_oldbase)
        call    inst_vector_clear       ; stale ENSURE slot
        call    inst_vector_publish
        ld      hl, inst_name
        xor     a
        call    nm_free                 ; TMEM area retired
        ld      hl, (inst_base)
        or      a
        ret
idd_fallback:
        ld      hl, msg_instddfull
        call    C_PRTMSG
        jp      inst_tmem_ensure

; inst_dd_zero_seat: zero the INST_BLOCKS seat.
inst_dd_zero_seat:
        ld      hl, (inst_base)
        ld      (hl), 0
        ld      d, h
        ld      e, l
        inc     de
        ld      bc, INST_BLOCKS * 256 - 1
        ldir
        ret

; inst_dd_alloc: topmost free run of INST_BLOCKS in
; the low zone 07h-19h, bits marked.  -> A = start
; block, carry clear; carry set = no run.
inst_dd_alloc:
        ld      a, 019h
        ld      (inst_blk), a           ; top candidate
idd_al_lp:
        ld      a, (inst_blk)
        sub     INST_BLOCKS - 1
        cp      07h
        jr      c, idd_al_fail          ; start below zone
        ld      (inst_scan), a
        ld      b, INST_BLOCKS
idd_al_chk:
        ld      a, (inst_scan)
        call    inst_dd_used
        jr      nz, idd_al_next
        ld      hl, inst_scan
        inc     (hl)
        djnz    idd_al_chk
        ld      a, (inst_blk)
        sub     INST_BLOCKS - 1
        ld      (inst_scan), a
        ld      b, INST_BLOCKS
idd_al_mark:
        ld      a, (inst_scan)
        call    inst_dd_mark
        ld      hl, inst_scan
        inc     (hl)
        djnz    idd_al_mark
        ld      a, (inst_blk)
        sub     INST_BLOCKS - 1
        or      a
        ret
idd_al_next:
        ld      hl, inst_blk
        dec     (hl)
        jr      idd_al_lp
idd_al_fail:
        scf
        ret

; inst_dd_bitptr: A = block -> HL = bitmap byte,
; A = bit mask.  Preserves BC.
inst_dd_bitptr:
        push    bc
        ld      c, a
        and     7
        ld      b, a
        ld      a, 1
        jr      z, idd_bp_done
idd_bp_sh:
        add     a, a
        djnz    idd_bp_sh
idd_bp_done:
        push    af
        ld      a, c
        srl     a
        srl     a
        srl     a
        ld      e, a
        ld      d, 0
        ld      hl, 01a40h              ; bitmap (meta + 64)
        add     hl, de
        pop     af
        pop     bc
        ret
inst_dd_used:
        call    inst_dd_bitptr
        and     (hl)                    ; nz = used
        ret
inst_dd_mark:
        call    inst_dd_bitptr
        or      (hl)
        ld      (hl), a
        ret

; inst_vector_clear: HL = base whose vector slot
; (if any) is zeroed.  Ledger-live callers only.
inst_vector_clear:
        ld      e, l
        ld      d, h
        ld      hl, 01a20h              ; vector slots
        ld      b, 8
idd_vc_lp:
        ld      a, (hl)
        cp      e
        jr      nz, idd_vc_next
        inc     hl
        ld      a, (hl)
        cp      d
        dec     hl
        jr      nz, idd_vc_next
        xor     a
        ld      (hl), a
        inc     hl
        ld      (hl), a
        inc     hl
        ld      (hl), a
        inc     hl
        ld      (hl), a
        ret
idd_vc_next:
        push    de
        ld      de, 4
        add     hl, de
        pop     de
        djnz    idd_vc_lp
        ret

; inst_hold / inst_unhold: the acquire pair for
; this installer's ledger entry.  Hold is a no-op
; in pool form; unhold attempts the release either
; way (absence is ignored by the mains).
inst_hold:
        ld      a, (inst_home)
        or      a
        ret     z
        ld      hl, inst_name
        ld      a, NM_KIND_DD
        jp      nm_resolve
inst_unhold:
        ld      hl, inst_name
        ld      a, NM_KIND_DD
        jp      nm_release

msg_instddfull:
        db      "MM0 LEDGER FULL: POOL FORM", 13, 10, 0
        ENDIF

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
inst_src:       dw      0
inst_clen:      dw      0
inst_vkind:     db      2
inst_vgen:      db      0
        IF      INST_DD
inst_home:      db      0               ; 0 pool / 1 ledger
inst_migrated:  db      0
inst_ent:       dw      0
inst_empty:     dw      0
inst_oldbase:   dw      0
inst_blk:       db      0
inst_scan:      db      0
inst_flags:     db      0
        ENDIF
