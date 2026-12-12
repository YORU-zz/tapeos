; nmtest.inc - shared body of NMTESTA / NMTESTB
; (roadmap 140 acceptance: two resident programs
; cooperating through named pool areas, in either
; start order). The includer defines NM_ID ('A' / 'B').
;
; Each program runs the initialisation protocol
; (spec 2.8): ENSURE the EMM area "NMDEMO" (64 blocks)
; and the main-memory mailbox "NMSHARE" (1 block). The
; first to run creates both (A = 0) and initialises the
; contents; the second finds both (A = 1), verifies the
; first program's marks, and increments the shared
; counter. Neither program knows an address or a page
; in advance: everything comes from the name service,
; and the EMM payload moves through the EPADR transfer
; services with the saved head page.
;
; Result block at 0xE640 for the harness:
;   +0..3 "NMOK"   +4 fail stage (0 = pass)
;   +5 QUERY mask  +6 ENSURE flag (EMM)  +7 flag (MM)
;   +8 head page   +9 size blocks (lo)   +10 MM addr hi
;   +11 shared counter after this run
;   +12 creator id +13 joiner id (0 when creator)
;   +14 FIND RAMDISK head (0)  +15 its size hi (1)
; The joiner's run overwrites the creator's block, so
; the harness sees the completed cooperation; the
; creator byte proves which order ran.

        org     04000h

IOCS_BASE       equ     0e400h
C_EPADR         equ     IOCS_BASE + 3 * 34
NMRES           equ     0e640h

        jp      nmtest

nmtest:
        ld      hl, sig_nmok
        ld      de, NMRES
        ld      bc, 4
        ldir
        ld      hl, NMRES + 4
        ld      de, NMRES + 5
        ld      bc, 11
        ld      (hl), 0
        ldir
        ; ---- QUERY ----
        call    nm_query
        jp      c, f1
        cp      1                       ; table version
        jp      nz, f1
        ld      a, l
        ld      (NMRES + 5), a          ; kind mask
        and     3
        cp      3                       ; session ran N I
        jp      nz, f1
        ; ---- ENSURE EMM area ----
        ld      hl, nm_demo
        ld      a, 1                    ; kind 1: EMM pool
        ld      de, 64                  ; blocks
        call    nm_ensure
        jp      c, f2
        ld      (NMRES + 6), a          ; created / existed
        ld      (head), hl
        ld      a, l
        ld      (NMRES + 8), a
        ld      a, e
        ld      (NMRES + 9), a
        ld      a, d
        or      a
        jp      nz, f2                  ; size must be 64
        ld      a, e
        cp      64
        jp      nz, f2
        ; ---- ENSURE MM mailbox ----
        ld      hl, nm_share
        xor     a                       ; kind 0: MM pool
        ld      de, 1
        call    nm_ensure
        jp      c, f3
        ld      (NMRES + 7), a
        ld      (mbox), hl
        ld      a, h
        ld      (NMRES + 10), a
        ; both flags must agree (same start order side)
        ld      a, (NMRES + 6)
        ld      b, a
        ld      a, (NMRES + 7)
        cp      b
        jp      nz, f3
        ; ---- FIND the reservation through the same
        ; ledger the Z command lists ----
        ld      hl, nm_rd
        ld      a, 1
        call    nm_find
        jp      c, f4
        ld      a, l
        ld      (NMRES + 14), a         ; head page 0
        ld      a, d
        ld      (NMRES + 15), a         ; 256 blocks: hi 1
        ; ---- FIND NMDEMO again: same head ----
        ld      hl, nm_demo
        ld      a, 1
        call    nm_find
        jp      c, f4
        ld      de, (head)
        or      a
        sbc     hl, de
        jp      nz, f4
        ; ---- creator or joiner ----
        ld      a, (NMRES + 6)
        or      a
        jr      nz, joiner
        ; creator: initialise payload + mailbox
        ld      hl, payload
        ld      de, buf
        ld      bc, 8
        ldir
        ld      a, NM_ID
        ld      (buf + 7), a
        call    ep_write8
        jp      c, f5
        ld      hl, (mbox)
        ld      (hl), NM_ID
        inc     hl
        ld      (hl), 1
        ld      a, 1
        ld      (NMRES + 11), a         ; counter = 1
        ld      a, NM_ID
        ld      (NMRES + 12), a
        ret
joiner:
        call    ep_read8
        jp      c, f6
        ld      hl, buf
        ld      de, payload
        ld      b, 6                     ; "NMDEMO" magic
j_cmp:
        ld      a, (de)
        cp      (hl)
        jp      nz, f6
        inc     hl
        inc     de
        djnz    j_cmp
        ld      a, (buf + 6)            ; counter
        cp      1
        jp      nz, f6
        ld      a, (buf + 7)            ; creator id
        cp      NM_ID
        jp      z, f6                   ; must be the other
        ld      (NMRES + 12), a
        ld      a, NM_ID
        ld      (NMRES + 13), a
        ld      hl, (mbox)              ; mailbox agrees
        ld      a, (hl)
        ld      b, a
        ld      a, (NMRES + 12)
        cp      b
        jp      nz, f7
        inc     hl
        ld      a, (hl)
        cp      1
        jp      nz, f7
        ld      (hl), 2
        ld      a, 2                    ; counter -> 2
        ld      (buf + 6), a
        ld      (NMRES + 11), a
        call    ep_write8
        jp      c, f7
        ret
f1:
        ld      a, 0e1h
        jr      fail
f2:
        ld      a, 0e2h
        jr      fail
f3:
        ld      a, 0e3h
        jr      fail
f4:
        ld      a, 0e4h
        jr      fail
f5:
        ld      a, 0e5h
        jr      fail
f6:
        ld      a, 0e6h
        jr      fail
f7:
        ld      a, 0e7h
fail:
        ld      (NMRES + 4), a
        ret

; ep_write8 / ep_read8: 8 bytes at buf <-> payload
; offset 0 of the saved head page, through EPADR
; services 9 / 8 with a transfer descriptor.
ep_write8:
        ld      a, 9
        jr      ep_xfer
ep_read8:
        ld      a, 8
ep_xfer:
        ld      (svcix), a
        call    C_EPADR
        ret     c
        ld      (tbl), hl
        ld      hl, desc
        ld      de, (head)
        ld      (hl), e
        inc     hl
        ld      (hl), d
        inc     hl
        ld      (hl), 8                  ; length
        inc     hl
        ld      (hl), 0
        inc     hl
        ld      de, buf
        ld      (hl), e
        inc     hl
        ld      (hl), d
        inc     hl
        xor     a
        ld      b, 10                   ; offset + reserved
epx_z:
        ld      (hl), a
        inc     hl
        djnz    epx_z
        ld      a, (svcix)
        ld      hl, (tbl)
        add     a, a
        ld      e, a
        ld      d, 0
        add     hl, de
        inc     hl
        inc     hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ex      de, hl
        ld      (fn), hl
        ld      hl, desc
        push    hl
        ld      hl, (fn)
        ex      (sp), hl
        ret

        include "src/nmlib.inc"

sig_nmok:
        db      "NMOK"
nm_demo:
        db      "NMDEMO    "
nm_share:
        db      "NMSHARE   "
nm_rd:
        db      "RAMDISK   "
payload:
        db      "NMDEMO", 1, 0          ; magic, count, id
head:
        dw      0
mbox:
        dw      0
tbl:
        dw      0
fn:
        dw      0
svcix:
        db      0
desc:
        ds      16
buf:
        ds      8
