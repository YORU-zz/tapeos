; emmpool.inc - EMM named pool driver (roadmap 121).
; X1 classic only (EMMPOOL). Assembled standalone as the
; TOSD file "EPOOL" (src/epool.z80) at EP_DRVBASE (0D000h);
; the nucleus loads it at boot and IOCS 34 EPADR returns
; the service table address (the table heads the image).
; ---------------------------------------------------------------
; Placement (study order/39, judgement item 2 - decided by
; measurement, provisional): the driver does not fit the
; TOSBODY nucleus (measured 3.9 KB full-featured, ~2.8 KB
; at study scale, against ~1.0 KB free), so it resides as
; a boot-loaded module at 0D000h-0DFFFh, a system resident
; area outside every program load range. The EPADR
; service-table interface hides the placement.
;
; Two layers (study sections 4-5):
;   page driver layer (this file): 4 KB pages over the EMM
;     device (ports 0D00h-0D03h). An extent is ONE
;     contiguous run of pages; its first page carries a
;     16-byte self-describing header (study 3.1), so the
;     payload is the linear EMM byte stream starting at
;     head*4096+16, length count*4096-16. Owners are
;     registered users (4-byte keys, user table in work
;     RAM); extents carry a driver-assigned id.
;   name layer: a ledger in work RAM mapping display
;     names (TOSD style, 10 bytes) + a 4-byte fixed key to
;     extents. It is a CLIENT of this layer: the shell
;     front implements name allocate/free/find over the
;     services below plus the documented ledger layout
;     (spec 2.4), the same way the N command works over
;     the main-memory pool. Sizes there are 256-byte
;     blocks, rounded up to whole pages here.
;
; Service table (version byte, count byte, then words):
;   0 query   1 init (A=0 cold / 1 rescan)   2 report
;   3 settings (B43: A = 0FFh get, else set A;
;     bit0 = auto-reap on user end; -> A = old /
;     current, B = known mask 01h; unknown bits
;     and other A values are error 2)
;   4 user start   5 user end   6 allocate   7 free
;   8 read   9 write   10 resolve   11 info   12 reap
; Errors: carry set + A = code:
;   1 no EMM   2 bad argument   3 no space   4 table full
;   5 dup name 6 not found      7 reserved / refused
;   8 not initialised           9 unsupported
;  10 owner busy
; Name-layer codes 5 is produced by the front, not here.
;
; Work area (work page; equates in machine_x1.inc):
;   state 32 B / user table 16 x 8 B / extent table
;   32 x 12 B / name ledger 16 x 20 B. The extent table
;   holds allocated extents AND free regions in one
;   address-ordered linked list (entry +9 is the sort
;   link; slot indices are stable). The layout is
;   documented interface (spec 2.4).
;
; Initial reservations (registered at init; no EMM header
; is written for them - that would corrupt live data):
; pages 0-15 RAMDISK, 16-27 SCED buffers, 28 front golden
; copy (roadmap 163-S2), 29-39 Scheme driver swap area,
; 40-56 FSMOD module stash (spec 3.7.3: the FSMVEN
; veneer copies the resident main module and each
; overlay class here across overlay dispatches, by
; direct port access; page 40 dispatch main, 41
; utility (FS2), 42-47 write/format classes in
; fsm_clstab order, 48-50 utility FAT/S-OS/minix,
; 51 spare, 52-56 per-format main modules for
; format IDs 1-5, stashed on load / by the
; stash-only FORMAT form so a foreign volume
; carrying no module files can still be claimed)
; (roadmap 158: the SCI/TBI Scheme front-end driver swaps
; the host image, the frontend partition and the SCMCORE
; zone through these pages by direct port access; the
; driver runs while this module's code page is borrowed
; by the host's scratch, so it cannot allocate through
; the services and needs a fixed reservation). Legacy
; users keep accessing those pages directly; the pool
; never hands them out (free space starts at page 61).
;
; The driver borrows DIRBUF[0..15] as header staging
; (EP_HDRB). The FS layer never trusts DIRBUF across
; calls (it is re-read on every operation), so this is
; safe. The transfer descriptor's trigger fields are
; format-reserved in v1 (must be 0, else error 9):
; the trigger table is judgement item 3, pending; the
; generalisation path is roadmap 155 (see the report).
; ---------------------------------------------------------------

EP_VERSION      equ     1
EP_HDRB         equ     DIRBUF          ; header staging

; state block fields (EP_STATE, 32 bytes)
EP_CAP          equ     EP_STATE + 4    ; capacity, pages
EP_USED         equ     EP_STATE + 6    ; used pages (incl rsv)
EP_NEXTID       equ     EP_STATE + 8    ; next extent id
EP_XHEAD        equ     EP_STATE + 10   ; first extent slot in
                                        ; address order (0ffh)
EP_TMP2         equ     EP_STATE + 11   ; spare slot byte
EP_KEYSRC       equ     EP_STATE + 12   ; key / name ptr (2)
EP_TMPB         equ     EP_STATE + 14   ; byte scratch
; scratch +16..+31 (per-call; meaning fixed per function)
EP_SV0          equ     EP_STATE + 16
EP_SVT          equ     EP_STATE + 17
EP_RQP          equ     EP_STATE + 18   ; request / total (2)
EP_RQO          equ     EP_STATE + 20   ; request owner
EP_RQF          equ     EP_STATE + 21   ; request flags
EP_XDIR         equ     EP_STATE + 22   ; transfer direction
EP_DESC         equ     EP_STATE + 23   ; ptr scratch (2)
EP_CUR          equ     EP_STATE + 25   ; slot scratch
EP_REM          equ     EP_STATE + 26   ; counter (2)
EP_MEM          equ     EP_STATE + 28   ; ptr scratch (2)
EP_TOT          equ     EP_STATE + 30   ; id / counter (2)

EP_FIRSTFREE    equ     61              ; first free page

; extent entry (12 B): +0 start, +2 count, +4 owner,
; +5 flags, +6 id, +8 ledger index, +9 sort-next slot,
; +10 spare. owner 0 = free region.
EPF_RSV         equ     02h
EPF_NAMED       equ     04h
EPO_FREE        equ     0
EPO_SYS         equ     0ffh            ; system / reserved

ep_table:
        db      EP_VERSION, 13
        dw      ep_query, ep_init, ep_report, ep_settings
        dw      ep_ustart, ep_uend, ep_alloc, ep_free
        dw      ep_read, ep_write, ep_resolve, ep_info
        dw      ep_reap

; Name-reference table (roadmap 140, body in nmpool.inc).
; MUST stay immediately after ep_table: the nucleus stub
; for IOCS 35 NMADR (nmadr.inc) computes this table as
; ep_table + NM_TAB_OFF (28 = 2 + 13 words). The NAMEPOOL
; build section verifies the offset from the listing.
nm_table:
        db      1, 7                    ; version, entries
        dw      nm_find, nm_ensure, nm_alloc, nm_free
        dw      nm_query, nm_resolve, nm_release

