; nmpool.inc - name-reference service (roadmap 140).
; ---------------------------------------------------------------
; The shell-service-layer name resolver: one interface over
; the two existing name ledgers - the main-memory pool
; directory (spec 2.5, the N command's ledger) and the EMM
; pool name ledger (spec 2.4, the Z command's ledger). The
; ledgers are NOT merged: they have different backing,
; format and owners, and their layouts are documented
; interface that N / Z / I already walk directly. This
; service is the single resolution point programs call, so
; a consumer never hard-codes an address, a page or a
; ledger layout (the generalisation of the IOCS-literal
; ban, spec 2.8).
;
; Reached through IOCS 35 NMADR (the ARGADR / EPADR
; pattern): NMADR returns this table's address in HL and
; the table version in A, or carry + A = 1 when the
; resident module carrying the body was not loaded (the
; defined failure; the caller degrades explicitly). The
; body lives in the EPOOL resident module (0D000h area,
; spare measured 1,350 B at roadmap 140) because the X1
; nucleus has ~73 B free and the shell front is evicted
; by programs; the table interface hides the placement,
; so the body can move (core / RMM) without consumer
; changes. Consequence, recorded: on X1 classic the
; service is present exactly when EPOOL is; other builds
; keep seat 35 as the defined-failure stub. The API
; itself is machine-independent.
;
; Table (version byte, count byte, then words), placed
; immediately after ep_table in emmpool.inc: the nucleus
; stub (nmadr.inc) computes it as ep_table + NM_TAB_OFF
; (machine_x1.inc). The NAMEPOOL build section checks the
; offset in the listing, so the two cannot drift silently.
;
;   0 FIND    HL = name (10 bytes, space padded),
;             A = kind (0 = main-memory pool,
;             1 = EMM pool)
;             -> HL = address / id (kind 0: the recorded
;                load address; kind 1: the head page -
;                payload access goes through the EPADR
;                read/write services), DE = size in
;                256-byte blocks (rounded up).
;   1 ENSURE  HL = name, A = kind, DE = size in blocks.
;             The initialisation protocol primitive: if
;             the name exists, return it (A = 1); if not,
;             allocate it zeroed / fresh (A = 0). Either
;             way HL / DE are as FIND. An existing area
;             smaller than DE is refused (error 11, name
;             mismatch) and left untouched: the two sides
;             disagree about the area, and silently
;             handing back a short area would corrupt
;             the later side. Resolve once at start-up,
;             save HL / DE in the program's work area,
;             and use the saved values afterwards - the
;             resolution cost is paid at initialisation,
;             not on the hot path.
;   2 ALLOC   As ENSURE, but an existing name is an
;             error (5, duplicate). A = 0 on success.
;   3 FREE    HL = name, A = kind. Reserved names are
;             refused (7). A = 0 on success.
;   4 QUERY   -> A = table version, HL = kind mask
;             (bit 0: main-memory pool initialised,
;             bit 1: EMM pool present; bits 3/4 are the
;             reserved FEM / BANKRAM kinds below and
;             read 0 until those services land). Never
;             fails once
;             the table was obtained; lets a program
;             degrade without provoking an error first.
;   5 RESOLVE HL = name, A = kind 2 (dd-mmap MM0:
;             ledger). Resident (entry kind 1) / overlay
;             (2) entries only: resolution and reference
;             acquisition are one act (judgement 8), so
;             the entry refcount is incremented before
;             HL = resident base, DE = size in blocks,
;             B = generation, A = entry kind return.
;             A normal file, a zombie, a cleanup-
;             reported entry or a saturated refcount is
;             refused (7); no live ledger is 8.
;   6 RELEASE The exact pair of RESOLVE: same inputs
;             and returns, refcount decremented (clamped
;             at 0). A zombie reaching 0 is reaped by
;             the next DDMAP release / force.
;
; Errors: carry set + A = code, the EPADR numbering:
;   1 no service   2 bad argument (kind / empty name /
;   size 0)   3 no space   4 ledger full   5 duplicate
;   name   6 not found   7 reserved / refused
;   8 pool not initialised   11 name mismatch (ENSURE
;   size disagreement; name-layer code, like 5).
; A failed ENSURE / ALLOC changes nothing.
; TMSH TOS specification (2026-12-21): the pool starts
; at size 0 and auto-grows on demand, but the grow code
; (poolgrow.inc, ~650 bytes) does not fit this driver
; seat (3988 of 4096 bytes used), so ENSURE kind 0
; still reports 8 (absent) / 3 (full) here and the
; consumer library nmlib.inc grows the pool and
; retries once. Direct NMADR callers keep the errors.
;
; Kind 0 areas made by ENSURE / ALLOC are data areas:
; a zeroed FAT chain whose recorded load address is its
; first block, so the first 256 bytes are directly
; addressable at HL. The chain is not linear beyond the
; first block (spec 2.5); a shared mailbox fits there,
; bulk data belongs in kind 1. G name on such an area would
; call into zeroed data - the same exposure as any data
; image stored with N S; the name is the contract.
; Kind 1 extents made here are owned by the pool user
; "NMSV" and carry the NAMED flag, so page-level free
; refuses them and FREE above is the only release path,
; exactly as with Z.
;
; All entries destroy AF / BC / DE / HL except for the
; documented returns. Included by epool.z80 after
; emmpool.inc; nm_table itself is emitted in emmpool.inc
; right after ep_table (offset contract above).
; ---------------------------------------------------------------

NM_VERSION      equ     1
NM_KIND_MM      equ     0
NM_KIND_EMM     equ     1
; Reserved kinds (pool unification candidates,
; 2026-12-23): 2 = dd-mmap MM0: ledger (RESOLVE /
; RELEASE only, below), 3 = FEM (File Extended
; Memory), 4 = BANKRAM (BR0:).  FIND / ENSURE /
; ALLOC / FREE with kind >= 2 keep refusing with
; error 2 until the owning service lands; the table
; version does not rise for a kind reservation, the
; same entry-addition custom as RESOLVE / RELEASE.
NM_KIND_DDMM    equ     2
NM_KIND_FEM     equ     3
NM_KIND_BANKRAM equ     4

; ---------------------------------------------------------------
; entry 4: QUERY
; ---------------------------------------------------------------
nm_query:
        call    ep_ckinit
        ret     c
        call    nm_mm_ck                ; destroys HL
        ld      l, 2                    ; EMM present
        jr      c, nmq_done
        ld      l, 3                    ; + MM initialised
nmq_done:
        ld      h, 0
        ld      a, NM_VERSION
        or      a
        ret

; ---------------------------------------------------------------
; entry 0: FIND
; ---------------------------------------------------------------
nm_find:
        ld      (nm_name), hl
        ld      (nm_kind), a
        call    nm_val
        ret     c
        ld      a, (nm_kind)
        or      a
        jr      z, nm_mm_findr
        call    nm_em_find
        ret     c
        jp      nm_em_ret
nm_mm_findr:
        call    nm_mm_find
        ret     c
        jp      nm_mm_ret

; ---------------------------------------------------------------
; entries 1 / 2: ENSURE / ALLOC
; ---------------------------------------------------------------
nm_ensure:
        ld      (nm_kind), a
        xor     a
        jr      nm_ens0
nm_alloc:
        ld      (nm_kind), a
        ld      a, 1
nm_ens0:
        ld      (nm_strict), a
        ld      (nm_name), hl
        ld      (nm_size), de
        call    nm_val
        ret     c
        ld      hl, (nm_size)
        ld      a, h
        or      l
        jr      z, nm_bad               ; size 0
        ld      a, (nm_kind)
        or      a
        jp      z, nm_mm_ens
        jp      nm_em_ens
nm_bad:
        ld      a, 2
        scf
        ret

; ---------------------------------------------------------------
; entry 3: FREE
; ---------------------------------------------------------------
nm_free:
        ld      (nm_name), hl
        ld      (nm_kind), a
        call    nm_val
        ret     c
        ld      a, (nm_kind)
        or      a
        jp      z, nm_mm_free
        jp      nm_em_free

; nm_val: kind <= 1 and name not empty (first byte not
; 0 / space). Carry + A = 2 on refusal.
nm_val:
        ld      a, (nm_kind)
        cp      2
        jr      nc, nm_bad
nm_val_name:                            ; name check only (kind 2)
        ld      hl, (nm_name)
        ld      a, (hl)
        or      a
        jr      z, nm_bad
        cp      ' '
        jr      z, nm_bad
        or      a
        ret

; nm_cmp10: HL = ledger entry, name at (nm_name).
; Carry clear iff the 10 name bytes match. HL kept.
nm_cmp10:
        push    hl
        push    bc
        ld      de, (nm_name)
        ld      b, 10
nmc_lp:
        ld      a, (de)
        cp      (hl)
        jr      nz, nmc_no
        inc     hl
        inc     de
        djnz    nmc_lp
        or      a
        jr      nmc_out
nmc_no:
        scf
nmc_out:
        pop     bc
        pop     hl
        ret

; ---------------------------------------------------------------
; kind 0: main-memory pool (spec 2.5 directory walk; the
; same documented layout the N command reads)
; ---------------------------------------------------------------

; nm_mm_ck: carry + A = 8 unless the pool directory
; carries the "TMEM" magic. HL destroyed.
nm_mm_ck:
        ld      hl, (MEMDIR)            ; "TM"
        ld      de, 04d54h
        or      a
        sbc     hl, de
        jr      nz, nmm_no
        ld      hl, (MEMDIR + 2)        ; "EM"
        ld      de, 04d45h
        or      a
        sbc     hl, de
        ret     z
nmm_no:
        ld      a, 8
        scf
        ret

; nm_mm_find: -> (nm_ent) = entry, carry clear; or carry
; + A = 6 / 8, with (nm_empty) = first free entry or 0.
nm_mm_find:
        call    nm_mm_ck
        ret     c
        ld      hl, 0
        ld      (nm_empty), hl
        ld      hl, MEMDIR + 16
        ld      b, 8
nmmf_lp:
        ld      a, (hl)
        or      a
        jr      z, nmmf_e
        push    bc
        push    hl
        call    nm_cmp10
        pop     hl
        pop     bc
        jr      nc, nmmf_hit
        jr      nmmf_n
nmmf_e:
        push    hl
        ld      hl, (nm_empty)
        ld      a, h
        or      l
        pop     hl
        jr      nz, nmmf_n
        ld      (nm_empty), hl
nmmf_n:
        ld      de, 16
        add     hl, de
        djnz    nmmf_lp
        ld      a, 6
        scf
        ret
nmmf_hit:
        ld      (nm_ent), hl
        or      a
        ret

; nm_mm_ret: (nm_ent) -> HL = load address, DE = blocks.
nm_mm_ret:
        ld      hl, (nm_ent)
        ld      de, 12
        add     hl, de                  ; +12 size (bytes)
        ld      e, (hl)
        inc     hl
        ld      d, (hl)                 ; de = bytes
        ld      a, e
        or      a
        ld      e, d
        ld      d, 0                    ; de = bytes >> 8
        jr      z, nmmr_1
        inc     de                      ; round up
nmmr_1:
        push    de
        inc     hl                      ; +14 load address
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ex      de, hl
        pop     de
        xor     a                       ; A = 0: found
        ret

nm_mm_ens:
        call    nm_mm_find
        jp      nc, nmme_have
        cp      6
        jr      z, nmme_alloc
        scf                             ; 8: not initialised
        ret                             ; (cp ate the carry;
                                        ; size-0 pool exposed
                                        ; it, 2026-12-21)
nmme_alloc:
        ; ---- allocate a zeroed chain ----
        ld      hl, (nm_empty)
        ld      a, h
        or      l
        jp      z, nmme_full4
        ld      hl, (nm_size)
        ld      a, h
        or      a
        jp      nz, nmme_full3          ; > 255 blocks never
                                        ; fits a 64-block pool
        ld      a, l
        ld      (nm_need), a
        call    nm_mm_freecnt           ; hl = free blocks
        ld      de, (nm_size)
        or      a
        sbc     hl, de
        jp      c, nmme_full3
        ld      a, 0ffh
        ld      (nm_prev), a
nmme_al:
        call    nm_mm_alloc1            ; a = block (marked)
        jp      c, nmme_full3           ; cannot happen:
                                        ; counted above
        ld      (nm_b), a
        ld      a, (nm_prev)
        inc     a
        jr      z, nmme_first
        dec     a                       ; previous block
        add     a, a
        ld      l, a
        ld      h, MEMFAT / 256         ; hl = &FAT[prev]
        ld      a, (nm_b)
        ld      (hl), a
        inc     hl
        ld      (hl), 080h              ; class mark | next
        jr      nmme_zero
nmme_first:
        ld      a, (nm_b)
        ld      (nm_first), a
nmme_zero:
        ld      a, (nm_b)
        add     a, MEMBASE / 256
        ld      h, a
        ld      l, 0
        ld      (hl), 0                 ; zero the block
        ld      d, h
        ld      e, 1
        ld      bc, 255
        ldir
        ld      a, (nm_b)
        ld      (nm_prev), a
        ld      a, (nm_need)
        dec     a
        ld      (nm_need), a
        jr      nz, nmme_al
        ; ---- fill the directory entry ----
        ld      hl, (nm_name)
        ld      de, (nm_empty)
        ld      bc, 10
        ldir                            ; de = entry + 10
        ex      de, hl
        ld      a, (nm_first)
        ld      (hl), a
        inc     hl
        xor     a
        ld      (hl), a                 ; start block LE16
        inc     hl
        ld      (hl), a                 ; size low (blocks*256)
        inc     hl
        ld      a, (nm_size)
        ld      (hl), a                 ; size high
        inc     hl
        ld      a, (nm_first)
        add     a, MEMBASE / 256
        ld      (hl), 0                 ; load = first block
        inc     hl
        ld      (hl), a
        ld      h, a
        ld      l, 0                    ; hl = load address
        ld      de, (nm_size)
        xor     a                       ; A = 0: created
        ret
nmme_have:
        ld      a, (nm_strict)
        or      a
        jr      nz, nmme_dup
        call    nm_mm_ret               ; hl addr, de blocks
        push    hl
        ld      hl, (nm_size)
        or      a
        sbc     hl, de                  ; requested - actual
        pop     hl
        jr      c, nmme_ok              ; actual > requested
        jr      z, nmme_ok              ; equal
        ld      a, 11                   ; existing area is
        scf                             ; smaller: mismatch
        ret
nmme_ok:
        ld      a, 1                    ; A = 1: existed
        or      a
        ret
nmme_dup:
        ld      a, 5
        scf
        ret
nmme_full3:
        ld      a, 3
        scf
        ret
nmme_full4:
        ld      a, 4
        scf
        ret

nm_mm_free:
        call    nm_mm_find
        ret     c                       ; 6 / 8
        ld      hl, (nm_name)
        call    C_MFREE                 ; nucleus releases
        jr      c, nmme_dup6            ; the chain (spec 2.5)
        xor     a
        ret
nmme_dup6:
        ld      a, 6
        scf
        ret

; nm_mm_freecnt: -> HL = free blocks among 2..total-1.
; nm_mm_alloc1: -> A = first free block (>= 2), marked
; end-of-chain; carry if none. One walker, mode in
; (nm_mode): 0 count, 1 allocate. The mode must not
; share (nm_need): that cell is the ENSURE allocation
; countdown, and sharing it made every multi-block
; kind-0 ENSURE stop after one block, so the resident
; installers reported a fragmented pool on a fresh
; pool (2026-12-20 root.d88 report).
nm_mm_freecnt:
        xor     a
        jr      nm_mm_walk0
nm_mm_alloc1:
        ld      a, 1
nm_mm_walk0:
        ld      (nm_mode), a
        ld      bc, 0
        ld      a, 2
        ld      (nm_b), a
nmmw_lp:
        ld      a, (MEMDIR + 6)         ; pool total
        ld      e, a
        ld      a, (nm_b)
        cp      e
        jr      nc, nmmw_done
        add     a, a
        ld      l, a
        ld      h, MEMFAT / 256         ; hl = &FAT[block]
        ld      a, (hl)
        inc     hl
        or      (hl)
        jr      nz, nmmw_n
        ld      a, (nm_mode)
        or      a
        jr      z, nmmw_cnt
        dec     hl
        ld      (hl), 0ffh              ; end mark
        inc     hl
        ld      (hl), 0ffh
        ld      a, (nm_b)
        or      a
        ret
nmmw_cnt:
        inc     bc
nmmw_n:
        ld      a, (nm_b)
        inc     a
        ld      (nm_b), a
        jr      nmmw_lp
nmmw_done:
        ld      a, (nm_mode)
        or      a
        jr      z, nmmw_hl
        scf
        ret
nmmw_hl:
        ld      h, b
        ld      l, c
        ret

; ---------------------------------------------------------------
; kind 1: EMM pool (spec 2.4 name ledger; the Z command's
; ledger, reached here as a client of the driver layer
; in this same module)
; ---------------------------------------------------------------

; nm_em_find: -> (nm_ent) = ledger entry, (nm_lslot) =
; slot, carry clear; or carry + A = 6 / 8 with
; (nm_empty) / (nm_eslot) = first free slot or 0 / 0FFh.
nm_em_find:
        call    ep_ckinit
        ret     c
        ld      hl, 0
        ld      (nm_empty), hl
        ld      a, 0ffh
        ld      (nm_eslot), a
        xor     a
        ld      (nm_lcur), a
        ld      b, EP_MAXLED
nmef_lp:
        push    bc
        ld      a, (nm_lcur)
        call    ep_nptr                 ; hl = entry
        ld      a, (hl)
        or      a
        jr      z, nmef_e
        push    hl
        call    nm_cmp10
        pop     hl
        jr      nc, nmef_hit
        jr      nmef_n
nmef_e:
        ld      a, (nm_eslot)
        cp      0ffh
        jr      nz, nmef_n
        ld      (nm_empty), hl
        ld      a, (nm_lcur)
        ld      (nm_eslot), a
nmef_n:
        pop     bc
        ld      a, (nm_lcur)
        inc     a
        ld      (nm_lcur), a
        djnz    nmef_lp
        jp      nmme_dup6
nmef_hit:
        pop     bc
        ld      (nm_ent), hl
        ld      a, (nm_lcur)
        ld      (nm_lslot), a
        or      a
        ret

; nm_em_ret: (nm_ent) -> HL = head page, DE = blocks.
nm_em_ret:
        ld      hl, (nm_ent)
        ld      de, 14
        add     hl, de                  ; +14 head page
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        push    de
        inc     hl                      ; +16 size (blocks)
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        pop     hl                      ; hl = head, de = size
        xor     a                       ; A = 0: found
        ret

nm_em_ens:
        call    nm_em_find
        jp      nc, nmee_have
        cp      6
        jr      z, nmee_alloc
        scf                             ; 8: not initialised
        ret                             ; (cp ate the carry)
nmee_alloc:
        ld      hl, (nm_empty)
        ld      a, h
        or      l
        jp      z, nmme_full4           ; ledger full
        call    nm_em_owner             ; a = owner byte
        ret     c
        ld      (nm_ownb), a
        ; pages = ceil(blocks / 16)
        ld      hl, (nm_size)
        ld      a, l
        and     0fh
        ld      (nm_tmp), a
        ld      b, 4
nmee_pg:
        srl     h
        rr      l
        djnz    nmee_pg
        ld      a, (nm_tmp)
        or      a
        jr      z, nmee_pg2
        inc     hl
nmee_pg2:
        ld      a, (nm_ownb)
        ld      c, 0
        call    ep_alloc                ; hl = head page
        ret     c                       ; 3 / 4, unchanged
        ld      (nm_head), hl
        ; ---- write the ledger entry ----
        ld      hl, (nm_name)
        ld      de, (nm_empty)
        ld      bc, 10
        ldir                            ; name
        ld      hl, (nm_name)
        ld      bc, 4
        ldir                            ; key = name[0..3]
        ex      de, hl                  ; hl = entry + 14
        ld      de, (nm_head)
        ld      (hl), e
        inc     hl
        ld      (hl), d
        inc     hl
        ld      de, (nm_size)
        ld      (hl), e
        inc     hl
        ld      (hl), d
        inc     hl
        xor     a
        ld      (hl), a                 ; +18 flags: plain
        inc     hl                      ; +19 extent slot
        push    hl
        call    nm_em_xfind             ; a = extent slot
        pop     hl
        ld      (hl), a
        ld      (nm_xslot), a
        ; patch the extent: NAMED + ledger index, so the
        ; page-level free refuses it (ledger cannot be
        ; orphaned), as with Z
        call    ep_xptr                 ; a = slot (kept)
        ld      de, 5
        add     hl, de                  ; +5 flags
        ld      a, (hl)
        or      EPF_NAMED
        ld      (hl), a
        inc     hl
        inc     hl
        inc     hl                      ; +8 ledger index
        ld      a, (nm_eslot)
        ld      (hl), a
        ld      hl, (nm_head)
        ld      de, (nm_size)
        xor     a                       ; A = 0: created
        ret
nmee_have:
        ld      a, (nm_strict)
        or      a
        jp      nz, nmme_dup
        call    nm_em_ret
        push    hl
        ld      hl, (nm_size)
        or      a
        sbc     hl, de
        pop     hl
        jp      c, nmme_ok
        jp      z, nmme_ok
        ld      a, 11
        scf
        ret

; nm_em_owner: -> A = owner byte for "NMSV" (registered
; on first use; user-start is idempotent by key).
nm_em_owner:
        ld      a, (nm_own)
        or      a
        ret     nz
        ld      hl, nm_key
        call    ep_ustart               ; a = slot
        ret     c
        inc     a
        ld      (nm_own), a
        or      a
        ret
nm_key:
        db      "NMSV"

; nm_em_xfind: extent slot whose start == (nm_head).
; -> A = slot (the extent was just allocated).
nm_em_xfind:
        xor     a
        ld      b, EP_MAXEXT
nmex_lp:
        push    af
        push    bc
        call    ep_xptr
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      hl, (nm_head)
        or      a
        sbc     hl, de
        jr      z, nmex_hit
        pop     bc
        pop     af
        inc     a
        djnz    nmex_lp
        ld      a, 0ffh                 ; cannot happen
        ret
nmex_hit:
        pop     bc
        pop     af
        ret

nm_em_free:
        call    nm_em_find
        ret     c                       ; 6 / 8
        ld      hl, (nm_ent)
        ld      de, 18
        add     hl, de                  ; +18 flags
        ld      a, (hl)
        bit     0, a
        jr      nz, nmefr_rsv           ; reserved name
        inc     hl
        ld      a, (hl)                 ; +19 extent slot
        ld      (nm_xslot), a
        ld      hl, (nm_ent)
        ld      de, 14
        add     hl, de                  ; +14 head page
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      (nm_head), de
        ld      a, (nm_xslot)
        call    ep_xptr
        ld      de, 5
        add     hl, de
        ld      a, (hl)
        and     0fbh                    ; ~EPF_NAMED
        ld      (hl), a
        xor     a                       ; free by page
        ld      hl, (nm_head)
        call    ep_free
        ret     c
        ld      hl, (nm_ent)
        ld      (hl), 0                 ; clear the name
        xor     a
        ret
nmefr_rsv:
        ld      a, 7
        scf
        ret

; ---------------------------------------------------------------
; entries 5 / 6: RESOLVE / RELEASE (2026-12-19, B4).
; Judgement 8: for resident / overlay entries, name
; resolution and reference acquisition are one act.
; HL = name, A = kind 2 (dd-mmap MM0: ledger, meta v3
; at 01A00h; resident kind 1 / overlay kind 2 entries
; only - a normal file is error 7, as are a zombie, a
; cleanup-reported entry and a saturated refcount).
; RESOLVE increments the entry refcount and returns
; HL = resident base (start << 8, as FIND kind 0
; returns the load address; the interface offset is
; the consumer's contract), DE = size
; in blocks, B = generation, A = entry kind. RELEASE
; is the exact pair: it decrements (clamped at 0) and
; returns the same values; a zombie whose count reaches
; 0 is reaped by the next DDMAP release / force (the
; bitmap / vector reaping stays in DDMAP, one writer).
; No live ledger = error 8, no such name = 6, any
; other kind = 2. The meta is edited in place, like
; the shell's built-in PIN; DDMAP caches are per-run.
; ---------------------------------------------------------------
nm_resolve:
        ld      (nm_dd_kind), a
        xor     a
        jr      nm_dd
nm_release:
        ld      (nm_dd_kind), a
        ld      a, 1
nm_dd:
        ld      (nm_strict), a          ; 0 resolve, 1 release
        ld      (nm_name), hl
        ld      a, (nm_dd_kind)
        cp      2
        jp      nz, nm_bad
        call    nm_val_name
        ret     c
        ld      hl, (01a00h)            ; "DD"
        ld      de, 04444h
        or      a
        sbc     hl, de
        jr      nz, nmdd_noinit
        ld      hl, (01a02h)            ; "MM"
        ld      de, 04d4dh
        or      a
        sbc     hl, de
        jr      nz, nmdd_noinit
        ld      a, (01a04h)             ; meta version
        cp      3
        jr      nz, nmdd_noinit
        ld      hl, 01a60h              ; directory (meta+96)
        ld      b, 20
nmdd_lp:
        push    bc
        push    hl
        call    nm_cmp10
        pop     hl
        pop     bc
        jr      nc, nmdd_hit
        ld      de, 20
        add     hl, de
        djnz    nmdd_lp
        jp      nmme_dup6
nmdd_noinit:
        ld      a, 8
        scf
        ret
nmdd_hit:
        ld      (nm_ent), hl
        ld      de, 15
        add     hl, de                  ; +15 kind
        ld      a, (hl)
        dec     a
        cp      2
        jr      nc, nmefr_rsv           ; not resident/overlay
        inc     a
        ld      (nm_b), a               ; entry kind 1/2
        inc     hl                      ; +16 refcount
        ld      a, (nm_strict)
        or      a
        jr      nz, nmdd_rel
        dec     hl                      ; +15 kind (flags at -1)
        dec     hl                      ; +14 flags
        ld      a, (hl)
        and     8 + 128                 ; zombie / cleaned up
        jr      nz, nmefr_rsv
        inc     hl
        inc     hl                      ; +16 refcount
        ld      a, (hl)
        inc     a
        jr      z, nmefr_rsv             ; saturated: refuse
        ld      (hl), a
        jr      nmdd_ret
nmdd_rel:
        ld      a, (hl)
        or      a
        jr      z, nmdd_ret              ; clamp at 0
        dec     (hl)
nmdd_ret:
        ld      hl, (nm_ent)
        ld      de, 17
        add     hl, de                  ; +17 generation
        ld      a, (hl)
        ld      (nm_tmp), a
        dec     hl
        dec     hl
        dec     hl
        dec     hl
        dec     hl                      ; +12 size (bytes)
        ld      e, (hl)
        inc     hl
        ld      d, (hl)                 ; de = bytes
        ld      a, e
        or      a
        ld      e, d
        ld      d, 0
        jr      z, nmdd_sz
        inc     de                      ; blocks, rounded up
nmdd_sz:
        push    de                      ; size blocks
        ld      hl, (nm_ent)
        ld      de, 10
        add     hl, de                  ; +10 start block
        ld      d, (hl)                 ; base = start << 8
        ld      e, 0
        ex      de, hl
        pop     de
        ld      a, (nm_tmp)
        ld      b, a                    ; generation
        ld      a, (nm_b)               ; entry kind
        or      a
        ret
nm_dd_kind:
        db      0

; scratch (image RAM; the module is loaded once at boot
; and never restored, and calls are cooperative)
nm_name:
        dw      0
nm_size:
        dw      0
nm_ent:
        dw      0
nm_empty:
        dw      0
nm_head:
        dw      0
nm_kind:
        db      0
nm_strict:
        db      0
nm_own:
        db      0
nm_ownb:
        db      0
nm_tmp:
        db      0
nm_b:
        db      0
nm_prev:
        db      0
nm_first:
        db      0
nm_need:
        db      0
nm_mode:
        db      0
nm_lcur:
        db      0
nm_lslot:
        db      0
nm_eslot:
        db      0
nm_xslot:
        db      0
