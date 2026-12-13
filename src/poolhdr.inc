; poolhdr.inc - 9000H pool header helpers (roadmap 105,
; interface-spec 2.13).
;
; Modules that live in the 0x9000 pool (SCMCORE, CFIO,
; EDIS) carry an 8-byte pool header at +24, after their
; 24-byte entry/gate header (the gate offsets are a
; published contract and do not move):
;   +24  module ID, 4 ASCII bytes ("SCMC"/"CFIO"/"EDIS")
;   +28  destructive-load flag (image carries 0; the
;        loader sets it when the load overwrote a
;        different recognised pool occupant)
;   +29  pool header version (1)
;   +30  reserved (2 bytes, zero)
;   +32  module code
; Other pool occupants: the main-memory pool ("TMEM"
; magic at +0, spec 2.5) and legacy modules without a
; pool header (recognised by their gate magic "SC"/"CF"
; at +0).  Anything else is unknown.
;
; Loaders include this file once and use:
;   pool_resident  HL = own ID string -> carry clear if
;                  the resident occupant is that module
;                  (pool header ID or legacy magic)
;   pool_destr     HL = own ID string -> A = 1 if
;                  overwriting the occupant would destroy
;                  a different recognised module/pool,
;                  else 0.  Call before loading, save A.
;   pool_apply     A = saved pool_destr result; after a
;                  verified load, records it in the new
;                  image's destructive-load flag (a legacy
;                  image has no header and is skipped).
; All three clobber AF, BC, DE, HL.  The own ID's first
; two characters double as the legacy gate magic
; ("SCMC" -> "SC", "CFIO" -> "CF"; EDIS has no legacy
; magic and "ED" never matches one).

pool_resident:
        ld      (pool_own), hl
        ld      a, (0901dh)             ; pool header ver.
        cp      1
        jr      nz, pool_rleg
        ld      hl, 09018h              ; resident ID
        ld      de, (pool_own)
        call    pool_cmp4
        jr      z, pool_rok
pool_rleg:
        ld      hl, (pool_own)
        ld      a, (09000h)
        cp      (hl)
        jr      nz, pool_rbad
        inc     hl
        ld      a, (09001h)
        cp      (hl)
        jr      nz, pool_rbad
pool_rok:
        or      a
        ret
pool_rbad:
        scf
        ret

pool_destr:
        ld      (pool_own), hl
        ld      hl, 09000h              ; main-memory pool?
        ld      de, pool_tmem
        call    pool_cmp4
        jr      z, pool_d1
        ld      a, (0901dh)             ; pool header ver.
        cp      1
        jr      nz, pool_legacy
        ld      hl, 09018h              ; ID printable?
        ld      b, 4
pool_pl:
        ld      a, (hl)
        cp      021h
        jr      c, pool_legacy
        cp      07fh
        jr      nc, pool_legacy
        inc     hl
        djnz    pool_pl
        ld      hl, 09018h              ; ID == own?
        ld      de, (pool_own)
        call    pool_cmp4
        jr      z, pool_d0
        jr      pool_d1                  ; other pool module
pool_legacy:
        ld      hl, (pool_own)          ; own legacy magic?
        ld      a, (09000h)
        cp      (hl)
        jr      nz, pool_other
        inc     hl
        ld      a, (09001h)
        cp      (hl)
        jr      z, pool_d0
pool_other:
        ld      a, (09000h)             ; legacy "SC"?
        cp      'S'
        jr      nz, pool_cf
        ld      a, (09001h)
        cp      'C'
        jr      z, pool_d1
pool_cf:
        ld      a, (09000h)             ; legacy "CF"?
        cp      'C'
        jr      nz, pool_d0
        ld      a, (09001h)
        cp      'F'
        jr      nz, pool_d0
pool_d1:
        ld      a, 1
        ret
pool_d0:
        xor     a
        ret

pool_apply:
        or      a
        ret     z
        ld      a, (0901dh)             ; new image header?
        cp      1
        ret     nz                      ; legacy: no flag
        ld      a, 1
        ld      (0901ch), a             ; destructive flag
        ret

; pool_cmp4: HL, DE -> Z if the 4 bytes are equal.
pool_cmp4:
        ld      b, 4
pool_c4:
        ld      a, (de)
        cp      (hl)
        ret     nz
        inc     hl
        inc     de
        djnz    pool_c4
        ret

pool_tmem:
        db      "TMEM"
pool_own:
        dw      0