; Service 3: settings (B43). The settings byte is
; EP_STATE+3 (zeroed by ep_setmagic on cold init /
; rescan). Bit0: user end (service 5) first reaps
; every extent the user holds (service 12 rules:
; named extents lose their ledger entries too)
; instead of failing busy. A = 0FFh
; reads, A = 0/1 writes; -> A = current / old
; value, B = known-bits mask (01h).
ep_settings:
        ld      (EP_TMPB), a
        call    ep_ckinit
        ret     c
        ld      a, (EP_TMPB)
        cp      0ffh
        jr      z, eps_get
        cp      2
        jr      nc, eps_bad
        ld      c, a
        ld      hl, EP_STATE + 3
        ld      a, (hl)
        ld      (hl), c
        jr      eps_out
eps_get:
        ld      a, (EP_STATE + 3)
eps_out:
        ld      b, 1
        or      a
        ret
eps_bad:
        ld      a, 2
        scf
        ret

ep_ckinit:                              ; carry + A=8 if no pool
        ld      hl, (EP_STATE)
        ld      de, 05045h              ; "EP"
        or      a
        sbc     hl, de
        ret     z
        ld      a, 8
        scf
        ret

; ---------------------------------------------------------------
; EMM primitives
; ---------------------------------------------------------------
; ep_setaddr: EMM address = HL page * 4096 + DE (0..4095).
; destroys af, bc, e. HL kept, D kept.
ep_setaddr:
        push    hl
        ld      bc, EMM_L
        ld      a, e
        out     (c), a                  ; address bits 0..7
        inc     c
        ld      a, l
        add     a, a
        add     a, a
        add     a, a
        add     a, a                    ; (page & 0Fh) << 4
        or      d                       ; | address bits 8..11
        out     (c), a
        inc     c
        ld      a, l
        srl     a
        srl     a
        srl     a
        srl     a
        ld      e, a
        ld      a, h
        add     a, a
        add     a, a
        add     a, a
        add     a, a
        or      e
        out     (c), a                  ; address bits 16..23
        pop     hl
        ret

; ep_rdb0 / ep_wrb0: byte at (HL = page, offset 0).
ep_rdb0:
        ld      de, 0
        call    ep_setaddr
        ld      bc, EMM_D
        in      a, (c)
        ret
ep_wrb0:
        push    af
        ld      de, 0
        call    ep_setaddr
        pop     af
        ld      bc, EMM_D
        out     (c), a
        ret

; ---------------------------------------------------------------
; ep_probe: -> HL = capacity in pages; carry = no EMM.
; Non-destructive (page 0 byte 0 and each test page's
; byte 0 are saved/restored). Assumes a power-of-two
; backing of at least 256 pages (core: 1M / 16M).
; ---------------------------------------------------------------
ep_probe:
        ld      hl, 0
        call    ep_rdb0
        ld      (EP_SV0), a
        ld      a, 0a5h
        call    ep_wrb0
        call    ep_rdb0
        cp      0a5h
        jr      nz, epb_none
        ld      a, 05ah
        call    ep_wrb0
        call    ep_rdb0
        cp      05ah
        jr      nz, epb_none
        ld      hl, 4096
        ld      (EP_RQP), hl            ; capacity so far
        ld      hl, epb_sizes
        ld      (EP_DESC), hl
epb_lp:
        ld      hl, (EP_DESC)
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        inc     hl
        ld      (EP_DESC), hl
        ld      a, d
        or      e
        jr      z, epb_done
        ex      de, hl                  ; hl = test page
        ld      (EP_TOT), hl
        call    ep_rdb0
        ld      (EP_SVT), a
        ld      a, 03ch
        call    ep_wrb0
        ld      hl, 0
        call    ep_rdb0
        cp      03ch
        jr      z, epb_wrap             ; wrapped: capacity
        ld      hl, (EP_TOT)            ; no wrap: restore
        ld      a, (EP_SVT)
        call    ep_wrb0
        jr      epb_lp
epb_wrap:
        ld      hl, (EP_TOT)
        ld      (EP_RQP), hl
epb_done:
        ld      hl, 0
        ld      a, (EP_SV0)
        call    ep_wrb0
        ld      hl, (EP_RQP)
        or      a
        ret
epb_none:
        ld      hl, 0
        ld      a, (EP_SV0)
        call    ep_wrb0
        scf
        ret
epb_sizes:
        dw      256, 512, 1024, 2048, 0

; ---------------------------------------------------------------
; Table addressing: slot index in A -> entry ptr in HL.
; ---------------------------------------------------------------
ep_xptr:                                ; extent, 12 B each
        ld      l, a
        ld      h, 0
        add     hl, hl
        add     hl, hl                  ; *4
        ld      e, l
        ld      d, h
        add     hl, hl                  ; *8
        add     hl, de                  ; *12
        ld      de, EP_XTAB
        jr      ep_ptr
ep_nptr:                                ; ledger, 20 B each
        ld      l, a
        ld      h, 0
        add     hl, hl
        add     hl, hl                  ; *4
        ld      e, l
        ld      d, h
        add     hl, hl
        add     hl, hl                  ; *16
        add     hl, de                  ; *20
        ld      de, EP_NTAB
        jr      ep_ptr
ep_uptr:                                ; user, 8 B each
        ld      l, a
        ld      h, 0
        add     hl, hl
        add     hl, hl
        add     hl, hl                  ; *8
        ld      de, EP_UTAB
ep_ptr:
        add     hl, de
        ret
; ep_xnext: A = slot -> HL = &extent+9 (sort-next).
ep_xnext:
        call    ep_xptr
        ld      bc, 9
        add     hl, bc
        ret
; ep_xown: A = slot -> HL = &extent+4, A = owner.
; Preserves BC/DE (ep_xptr clobbers DE only, and
; the inc walk keeps it).
ep_xown:
        call    ep_xptr
        inc     hl
        inc     hl
        inc     hl
        inc     hl
        ld      a, (hl)
        ret
; ep_curptr: HL = extent entry of (EP_CUR).
ep_curptr:
        ld      a, (EP_CUR)
        jp      ep_xptr

; ep_unused: A = slot -> carry set if unused (start=0FFFFh)
ep_unused:
        call    ep_xptr
        ld      a, (hl)
        inc     hl
        and     (hl)                    ; 0FFh iff both 0FFh
        inc     a
        scf
        ret     z
        or      a
        ret

; ep_newslot: -> A = an unused extent slot; carry = none.
; The slot counter lives in EP_TMPB: a push af / pop af
; around the probe would restore stale flags and wipe
; ep_unused's carry (that was a real bug: every call
; reported "table full").
ep_newslot:
        xor     a
        ld      (EP_TMPB), a
        ld      b, EP_MAXEXT
epns_lp:
        push    bc
        ld      a, (EP_TMPB)
        call    ep_unused
        pop     bc
        jr      c, epns_hit
        ld      a, (EP_TMPB)
        inc     a
        ld      (EP_TMPB), a
        djnz    epns_lp
        scf
        ret
epns_hit:
        ld      a, (EP_TMPB)
        or      a
        ret

; ep_linkafter: link slot A into the address-order list
; after slot (EP_CUR); EP_CUR = 0FFh links at the head.
; The slot and the old next travel in EP_TMPB / EP_SVT:
; ep_xptr clobbers DE, so E/D cannot carry them across
; the calls (that was a real bug: E came back as the
; low byte of EP_XTAB and every link read 0E0h).
ep_linkafter:
        ld      (EP_TMPB), a            ; new slot
        ld      a, (EP_CUR)
        cp      0ffh
        jr      z, epla_head
        call    ep_xnext                ; cur +9 sort-next
        ld      a, (hl)                 ; old next
        ld      (EP_SVT), a
        ld      a, (EP_TMPB)
        ld      (hl), a                 ; cur.next = new
        call    ep_xnext                ; new +9 sort-next
        ld      a, (EP_SVT)
        ld      (hl), a                 ; new.next = old next
        ret
