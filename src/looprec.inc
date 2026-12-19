; looprec.inc - LO0: loop-device binding record
; (spec 3.7.7, CFIO version 9).  The record lives
; in work-page RAM at 0E4D6h (ENVST + 38, past the
; LASTPROG record, before the FSM scratch at
; 0E4FCh; address ledger spec 2.2), so the binding
; survives program return / front restore like the
; ENV state, and a reset simply unbinds (the magic
; is gone).  USELOOP writes it; the CFIO loop
; overlay (.CFLOOVL) reads it at open.  One loop
; device (LO0:) in this version: the record is
; 38 bytes and there is no second hole of that
; size in the work page (LO1: is a stated empty
; cell, spec 3.7.7).
;
;   +0  "LO" magic
;   +2  version (1)
;   +3  flags: bit0 bound, bit1 read-only,
;       bit2 backing volume is FS1 ver.1
;   +4  backing drive (0 FD0, 1 RD0, 2 RD1)
;   +5  reserved (0)
;   +6  backing file start sector LE32
;   +10 backing file size bytes LE32
;   +14 total blocks LE32 (ceil(size / 256); the
;       raw stream length is total * 256, the
;       tail of the last sector reads as stored
;       and a partial write zero-pads it, exactly
;       like the raw FD/RD volumes)
;   +18 volume fingerprint: MINFO descriptor
;       checksum LE16 (lo_fprint below) and the
;       MINFO total LE16, taken at bind time.
;       The overlay re-checks both at open, so a
;       swapped medium is refused instead of
;       silently pointing into another disk (the
;       cwd precedent, spec 3.7.4).  A swap to a
;       medium with an identical descriptor is
;       not detectable: detach before swapping.
;   +22 backing file name, 16 bytes space-padded
;       (display only; the extent above is the
;       binding, so the bound file must not be
;       rewritten, renamed or deleted while
;       bound - there is no lock registry yet)
LOOPREC         equ     0e4d6h
LO_VER          equ     2
LO_FLAGS        equ     3
LO_DRV          equ     4
LO_START        equ     6
LO_SIZE         equ     10
LO_BLOCKS       equ     14
LO_FPRINT       equ     18
LO_VTOTAL       equ     20
LO_NAME         equ     22
LO_RECSZ        equ     38

; lo_fprint: HL = 16-byte MINFO descriptor ->
; HL = checksum (hash = hash * 33 + byte).
; Destroys A, B, DE.
lo_fprint:
        ld      de, 0                   ; hash
        ld      b, 16
lof_lp:
        push    bc
        push    hl
        ld      a, (hl)                 ; byte
        ld      h, d
        ld      l, e
        add     hl, hl                  ; x2
        add     hl, hl                  ; x4
        add     hl, hl                  ; x8
        add     hl, hl                  ; x16
        add     hl, hl                  ; x32
        add     hl, de                  ; x33
        ld      e, a
        ld      d, 0
        add     hl, de
        ex      de, hl                  ; de = hash
        pop     hl
        inc     hl
        pop     bc
        djnz    lof_lp
        ex      de, hl
        ret

; lo_bound: carry clear when the record holds a
; live binding (magic, version, bound flag).
lo_bound:
        ld      hl, LOOPREC
        ld      a, (hl)
        cp      'L'
        jr      nz, lob_no
        inc     hl
        ld      a, (hl)
        cp      'O'
        jr      nz, lob_no
        inc     hl
        ld      a, (hl)
        cp      1
        jr      nz, lob_no
        inc     hl
        ld      a, (hl)
        and     1
        jr      z, lob_no
        or      a
        ret
lob_no:
        scf
        ret
