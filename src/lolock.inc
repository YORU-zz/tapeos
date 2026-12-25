; lolock.inc - LO0: lock ledger check (B12,
; spec 3.7.7).  The binding record LOOPREC at
; 0E4D6h (looprec.inc) is the ledger: while a
; file is bound to LO0:, rewriting, renaming or
; deleting its backing file would move or free
; the extent the device streams, so the file
; layer refuses those operations.  The check is
; by (backing drive, extent start), not by name:
; a same-named file in another directory (a
; different extent) is not locked, and a hard
; link to the bound extent is locked under
; every name.  Enforcement points: FS_WRITE /
; FS_ALLOC (fs_core.inc), FS2 ALLOC / DELETE /
; RENAME (fs2_core.inc / fs2utl.inc), the ver.0
; DEL / REN program bodies, and FORMAT of the
; backing drive (fs_core dir_init / fs2_format).
; Raw-device writes to the backing volume itself
; (DD of=FD0:) stay possible by design: that is
; the device layer, below the file layer, exactly
; like writing the bound image through LO0:.
; X1 only: LOOPREC has no MZ / PC-8801 home and
; USELOOP does not ship there, so includers on
; those targets assemble this out.
;
; lo_lock_chk: a = drive, de = extent start
; (16-bit; FD/RD extents never pass record
; 65535).  Carry set = locked (bound file).
; Preserves bc/de/hl.
lo_lock_chk:
        push    hl
        push    de
        push    bc
        ld      c, a
        ld      hl, (0e4d6h)            ; "LO" magic
        ld      de, 04f4ch
        or      a
        sbc     hl, de
        jr      nz, llc_no
        ld      hl, (0e4d6h + 2)        ; l = ver, h = flags
        dec     l
        jr      nz, llc_no              ; version 1 only
        ld      a, h
        rra
        jr      nc, llc_no              ; not bound
        ld      a, (0e4d6h + 4)         ; backing drive
        cp      c
        jr      nz, llc_no
        pop     bc                      ; restore de (the
        pop     de                      ; magic compare
        push    de                      ; clobbered it)
        push    bc
        ld      a, d
        or      e
        jr      z, llc_no               ; empty extent
        ld      hl, (0e4d6h + 6)        ; start LE32 low
        or      a
        sbc     hl, de
        jr      nz, llc_no
        ld      a, (0e4d6h + 8)         ; start high = 0
        ld      hl, 0e4d6h + 9
        or      (hl)
        jr      nz, llc_no
        pop     bc
        pop     de
        pop     hl
        scf                             ; locked
        ret
llc_no:
        pop     bc
        pop     de
        pop     hl
        or      a
        ret