epla_head:
        ld      a, (EP_XHEAD)
        ld      (EP_SVT), a
        ld      a, (EP_TMPB)
        ld      (EP_XHEAD), a
        call    ep_xnext
        ld      a, (EP_SVT)
        ld      (hl), a
        ret

; ep_fill_head: slot A, HL = start, DE = count ->
; HL = &extent+4 with +0..+3 written. Shared head of
; ep_fillext / ep_setfree (2026-12-19 golf for B4).
ep_fill_head:
        push    hl
        push    de
        call    ep_xptr
        pop     de
        pop     bc                      ; bc = start
        ld      (hl), c
        inc     hl
        ld      (hl), b
        inc     hl
        ld      (hl), e                 ; count
        inc     hl
        ld      (hl), d
        inc     hl
        ret

; ---------------------------------------------------------------
; ep_fillext: fill extent slot A. HL = start, DE = count,
; owner from (EP_RQO), flags from (EP_RQF), id from
; (EP_TOT). Writes +0..+8; the sort link (+9) belongs to
; ep_linkafter and is left alone.
; ---------------------------------------------------------------
ep_fillext:
        call    ep_fill_head
        ld      a, (EP_RQO)
        ld      (hl), a                 ; owner
        inc     hl
        ld      a, (EP_RQF)
        ld      (hl), a                 ; flags
        inc     hl
        ld      a, (EP_TOT)
        ld      (hl), a                 ; id
        inc     hl
        ld      a, (EP_TOT + 1)
        ld      (hl), a
        inc     hl
        ld      (hl), 0ffh              ; ledger index: none
        ret

; ep_setfree: fill slot A as a free region (HL = start,
; DE = count). Sort link untouched. Written directly
; (not via ep_fillext): the fillext route had to zero
; EP_RQO / EP_TOT first, and that side effect corrupted
; callers that keep a match key or a scan cursor there
; (ep_reap matched owner 0 after its first free and
; went on to "free" the free regions themselves).
ep_setfree:
        call    ep_fill_head
        xor     a
        ld      (hl), a                 ; owner: free
        inc     hl
        ld      (hl), a                 ; flags
        inc     hl
        ld      (hl), a                 ; id
        inc     hl
        ld      (hl), a
        inc     hl
        ld      (hl), 0ffh              ; ledger index: none
        ret

; ---------------------------------------------------------------
; ep_clear_tables: zero users + ledger; mark all extent
; slots unused; address list empty.
; ---------------------------------------------------------------
ep_clear_tables:
        ; users + extents + ledger are contiguous
        ; (EP_UTAB .. EP_NTAB+320): one zero fill; the
        ; extent start marks are set just below.
        ld      hl, EP_UTAB
        ld      de, EP_UTAB + 1
        ld      bc, EP_NTAB - EP_UTAB + EP_NTAB_LEN - 1
        ld      (hl), 0
        ldir
        xor     a
        ld      b, EP_MAXEXT
epct_lp:
        push    af
        push    bc
        call    ep_xptr
        ld      (hl), 0ffh
        inc     hl
        ld      (hl), 0ffh
        pop     bc
        pop     af
        inc     a
        djnz    epct_lp
        ld      a, 0ffh
        ld      (EP_XHEAD), a
        ret

; ---------------------------------------------------------------
; ep_mkrserv: the five initial reservations (extent
; slots 0..4, ledger slots 0..4). Tables cleared first.
; Source records are 23 bytes: extent part (start, count,
; owner) then ledger part (name 10, key 4, head, size).
; ---------------------------------------------------------------
ep_mkrserv:
        ld      hl, ep_rsvtab
        ld      (EP_DESC), hl
        xor     a
        ld      (EP_TMPB), a            ; slot
        ld      a, 0ffh
        ld      (EP_CUR), a             ; link cursor: head
        ld      b, 6
epmr_lp:
        push    bc
        ld      hl, (EP_DESC)
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        inc     hl
        ld      (EP_DESC), hl
        push    de                      ; start
        ld      hl, (EP_DESC)
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        inc     hl
        ld      (EP_DESC), hl
        push    de                      ; count
        ld      hl, (EP_DESC)
        ld      a, (hl)                 ; owner
        inc     hl
        ld      (EP_DESC), hl
        ld      (EP_RQO), a
        ld      a, EPF_RSV
        ld      (EP_RQF), a
        xor     a
        ld      (EP_TOT), a
        ld      (EP_TOT + 1), a
        pop     de                      ; count
        pop     hl                      ; start
        ld      a, (EP_TMPB)
        call    ep_fillext
        ; ledger index = own slot
        ld      a, (EP_TMPB)
        call    ep_xptr
        ld      bc, 8
        add     hl, bc                  ; +8 ledger index
        ld      a, (EP_TMPB)
        ld      (hl), a
        ; link into the address-order list
        ld      a, (EP_TMPB)
        call    ep_linkafter
        ld      a, (EP_TMPB)
        ld      (EP_CUR), a
        ; ledger entry: copy the 18-byte part
        ld      a, (EP_TMPB)
        call    ep_nptr
        ex      de, hl
        ld      hl, (EP_DESC)
        ld      bc, 18
        ldir
        ld      (EP_DESC), hl
        ex      de, hl                  ; hl = ledger + 18
        ld      (hl), 01h               ; flags: reserved
        inc     hl
        ld      a, (EP_TMPB)
        ld      (hl), a                 ; extent slot
        ld      a, (EP_TMPB)
        inc     a
        ld      (EP_TMPB), a
        pop     bc
        djnz    epmr_lp
        ret
ep_rsvtab:
        dw      0, 16
        db      EPO_SYS
        db      "RAMDISK   ", "RDSK"
        dw      0, 256
        dw      16, 12
        db      EPO_SYS
        db      "SCED      ", "SCED"
        dw      16, 192
        dw      28, 1
        db      EPO_SYS
        db      "FRONT     ", "FRNT"
        dw      28, 10
        dw      29, 11
        db      EPO_SYS
        db      "SCDRV     ", "SCDV"
        dw      29, 176
        dw      40, 17
        db      EPO_SYS
        db      "FSMOD     ", "FSMD"
        dw      40, 272
        dw      57, 4
        db      EPO_SYS
        db      "TISHSTASH ", "TISH"
        dw      57, 64

; ---------------------------------------------------------------
; ep_cold: cold init. Probe, clear, reservations, one free
; region [EP_FIRSTFREE, capacity). carry + A=1: no EMM.
; ---------------------------------------------------------------
ep_cold:
        call    ep_probe
        jr      c, epco_fail
        ld      (EP_CAP), hl
        call    ep_clear_tables
        call    ep_mkrserv
        ld      a, 5
        ld      (EP_CUR), a             ; link after TISHSTASH
        ld      hl, EP_FIRSTFREE
        ld      de, (EP_CAP)
        or      a
        ex      de, hl
        sbc     hl, de                  ; count = cap - 61
        ex      de, hl
        ld      a, 6
        call    ep_setfree
        ld      a, 6
        call    ep_linkafter
        call    ep_setmagic
        ld      hl, EP_FIRSTFREE
        ld      (EP_USED), hl
        ld      hl, 1
        ld      (EP_NEXTID), hl
        or      a
        ret
epco_fail:
        ld      a, 1
        scf
        ret

ep_setmagic:
        ld      hl, 05045h              ; "EP"
        ld      (EP_STATE), hl
        ld      hl, EP_VERSION          ; +2 version, +3
        ld      (EP_STATE + 2), hl      ; settings = 0
        ret

; ---------------------------------------------------------------
; Extent header (EMM, first page of an extent, 16 bytes;
; study 3.1): +0 self page (validity sentinel: a header
; is valid iff +0 == the page number), +2 flags (bit0
; used, bit1 extent head, bit2 id valid), +3 owner,
; +4 id, +6 total pages of the extent, +8/+10 previous /
; next page of the used list (0FFFFh in v1: the rescan
; walks linearly and does not need the links), +12 zero.
; ---------------------------------------------------------------
; ep_wr_hdr: write the header for slot A from its entry.
ep_wr_hdr:
        call    ep_xptr                 ; hl = entry
        ld      de, EP_HDRB
        ldi                             ; +0 self lo
        ldi                             ; +1 self hi (hl=+2)
        ld      a, (hl)                 ; count lo
        ld      (EP_HDRB + 6), a
        inc     hl
        ld      a, (hl)                 ; count hi
        ld      (EP_HDRB + 7), a
        inc     hl                      ; +4 owner
        ld      a, (hl)
        ld      (EP_HDRB + 3), a
        ld      a, 07h                  ; used|head|id valid
        ld      (EP_HDRB + 2), a
        inc     hl
        inc     hl                      ; +6 id
        ld      a, (hl)
        ld      (EP_HDRB + 4), a
        inc     hl
        ld      a, (hl)
        ld      (EP_HDRB + 5), a
        ld      hl, 0ffffh
        ld      (EP_HDRB + 8), hl       ; prev: none
        ld      (EP_HDRB + 10), hl      ; next: none
        ld      hl, 0
        ld      (EP_HDRB + 12), hl
        ld      (EP_HDRB + 14), hl
        ld      hl, (EP_HDRB)           ; start page
        ld      de, 0
        call    ep_setaddr
        ld      hl, EP_HDRB
        ld      bc, EMM_D
        ld      e, 16
ewh_lp:
        ld      a, (hl)
        out     (c), a
        inc     hl
        dec     e
        jr      nz, ewh_lp
        ret

; ep_zero_hdr: zero the header of slot A (extent is freed).
ep_zero_hdr:
        call    ep_xptr
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ex      de, hl
        ld      de, 0
        call    ep_setaddr
        ld      bc, EMM_D
        ld      e, 16
        xor     a
ezh_lp:
        out     (c), a
        dec     e
        jr      nz, ezh_lp
        ret

; ---------------------------------------------------------------
; Service 0: query. -> A = version, HL = capacity pages,
; DE = page size (4096). Works before init (fresh probe).
; ---------------------------------------------------------------
ep_query:
        call    ep_ckinit
        jr      c, epq_probe
        ld      hl, (EP_CAP)
        jr      epq_ok
epq_probe:
        call    ep_probe
        jr      c, epq_none
epq_ok:
        ld      de, 4096
        ld      a, EP_VERSION
        or      a
        ret
epq_none:
        ld      a, 1
        scf
        ret

; ---------------------------------------------------------------
; Service 1: init. A = mode: 0 cold, 1 rescan.
; ---------------------------------------------------------------
ep_init:
        or      a
        jp      z, ep_cold
        dec     a
        jp      z, ep_rescan
        ld      a, 2
        scf
        ret

; ---------------------------------------------------------------
; Service 2: report. -> HL = free pages, DE = used pages,
; BC = largest free region (pages). Fragmentation is
; reported, never defragmented in this item (study 6).
; ---------------------------------------------------------------
ep_report:
        call    ep_ckinit
        ret     c
        ld      hl, (EP_USED)
        ld      (EP_TOT), hl
        ld      hl, (EP_CAP)
        ld      de, (EP_USED)
        or      a
        sbc     hl, de
        push    hl                      ; free pages
        ld      bc, 0                   ; largest
        ld      a, (EP_XHEAD)
epr_lp:
        cp      0ffh
        jr      z, epr_done
        ld      (EP_CUR), a
        call    ep_xown                 ; +4 owner
        or      a
        jr      nz, epr_next
        dec     hl
        dec     hl                      ; +2 count
        ld      e, (hl)
        inc     hl
        ld      d, (hl)                 ; de = region size
        ld      l, e
        ld      h, d
        or      a
        sbc     hl, bc                  ; size - largest
        jr      c, epr_next
        jr      z, epr_next
        ld      b, d
        ld      c, e                    ; largest = size
epr_next:
        call    ep_curptr
        ld      de, 9
        add     hl, de                  ; +9 sort-next
        ld      a, (hl)
        jr      epr_lp
epr_done:
        pop     hl
        ld      de, (EP_TOT)
        or      a
        ret

; ---------------------------------------------------------------
; ep_ufind: user key at (EP_KEYSRC) -> A = slot or 0FFh.
; ---------------------------------------------------------------
ep_ufind:
        xor     a
        ld      b, EP_MAXUSER
epuf_lp:
        push    af
        push    bc
        call    ep_uptr
        ld      a, (hl)
        or      a
        jr      z, epuf_next            ; empty slot
        ld      de, (EP_KEYSRC)
        ld      b, 4
epuf_cmp:
        ld      a, (de)
        cp      (hl)
        jr      nz, epuf_next
        inc     hl
        inc     de
        djnz    epuf_cmp
        pop     bc
        pop     af
        ret
epuf_next:
        pop     bc
        pop     af
        inc     a
        djnz    epuf_lp
        ld      a, 0ffh
        ret

; ---------------------------------------------------------------
; Service 4: user start. HL = 4-byte owner signature
; -> A = slot, DE = slot, B = claim sequence (slot + 1,
; the /DEV owner name is signature + sequence, spec
; 3.7.7). The sequence is also stored at user entry +5.
; Existing key returns its slot; else a slot is claimed
; (generation at +4 preserved across end/start).
; ---------------------------------------------------------------
ep_ustart:
        call    ep_ckinit
        ret     c
        ld      (EP_KEYSRC), hl
        call    ep_ufind
        cp      0ffh
        jr      z, epus_new
        push    af
        call    ep_uptr
        pop     af
        inc     a
        ld      b, a                    ; claim sequence
        dec     a
        push    af
        ld      de, 5
        add     hl, de                  ; +5 sequence
        ld      (hl), b
        pop     af
        ld      d, 0
        ld      e, a
        or      a
        ret
epus_new:
        xor     a
        ld      b, EP_MAXUSER
epus_scan:
        push    af
        push    bc
        call    ep_uptr
        ld      a, (hl)
        or      a
        jr      z, epus_take
        pop     bc
        pop     af
        inc     a
        djnz    epus_scan
        ld      a, 4
        scf
        ret
epus_take:
        ex      de, hl                  ; de = entry
        pop     bc
        pop     af
        push    af
        ld      hl, (EP_KEYSRC)
        ld      bc, 4
        ldir                            ; signature +0..+3
        inc     de                      ; +4 generation kept
        pop     af
        push    af
        inc     a
        ld      (de), a                 ; +5 claim sequence
        ld      b, a
        xor     a
        inc     de
        ld      (de), a                 ; +6 extent count
        inc     de
        ld      (de), a                 ; +7 spare
        pop     af
        ld      d, 0
        ld      e, a
        or      a
        ret

; ---------------------------------------------------------------
; Service 5: user end. A = slot. Fails (10) while the
; user still owns extents.
; ---------------------------------------------------------------
ep_uend:
        ld      (EP_TMPB), a            ; ckinit eats A
        call    ep_ckinit
        ret     c
        ld      a, (EP_TMPB)
        cp      EP_MAXUSER
        jr      nc, epue_bad
        inc     a
        ld      e, a                    ; owner byte
        ld      a, (EP_STATE + 3)       ; settings bit0:
        and     1                       ; auto-reap first
        jr      z, epue_scan
        ld      a, e
        push    de
        call    ep_reap
        pop     de
epue_scan:
        xor     a
        ld      b, EP_MAXEXT
epue_lp:
        push    af
        push    bc
        call    ep_xown
        cp      e
        jr      z, epue_busy
        pop     bc
        pop     af
        inc     a
        djnz    epue_lp
        ld      a, e
        dec     a
        call    ep_uptr
        ld      (hl), 0                 ; clear the key
        or      a
        ret
epue_busy:
        pop     bc
        pop     af
        ld      a, 10
        scf
        ret
epue_bad:
        ld      a, 2
        scf
        ret

; ---------------------------------------------------------------
; Service 6: allocate. HL = pages, A = owner byte,
; C = flags (bit0 was "contiguous" in the study sketch;
; every extent in this backend is contiguous, so the
; flag is accepted and trivially honoured).
; -> HL = head page, DE = extent id.
; First-fit over the address-ordered free list. The
; search completes before anything changes, so an
; unsatisfiable request leaves the pool untouched.
; ---------------------------------------------------------------
ep_alloc:
        ld      (EP_RQO), a             ; ckinit eats A
        ld      (EP_RQP), hl
        call    ep_ckinit
        ret     c
        ld      hl, (EP_RQP)
        ld      a, h
        or      l
        jp      z, epal_bad
        ld      a, (EP_RQO)
        or      a
        jp      z, epal_bad
        cp      0feh
        jp      nc, epal_bad
        ld      a, (EP_XHEAD)
epal_lp:
        cp      0ffh
        jp      z, epal_err3            ; nothing fits
        ld      (EP_CUR), a
        call    ep_xown                 ; +4 owner
        or      a
        jp      nz, epal_next
        dec     hl
        dec     hl                      ; +2 count
        ld      e, (hl)
        inc     hl
        ld      d, (hl)                 ; de = region size
        ld      hl, (EP_RQP)
        or      a
        sbc     hl, de                  ; request - size
        jr      z, epal_fit             ; exact fit (check
                                        ; zero first: NC
                                        ; includes equality)
        jp      nc, epal_next           ; size < request
        ; ---- this region fits ----
        ; a remainder entry is needed: secure its slot
        ; before changing anything
        push    de                      ; region size
        call    ep_newslot
        jp      c, epal_full
        ld      (EP_TMP2), a            ; remainder slot
        pop     de
epal_fit:
        ; region start -> EP_KEYSRC, size -> EP_DESC
        call    ep_curptr
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      (EP_KEYSRC), de         ; start
        inc     hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      (EP_DESC), de           ; size
        ; assign the id
        ld      hl, (EP_NEXTID)
        ld      (EP_TOT), hl
        inc     hl
        ld      a, h
        or      l
        jr      nz, epal_id
        ld      hl, 1                   ; ids never 0
epal_id:
        ld      (EP_NEXTID), hl
        ; convert the region entry into the extent
        xor     a
        ld      (EP_RQF), a             ; flags: plain
        ld      a, (EP_CUR)
        ld      hl, (EP_KEYSRC)
        ld      de, (EP_RQP)
        call    ep_fillext
        ; remainder?
        ld      hl, (EP_DESC)
        ld      de, (EP_RQP)
        or      a
        sbc     hl, de                  ; size - request
        jr      z, epal_hdr
        ex      de, hl                  ; de = remainder size
        ld      hl, (EP_KEYSRC)
        ld      bc, (EP_RQP)
        add     hl, bc                  ; remainder start
        ld      a, (EP_TMP2)
        call    ep_setfree
        ld      a, (EP_TMP2)
        call    ep_linkafter            ; after (EP_CUR)
epal_hdr:
        ld      a, (EP_CUR)
        call    ep_wr_hdr
        ld      hl, (EP_USED)
        ld      de, (EP_RQP)
        add     hl, de
        ld      (EP_USED), hl
        ; the id is read back from the entry itself:
        ; ep_setfree (remainder) zeroes EP_TOT, which
        ; also carried the id on the way in
        call    ep_curptr
        ld      bc, 6
        add     hl, bc                  ; +6 id
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      hl, (EP_KEYSRC)         ; head page
        or      a
        ret
epal_next:
        call    ep_curptr
        ld      de, 9
        add     hl, de
        ld      a, (hl)
        jp      epal_lp
epal_full:
        pop     de
        ld      a, 4
        scf
        ret
epal_err3:
        ld      a, 3
        scf
        ret
epal_bad:
        ld      a, 2
        scf
        ret

; ---------------------------------------------------------------
; ep_find_head: A = 0: HL = page; A = 1: HL = id.
; -> A = slot of the allocated extent; carry = not found.
; ---------------------------------------------------------------
ep_find_head:
        ld      (EP_TMPB), a
        ld      (EP_RQP), hl            ; target (not EP_TOT:
                                        ; transfers keep their
                                        ; offset there)
        xor     a
        ld      b, EP_MAXEXT
epfh_lp:
        push    af
        push    bc
        call    ep_xptr
        ld      e, (hl)
        inc     hl
        ld      d, (hl)                 ; de = start
        ld      a, e
        cp      0ffh
        jr      nz, epfh_u
        ld      a, d
        cp      0ffh
        jr      z, epfh_next            ; unused slot
epfh_u:
        ld      bc, 3
        add     hl, bc                  ; +4 owner
        ld      a, (hl)
        or      a
        jr      z, epfh_next            ; free region
        ld      a, (EP_TMPB)
        or      a
        jr      nz, epfh_id
        ld      hl, (EP_RQP)
        or      a
        sbc     hl, de                  ; page - start
        jr      nz, epfh_next
        jr      epfh_hit
epfh_id:
        inc     hl
        inc     hl                      ; +6 id
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      hl, (EP_RQP)
        or      a
        sbc     hl, de
        jr      nz, epfh_next
epfh_hit:
        pop     bc
        pop     af
        or      a
        ret
epfh_next:
        pop     bc
        pop     af
        inc     a
        djnz    epfh_lp
        scf
        ret

; ---------------------------------------------------------------
; ep_free_entry (internal): A = slot of an allocated
; extent. Zeroes its header, converts it back to a free
; region, coalesces. -> DE = pages freed.
; ---------------------------------------------------------------
ep_free_entry:
        ld      (EP_CUR), a
        call    ep_xptr
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      (EP_KEYSRC), de         ; start
        inc     hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      (EP_DESC), de           ; count
        ld      a, (EP_CUR)
        call    ep_zero_hdr
        ld      hl, (EP_KEYSRC)
        ld      de, (EP_DESC)
        ld      a, (EP_CUR)
        call    ep_setfree
        ld      hl, (EP_USED)
        ld      de, (EP_DESC)
        or      a
        sbc     hl, de
        ld      (EP_USED), hl
        call    ep_coalesce
        ld      de, (EP_DESC)
        ret

; ep_coalesce: merge adjacent free regions until stable.
ep_coalesce:
epco_lp:
        xor     a
        ld      (EP_TMPB), a            ; changed = 0
        ld      a, (EP_XHEAD)
        ld      (EP_CUR), a
epco_w:
        ld      a, (EP_CUR)
        cp      0ffh
        jp      z, epco_chk
        call    ep_xown                 ; owner
        or      a
        jp      nz, epco_next
        ld      a, (EP_CUR)
        call    ep_xnext
        ld      a, (hl)                 ; sort-next
        cp      0ffh
        jp      z, epco_chk
        ld      (EP_TMP2), a            ; next slot
        call    ep_xown
        or      a
        jr      nz, epco_next           ; next not free
        call    ep_curptr
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        inc     hl
        ld      c, (hl)
        inc     hl
        ld      b, (hl)                 ; bc = count(cur)
        ex      de, hl                  ; hl = start(cur)
        add     hl, bc                  ; end(cur)
        ld      (EP_KEYSRC), hl         ; stash it: ep_xptr
                                        ; clobbers DE, so the
                                        ; end cannot ride in
                                        ; DE across the call
                                        ; (that was a real bug:
                                        ; coalesce never merged)
        ld      a, (EP_TMP2)
        call    ep_xptr
        ld      a, (hl)
        inc     hl
        ld      h, (hl)
        ld      l, a                    ; hl = start(next)
        ld      de, (EP_KEYSRC)
        or      a
        sbc     hl, de
        jr      nz, epco_next           ; not adjacent
        ld      a, (EP_TMP2)
        call    ep_xptr
        ld      bc, 2
        add     hl, bc                  ; next +2 count
        ld      e, (hl)
        inc     hl
        ld      d, (hl)                 ; de = count(next)
        push    de
        ld      bc, 6
        add     hl, bc                  ; next +9 sort-next
        ld      a, (hl)
        ld      (EP_SV0), a
        pop     de
        call    ep_curptr
        ld      bc, 2
        add     hl, bc                  ; cur +2 count
        ld      a, (hl)
        add     a, e
        ld      (hl), a
        inc     hl
        ld      a, (hl)
        adc     a, d
        ld      (hl), a                 ; count(cur) +=
        ld      bc, 6
        add     hl, bc                  ; cur +9
        ld      a, (EP_SV0)
        ld      (hl), a                 ; sort(cur) = sort(nx)
        ld      a, (EP_TMP2)
        call    ep_xptr
        ld      (hl), 0ffh
        inc     hl
        ld      (hl), 0ffh              ; next slot unused
        ld      a, 1
        ld      (EP_TMPB), a            ; changed
        jp      epco_w                  ; recheck same cur
epco_next:
        ld      a, (EP_CUR)
        call    ep_xnext
        ld      a, (hl)
        ld      (EP_CUR), a
        jp      epco_w
epco_chk:
        ld      a, (EP_TMPB)
        or      a
        jp      nz, epco_lp
        ret

; ---------------------------------------------------------------
; Service 7: free. A = 0: HL = head page; A = 1: HL = id.
; Reserved and named extents are refused (7); named ones
; go through the name layer so the ledger stays
; consistent.
; ---------------------------------------------------------------
ep_free:
        ld      (EP_TMP2), a
        call    ep_ckinit
        ret     c
        ld      a, (EP_TMP2)
        call    ep_find_head
        jr      c, epfr_nf
        ld      (EP_CUR), a
        call    ep_xptr
        ld      bc, 5
        add     hl, bc                  ; flags
        ld      a, (hl)
        and     EPF_RSV | EPF_NAMED
        jr      nz, epfr_rsv
        ld      a, (EP_CUR)
        call    ep_free_entry
        or      a
        ret
epfr_nf:
        ld      a, 6
        scf
        ret
epfr_rsv:
        ld      a, 7
        scf
        ret

; ---------------------------------------------------------------
; ep_pay: HL = entry ptr -> HL = payload bytes of the
; extent (count * 4096 - 16), saturated at 0FFFFh.
; Saturation is exact for the transfer engine: a payload
; above 64 KB can never be the binding limit for a
; 16-bit offset + 16-bit length pair, and treating it as
; 0FFFFh still ends the transfer at the true extent end
; (the short-transfer return reports what moved).
; ---------------------------------------------------------------
ep_pay:
        ld      bc, 2
        add     hl, bc
        ld      e, (hl)
        inc     hl
        ld      d, (hl)                 ; de = count
        ld      a, d
        or      a
        jr      nz, epp_sat             ; count >= 256
        ld      a, e
        cp      17
        jr      nc, epp_sat
        add     a, a
        add     a, a
        add     a, a
        add     a, a                    ; count << 4
        ld      h, a
        ld      l, 0                    ; count * 4096
        ld      de, 16
        or      a
        sbc     hl, de                  ; - header
        ret
epp_sat:
        ld      hl, 0ffffh
        or      a
        ret

; ---------------------------------------------------------------
; Services 8/9: read / write. HL = transfer descriptor
; (16 B in main memory):
;   +0 start page or id, +2 byte count, +4 memory address,
;   +6 offset within the extent (payload bytes from the
;   extent head), +8 flags (bit0 id given, bit1 trigger
;   follows), +10..+13 trigger id (must be 0 in v1),
;   +14 reserved.
; -> HL = bytes actually transferred (short at the
; extent's end). The payload is one linear EMM stream
; (see the file header), so a transfer is a single
; address set + byte loop once the offset is resolved.
; ---------------------------------------------------------------
ep_read:
        xor     a
        jr      epx_go
ep_write:
        ld      a, 1
epx_go:
        ld      (EP_XDIR), a
        call    ep_ckinit
        ret     c
        ld      (EP_DESC), hl
        ld      bc, 8
        add     hl, bc                  ; +8 flags
        ld      a, (hl)
        ld      (EP_TMPB), a
        bit     1, a
        jp      nz, epx_err9
        inc     hl
        inc     hl                      ; +10 trigger id
        ld      e, 4
epx_tl:
        ld      a, (hl)
        or      a
        jp      nz, epx_err9
        inc     hl
        dec     e
        jr      nz, epx_tl
        ld      hl, (EP_DESC)
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      (EP_KEYSRC), de         ; start / id
        inc     hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      (EP_REM), de            ; bytes requested
        inc     hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      (EP_MEM), de            ; memory address
        inc     hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      (EP_TOT), de            ; offset
        ; resolve the extent (find_head wants the mode in
        ; A; it stores it over EP_TMPB, which by then holds
        ; exactly that bit - the trigger bits are checked)
        ld      a, (EP_TMPB)
        and     01h
        ld      hl, (EP_KEYSRC)
        call    ep_find_head
        jp      c, epx_err6
        ld      (EP_CUR), a
        ; payload and remaining-in-extent from the offset
        call    ep_xptr
        call    ep_pay                  ; hl = payload
        ex      de, hl                  ; de = payload
        ld      hl, (EP_TOT)            ; offset
        or      a
        sbc     hl, de                  ; offset - payload
        jr      nc, epx_err2            ; offset beyond end
        ; hl = offset - payload (negative); avail = -hl
        ld      a, l                    ; negate hl
        cpl
        ld      l, a
        ld      a, h
        cpl
        ld      h, a
        inc     hl                      ; hl = avail
        ; seg = min(avail, requested)
        ld      de, (EP_REM)
        or      a
        sbc     hl, de                  ; avail - requested
        jr      nc, epx_seg             ; avail >= req: de
        add     hl, de                  ; seg = avail
        ex      de, hl                  ; de = seg
epx_seg:
        ld      a, d
        or      e
        jr      z, epx_zero             ; nothing to move
        push    de                      ; [seg]
        ; EMM byte address = head*4096 + 16 + offset:
        ; v = offset + 16 (17-bit), page += v >> 12,
        ; byte = v & 0FFFh
        ld      hl, (EP_TOT)
        ld      bc, 16
        add     hl, bc                  ; v; carry = bit16
        ld      a, 0
        adc     a, a                    ; a = bit16
        ld      (EP_TMP2), a
        ld      a, h
        and     0fh
        ld      d, a                    ; byte bits 8..11
        ld      e, l                    ; byte bits 0..7
        push    de                      ; [byte offset]
        ld      a, h
        srl     a
        srl     a
        srl     a
        srl     a                       ; v >> 12 (low part)
        ld      e, a
        ld      a, (EP_TMP2)
        or      a
        jr      z, epx_pa
        ld      a, e
        add     a, 16
        ld      e, a
epx_pa:
        ld      d, 0
        ld      a, (EP_CUR)
        push    de                      ; page delta
        call    ep_xptr                 ; (destroys de:
        pop     de                      ; B3-found alias bug,
        ld      a, (hl)                 ; offset >= 4096)
        inc     hl
        ld      h, (hl)
        ld      l, a                    ; extent head page
        add     hl, de                  ; segment page
        pop     de                      ; byte offset
        call    ep_setaddr
        pop     de                      ; [seg] byte count
        push    de                      ; [seg: total]
        ld      hl, (EP_MEM)
        ld      bc, EMM_D
        ld      a, (EP_XDIR)
        or      a
        jr      nz, epx_wr
epx_rd:
        in      a, (c)
        ld      (hl), a
        inc     hl
        dec     de
        ld      a, d
        or      e
        jr      nz, epx_rd
        jr      epx_done
epx_wr:
        ld      a, (hl)
        out     (c), a
        inc     hl
        dec     de
        ld      a, d
        or      e
        jr      nz, epx_wr
epx_done:
        pop     hl                      ; total transferred
        or      a
        ret
epx_zero:
        ld      hl, 0
        or      a
        ret
epx_err2:
        ld      a, 2
        scf
        ret
epx_err6:
        ld      a, 6
        scf
        ret
epx_err9:
        ld      a, 9
        scf
        ret

; ---------------------------------------------------------------
; Service 10: resolve. A = 0: HL = page -> HL = extent id
; (the extent containing the page). A = 1: HL = id ->
; HL = head page.
; ---------------------------------------------------------------
ep_resolve:
        ld      (EP_TMPB), a
        call    ep_ckinit
        ret     c
        ld      (EP_KEYSRC), hl
        ld      a, (EP_TMPB)
        or      a
        jr      nz, eprs_byid
        xor     a
        ld      b, EP_MAXEXT
eprs_lp:
        push    af
        push    bc
        call    ep_xptr
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      (EP_DESC), de           ; start
        inc     hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      (EP_TOT), de            ; count
        inc     hl
        ld      a, (hl)                 ; owner
        or      a
        jr      z, eprs_next
        ld      hl, (EP_KEYSRC)         ; page
        ld      de, (EP_DESC)
        or      a
        sbc     hl, de                  ; page - start
        jr      c, eprs_next
        ld      de, (EP_TOT)
        sbc     hl, de                  ; - count (carry
                                        ; clear: no borrow)
        jr      nc, eprs_next
        pop     bc
        pop     af
        call    ep_xptr
        ld      bc, 6
        add     hl, bc                  ; +6 id
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ex      de, hl                  ; hl = id
        or      a
        ret
eprs_next:
        pop     bc
        pop     af
        inc     a
        djnz    eprs_lp
        jr      eprs_nf
eprs_byid:
        ld      a, 1
        ld      hl, (EP_KEYSRC)
        call    ep_find_head
        jr      c, eprs_nf
        call    ep_xptr
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ex      de, hl                  ; hl = head page
        or      a
        ret
eprs_nf:
        ld      a, 6
        scf
        ret

; ---------------------------------------------------------------
; Service 11: info. A = 0: HL = head page; A = 1: HL = id.
; -> HL = head page, DE = total pages, B = flags,
; C = owner.
; ---------------------------------------------------------------
ep_info:
        ld      (EP_TMPB), a
        call    ep_ckinit
        ret     c
        ld      a, (EP_TMPB)
        call    ep_find_head
        jr      c, epin_nf
        call    ep_xptr
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      (EP_MEM), de            ; head page
        inc     hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      (EP_REM), de            ; total pages
        inc     hl
        ld      a, (hl)                 ; owner
        ld      c, a
        inc     hl
        ld      a, (hl)                 ; flags
        ld      b, a
        ld      hl, (EP_MEM)
        ld      de, (EP_REM)
        or      a
        ret
epin_nf:
        ld      a, 6
        scf
        ret

; ---------------------------------------------------------------
; Service 12: reap. A = owner byte: free every extent the
; owner holds (named ones lose their ledger entries
; too), bump the user generation. -> HL = pages freed.
; ---------------------------------------------------------------
ep_reap:
        ld      (EP_RQO), a
        call    ep_ckinit
        ret     c
        ld      a, (EP_RQO)
        or      a
        jp      z, eprp_rsv
        cp      0ffh
        jp      z, eprp_rsv
        cp      0feh
        jp      z, eprp_bad
        ld      hl, 0
        ld      (EP_RQP), hl
        xor     a
        ld      (EP_SV0), a
        ld      b, EP_MAXEXT
eprp_lp:
        push    bc
        ld      a, (EP_SV0)
        call    ep_xptr
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      a, e
        cp      0ffh
        jr      nz, eprp_u
        ld      a, d
        cp      0ffh
        jr      z, eprp_next
eprp_u:
        ld      bc, 3
        add     hl, bc                  ; +4 owner
        ld      a, (hl)
        ld      (EP_TMPB), a
        inc     hl                      ; +5 flags
        ld      a, (hl)
        ld      (EP_TMP2), a
        ld      a, (EP_TMPB)
        ld      hl, EP_RQO
        cp      (hl)
        jr      nz, eprp_next
        ld      a, (EP_TMP2)
        bit     2, a                    ; NAMED?
        jr      z, eprp_free
        ld      a, (EP_SV0)
        call    ep_xptr
        ld      bc, 8
        add     hl, bc                  ; +8 ledger index
        ld      a, (hl)
        cp      0ffh
        jr      z, eprp_free
        call    ep_nptr
        ld      (hl), 0                 ; clear the name
eprp_free:
        ld      a, (EP_SV0)
        push    af                      ; coalesce eats SV0
        call    ep_free_entry           ; -> DE pages
        pop     af
        ld      (EP_SV0), a
        ld      hl, (EP_RQP)
        add     hl, de
        ld      (EP_RQP), hl
eprp_next:
        pop     bc
        ld      a, (EP_SV0)
        inc     a
        ld      (EP_SV0), a
        djnz    eprp_lp
        ld      a, (EP_RQO)
        dec     a
        cp      EP_MAXUSER
        jr      nc, eprp_done
        call    ep_uptr
        push    hl
        ld      bc, 4
        add     hl, bc                  ; +4 generation
        inc     (hl)
        pop     hl
        ld      (hl), 0                 ; free the user slot
                                        ; too (study 5.3: bump
                                        ; generation and empty
                                        ; the slot)
eprp_done:
        ld      hl, (EP_RQP)
        or      a
        ret
eprp_rsv:
        ld      a, 7
        scf
        ret
eprp_bad:
        ld      a, 2
        scf
        ret

; ---------------------------------------------------------------
; ep_gapfree (rescan helper): free region HL = start,
; DE = size, linked after (EP_SVT); EP_SVT updated.
; No-op when no slot is available.
; ---------------------------------------------------------------
ep_gapfree:
        ld      (EP_KEYSRC), hl
        ld      (EP_DESC), de
        call    ep_newslot
        ret     c
        ld      (EP_TMPB), a
        ld      hl, (EP_KEYSRC)
        ld      de, (EP_DESC)
        ld      a, (EP_TMPB)
        call    ep_setfree
        ld      a, (EP_SVT)
        ld      (EP_CUR), a
        ld      a, (EP_TMPB)
        call    ep_linkafter
        ld      a, (EP_TMPB)
        ld      (EP_SVT), a
        ret

; ---------------------------------------------------------------
; Service 1 mode 1: rescan. Rebuild the tables from the
; extent headers found in EMM (reservations are
; re-registered first). The name ledger is NOT restored
; (names are a main-memory convenience layer); reserved
; names are re-registered with the reservations.
; ---------------------------------------------------------------
ep_rescan:
        call    ep_probe
        jp      c, epr2_fail
        ld      (EP_CAP), hl
        call    ep_clear_tables
        call    ep_mkrserv
        ld      hl, EP_FIRSTFREE
        ld      (EP_USED), hl
        ld      (EP_TOT), hl            ; scan page = 41
        ld      (EP_REM), hl            ; prev end = 41
        ld      a, 5
        ld      (EP_SVT), a             ; last linked slot
epr2_lp:
        ld      hl, (EP_TOT)
        ld      de, (EP_CAP)
        or      a
        sbc     hl, de
        jp      nc, epr2_fin            ; page >= capacity
        ld      hl, (EP_TOT)
        ld      de, 0
        call    ep_setaddr
        ld      hl, EP_HDRB
        ld      bc, EMM_D
        ld      e, 16
epr2_rd:
        in      a, (c)
        ld      (hl), a
        inc     hl
        dec     e
        jr      nz, epr2_rd
        ld      hl, (EP_HDRB)           ; self page?
        ld      de, (EP_TOT)
        or      a
        sbc     hl, de
        jr      nz, epr2_skip
        ld      a, (EP_HDRB + 2)
        bit     0, a
        jr      z, epr2_skip
        bit     1, a                    ; extent head?
        jr      z, epr2_skip
        ld      hl, (EP_HDRB + 6)       ; extent length
        ld      a, h
        or      l
        jr      z, epr2_skip            ; length 0: invalid
        ; gap before this extent?
        ld      hl, (EP_TOT)
        ld      de, (EP_REM)
        or      a
        sbc     hl, de                  ; page - prev end
        jr      z, epr2_mk
        jr      c, epr2_mk
        ex      de, hl                  ; de = gap size
        ld      hl, (EP_REM)            ; gap start
        call    ep_gapfree
epr2_mk:
        call    ep_newslot
        jr      c, epr2_id              ; table full: finish
        ld      (EP_TMPB), a            ; extent slot
        ld      a, (EP_HDRB + 3)
        ld      (EP_RQO), a             ; owner
        xor     a
        ld      (EP_RQF), a             ; flags: plain
        ld      hl, (EP_TOT)
        ld      (EP_DESC), hl           ; stash scan page
        ld      hl, (EP_HDRB + 4)
        ld      (EP_TOT), hl            ; id for fillext
        ld      hl, (EP_DESC)           ; start
        ld      de, (EP_HDRB + 6)       ; count
        ld      a, (EP_TMPB)
        call    ep_fillext
        ld      a, (EP_SVT)
        ld      (EP_CUR), a
        ld      a, (EP_TMPB)
        call    ep_linkafter
        ld      a, (EP_TMPB)
        ld      (EP_SVT), a
        ld      hl, (EP_DESC)
        ld      de, (EP_HDRB + 6)
        add     hl, de
        ld      (EP_TOT), hl            ; next scan page
        ld      (EP_REM), hl            ; prev end
        ld      hl, (EP_USED)
        add     hl, de
        ld      (EP_USED), hl
        jp      epr2_lp
epr2_skip:
        ld      hl, (EP_TOT)
        inc     hl
        ld      (EP_TOT), hl
        jp      epr2_lp
epr2_fin:
        ld      hl, (EP_CAP)
        ld      de, (EP_REM)
        or      a
        sbc     hl, de                  ; trailing gap
        jr      z, epr2_id
        ex      de, hl                  ; de = gap size
        ld      hl, (EP_REM)
        call    ep_gapfree
epr2_id:
        ld      hl, 1
        ld      (EP_NEXTID), hl
        xor     a
        ld      b, EP_MAXEXT
epr2_il:
        push    af
        push    bc
        call    ep_xptr
        ld      e, (hl)                 ; unused slots carry
        inc     hl                      ; stale bytes: skip
        ld      d, (hl)                 ; them by start mark
        ld      a, e
        cp      0ffh
        jr      nz, epr2_iv
        ld      a, d
        cp      0ffh
        jr      z, epr2_in
epr2_iv:
        ld      bc, 5
        add     hl, bc                  ; +6 id (hl was +1)
        ld      e, (hl)
        inc     hl
        ld      d, (hl)                 ; de = id
        ld      a, d
        or      e
        jr      z, epr2_in              ; free / reserved
        ld      hl, (EP_NEXTID)
        or      a
        sbc     hl, de                  ; nextid - id
        jr      z, epr2_upd
        jr      nc, epr2_in             ; nextid > id: keep
epr2_upd:
        ex      de, hl                  ; hl = id
        inc     hl
        ld      (EP_NEXTID), hl
epr2_in:
        pop     bc
        pop     af
        inc     a
        djnz    epr2_il
        call    ep_setmagic
        or      a
        ret
epr2_fail:
        ld      a, 1
        scf
        ret
