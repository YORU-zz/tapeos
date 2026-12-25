; fs2_core.inc - FS1 ver.1 file layer (spec 3.7.2).
;
; The ver.1 implementation body.  It does not live in the
; resident nucleus: the X1 nucleus had 288 bytes free under
; its 9,216-byte cap when this landed (measured 2026-12-15),
; and the ver.1 layer is about 4 KB, so it is an FSMOD
; module (spec 3.7.3): the FSMVEN registry row claims
; descriptor generation 3 + flags bit0/bit1, the veneer
; loads this body as the TOSD file FS2MOD
; into the driver resident area (0D000h; 3,968 usable
; bytes - the top 128 bytes are stack room under STACKTOP
; 0E000h) on boot / on demand, calls its probe entry
; (the three-point validation, v_open below) to claim the
; volume, and dispatches the FS2 services (table v5
; entries 19-27, RST 08H 53H-5BH) into it.  The EMM pool driver (EPOOL)
; shares the area and the two evict each other; both reload
; on magic mismatch (EPADR reloads EPOOL, the FSMVEN
; veneer reloads FS2MOD), and all FS2 state that must survive
; eviction (the ALLOC/COMMIT pending state) lives in the
; parameter block in work-page RAM, not in the area.  The
; utility entries live in a separate overlay (FS2UTL,
; this file with FS2_UTL defined plus fs2utl.inc) loaded
; into the driver-area seat (0D000h) for FORMAT / ENUM /
; RENAME / REBUILD only, so the hot body fits the area.
; Split again 2026-12-23 for the HD0: file layer: the
; write classes (ALLOC / COMMIT / DELETE / MKDIR /
; RMDIR / LINK) live in FS2WRT (this file with FS2_WRT
; defined, caps 40h, the FS1WRT shape), the main module
; keeps probe / find / path / compat, and the room freed
; carries drive 3 = HD0: (the SASI HDD through the
; resident HDDRV, spec 2.17; raw geometry, descriptor
; block 0, total at most 65535 blocks = just under
; 16 MB because block numbers are 16 bits internally;
; a larger disk is used up to that volume total).
;
; The including file defines, before the include:
;   IOCS_BASE  IOCS table address (0E400h)
;   DIRBUF     256-byte directory buffer
;   IDXBUF     256-byte free-index buffer
;   FS2PB      64-byte parameter block (work page; FSMPB)
;   FSMSCR     141-byte module scratch (visited/stack;
;              the volume cells v_* live at +128..)
; and provides the entry table.  Block numbers are handled
; as 16 bits internally: every current medium (FD 1280 /
; 2464 records, RAMDISK at most 256 blocks) fits, the
; 32-bit on-disk fields are written with zero high halves,
; and a volume whose total or root exceeds 16 bits is
; refused as read-only by the detection.  File sizes are
; 32 bits end to end.
;
; Parameter block (FSMPB, spec 3.7.3; FS2PB old name):
;   +0   drive (0 = FD, 1 = RAMDISK) in/out
;   +1   flags in: ALLOC bit0 no-reuse, bit1 reserve-max;
;        PATH out: bit0 exists, bit1 directory, bit2
;        trailing slash was present;
;        compat LOAD in: bit3 load-address override
;   +2   name, 16 bytes space-padded (case preserved)
;   +18  directory head block LE32 (0 = root; PATH: cwd in,
;        parent directory out)
;   +22  start block LE32 out
;   +26  size LE32 in/out (ALLOC: bytes to reserve;
;        COMMIT: exact bytes; FORMAT: total override or 0)
;   +30  load address LE16 in/out
;   +32  mtime LE32 out (FAT pack, 0 = unknown)
;   +36  pointer LE16 in (PATH: path string; LINK: new
;        name 16 bytes; compat WRITE: source address)
;   +38  second directory head LE32 in (LINK: new parent)
;   +42  attribute in/out (bit0 dir, bit1 read-only,
;        bit2 hidden)
;   +43  ALLOC/COMMIT pending state (module-owned; the
;        caller must not touch PB between ALLOC and COMMIT)
; ---------------------------------------------------------------
PB_DRV          equ     0
PB_FLAG         equ     1
PB_NAME         equ     2
PB_DIR          equ     18
PB_START        equ     22
PB_SIZE         equ     26
PB_LOAD         equ     30
PB_MTIME        equ     32
PB_PTR          equ     36
PB_DIR2         equ     38
PB_ATTR         equ     42
PB_STATE        equ     43

C_DREAD2        equ     IOCS_BASE + 3 * 15
C_DWRITE2       equ     IOCS_BASE + 3 * 16
C_RTGET2        equ     IOCS_BASE + 3 * 22
C_RREAD2        equ     IOCS_BASE + 3 * 24
C_RWRITE2       equ     IOCS_BASE + 3 * 25
C_MINFO2        equ     IOCS_BASE + 3 * 31

ATTR_DIR        equ     1
ATTR_RO         equ     2

; ---------------------------------------------------------------
; Block I/O.  de = block, hl = buffer.  The IOCS seats
; preserve bc/de/hl and return carry on error.
; ---------------------------------------------------------------
v_read:
        ld      a, (v_drv)
        or      a
        jp      z, C_DREAD2
        cp      3
        ld      a, 1
        jr      nc, v_xio               ; HD0:/LO0:
        xor     a
        jr      v_rdio
v_write:
        ld      a, (v_drv)
        or      a
        jp      z, C_DWRITE2
        cp      3
        ld      a, 2
        jr      nc, v_xio
        ld      a, 1
        jr      v_rdio
v_xio:
        ld      b, a                    ; rw (pop af would
        ld      a, (v_drv)              ; restore flags)
        cp      4
        ld      a, b
        jp      z, lo_rec_io
        jr      hd_io
; The kernel picks the RAMDISK unit from cur_drv
; (1 = RD0, 2 = RD1), so select v_drv around the
; transfer and restore the caller's drive.
v_rdio:
        ld      (v_dir), a
        ld      a, (0e904h)             ; cur_drv
        ld      (v_savdrv), a
        ld      a, (v_drv)
        ld      (0e904h), a
        ld      a, (v_dir)
        or      a
        jr      nz, v_wr
        call    C_RREAD2
        jr      v_done
v_wr:
        call    C_RWRITE2
v_done:
        push    af                      ; keep carry + A;
        ld      a, (v_savdrv)           ; bc/de/hl stay as
        ld      (0e904h), a             ; the IOCS left them
        pop     af
        ret
rd_wblk:                                ; DIRBUF <- (w_blk)
        ld      de, (w_blk)
        ; fall into rd_dir
rd_dir:                                 ; de = block -> DIRBUF
        ld      hl, DIRBUF
        jr      v_read
wr_dir:
        ld      hl, DIRBUF
        jr      v_write
rd_idx:                                 ; de = block -> IDXBUF
        ld      hl, IDXBUF
        jr      v_read
wr_idx:
        ld      hl, IDXBUF
        jr      v_write

; hd_io: a = driver function (0 info / 1 read /
; 2 write), de = block, hl = buffer.  The SASI
; body is embedded (src/hdbody.inc): the pool
; resident dies on any 0x9000-seat load (PATHRUN
; on TISH exec) and NMADR dies on FSMOD loads
; (EPOOL eviction), so resolving the resident
; cannot work on the normal exec path (measured
; 2026-12-23).  Read/write preserve bc/de/hl;
; info returns hl = capacity capped at 65535.
; Carry + A = 1 when no device answers.
hd_io:
        jr      hb_iface
        include "src/hdbody.inc"
LO_C_DREAD      equ     C_DREAD2
LO_C_DWRITE     equ     C_DWRITE2
LO_C_RREAD      equ     C_RREAD2
LO_C_RWRITE     equ     C_RWRITE2
LO_C_MINFO      equ     C_MINFO2
        IF      DEFINED FS2_WRT OR DEFINED FS2_UTL
LO_NO_CHECKVOL  equ     1       ; probe-side check only
        ENDIF
        include "src/lobody.inc"
        IF      DEFINED FS2_WRT OR DEFINED FS2_UTL
        include "src/lolock.inc"
        ENDIF

; magic_ok: hl = buffer, de = 4-byte magic.  Carry = mismatch.
magic_ok:
        ld      b, 4
mg_lp:
        ld      a, (de)
        cp      (hl)
        jr      nz, mg_bad
        inc     hl
        inc     de
        djnz    mg_lp
        or      a
        ret
mg_bad:
        scf
        ret

; zero_stamp: hl = buffer, de = 4-byte magic: zero the
; 256-byte buffer and stamp the magic at its head.
zero_stamp:
        push    de
        push    hl
        ld      b, 0
        call    zero_hl_b
        pop     hl
        pop     de
        ex      de, hl
        ld      bc, 4
        ldir
        ret

; pad_sp: b spaces at hl.
pad_sp:
        ld      a, ' '
        jr      zhb_lp

; zero_hl_b: zero b bytes at hl.
zero_hl_b:
        xor     a
zhb_lp:
        ld      (hl), a
        inc     hl
        djnz    zhb_lp
        ret

; ldir4/8/16/32: copy 4/8/16/32 bytes hl -> de.
ldir4:
        ld      bc, 4
        jr      ldir_go
ldir8:
        ld      bc, 8
        jr      ldir_go
ldir16:
        ld      bc, 16
        jr      ldir_go
ldir32:
        ld      bc, 32
ldir_go:
        ldir
        ret

; rd_tdir: read (w_blk) into DIRBUF and check the TDIR
; magic.  Carry = I/O error / corrupt.
rd_tdir:
        call    rd_wblk
        ret     c
        ld      hl, DIRBUF
        ld      de, mg_tdir
        jr      magic_ok

; rd_scan: read (w_blk) as a TDIR block and arm the
; entry scan.  Carry = I/O error / corrupt.
rd_scan:
        call    rd_tdir
        ret     c
        jr      ent_scan

        IF      NOT DEFINED FS2_UTL
; ent_isdir: z = entcopy is not a directory.
ent_isdir:
        ld      a, (entcopy + 16)
        and     ATTR_DIR
        ret
        ENDIF

; ent_scan: hl = first entry of DIRBUF, b = 7 entries.
ent_scan:
        ld      hl, DIRBUF + 32
        ld      bc, 00700h              ; b = 7 entries, c = slot
        ret

; walk_head: walk_init on (w_head).
walk_head:
        ld      hl, (w_head)
; walk_init: hl = chain head -> (w_blk) + guard armed.
walk_init:
        ld      (w_blk), hl
        ld      a, 128                  ; chain length guard
        ld      (w_guard), a
        ret

; dir_chain_next: advance along the DIRBUF chain.
; Carry clear: (w_blk) = next block.  Carry set: A = 0
; chain end, A = 1 corrupt (high half / guard exhausted).
dir_chain_next:
        ld      hl, (DIRBUF + 4)
        ld      a, h
        or      l
        jr      z, dcn_end
        ld      a, (DIRBUF + 6)
        ld      b, a
        ld      a, (DIRBUF + 7)
        or      b
        jr      nz, dcn_bad
        ld      (w_blk), hl
        ld      hl, w_guard
        dec     (hl)
        jr      z, dcn_bad
        ret                             ; carry clear from or
dcn_end:
        xor     a
        scf
        ret
dcn_bad:
        ld      a, 1
        scf
        ret

; ---------------------------------------------------------------
; v_open: validate the PB drive's volume as FS1 ver.1 (the
; three-point rule: descriptor generation 3 + non-compatible
; flag bit1 + TOS1 superblock, plus the old-tool guards
; +5 = 0 and the TOSG index magic) and set v_idx / v_dstart
; / v_cap / v_root.  IDXBUF ends holding the first TOSG
; block.  Carry = failure, with the FSMOD probe encoding
; in A: 0 = not ver.1 (descriptor does not claim it),
; 1 = claimed but broken (read-only treatment). The
; probe entry fs2_probe wraps this and fills the PB
; data-start/total outputs on success.
; ---------------------------------------------------------------
fs2_probe:
        call    v_open
        ret     c
        ld      hl, (v_dstart)
        ld      (FS2PB + PB_START), hl
        ld      hl, (v_cap)
        ld      (FS2PB + PB_SIZE), hl
        ld      hl, 0
        ld      (FS2PB + PB_START + 2), hl
        ld      (FS2PB + PB_SIZE + 2), hl
        ret                             ; carry clear from v_open
vo_bad:
        ld      a, (v_claim)
        scf
        ret
v_open:
        xor     a
        ld      (v_claim), a
        ld      a, (FS2PB + PB_DRV)
        cp      5
        jr      nc, vo_bad
        ld      (v_drv), a
        IF      NOT DEFINED FS2_WRT AND NOT DEFINED FS2_UTL
        cp      4
        jr      nz, vo_drvok
        call    lo_check_vol            ; bound + medium
        jr      c, vo_bad               ; fingerprint
        ld      a, (v_drv)
vo_drvok:
        ENDIF
        or      a
        ld      de, 32                  ; FD descriptor record
        jr      z, vo_rd
        ld      e, 0                    ; RAMDISK / HD block 0
vo_rd:
        call    rd_dir
        jr      c, vo_bad
        ld      hl, DIRBUF
        ld      de, mg_tosd
        call    magic_ok
        jr      c, vo_bad
        ld      hl, (DIRBUF + 4)
        ld      a, l
        cp      3
        jr      nz, vo_bad
        ld      a, h
        or      a
        jr      nz, vo_bad              ; +5 must be 0
        ld      a, (DIRBUF + 14)
        and     3
        cp      3
        jr      nz, vo_bad              ; bit0 + bit1 required
        ld      a, 1
        ld      (v_claim), a            ; claimed from here:
                                        ; failures are broken
        ld      hl, DIRBUF + 8
        ld      de, v_dstart
        ld      bc, 6                   ; dstart, cap, idx
        ldir
        ; invariants: idx + 1 < dstart < cap
        ld      hl, (v_idx)
        inc     hl
        ld      de, (v_dstart)
        or      a
        sbc     hl, de
        jr      nc, vo_bad
        ld      hl, (v_dstart)
        call    cmp_cap
        jr      nc, vo_bad
        ; superblock at idx + 1
        ld      de, (v_idx)
        inc     de
        call    rd_idx
        jr      c, vo_bad
        ld      hl, IDXBUF
        ld      de, mg_tos1
        call    magic_ok
        jp      c, vo_bad
        ld      a, (IDXBUF + 4)
        cp      1
        jp      nz, vo_bad
        ld      hl, IDXBUF + 10         ; total/root high
        ld      b, 2                    ; halves must be 0
vo_hi:                                  ; (> 16 bits: not us)
        ld      a, (hl)
        inc     hl
        or      (hl)
        jp      nz, vo_bad
        inc     hl
        inc     hl
        inc     hl
        djnz    vo_hi
        ld      hl, (IDXBUF + 8)
        call    cmp_cap
        jp      nz, vo_bad               ; totals must agree
        ld      hl, (IDXBUF + 12)
        ld      (v_root), hl
        ld      de, (v_dstart)
        or      a
        sbc     hl, de
        jp      c, vo_bad               ; root below data area
        ld      hl, (v_root)
        call    cmp_cap
        jp      nc, vo_bad              ; root past the end
        ; free index first block
        ld      de, (v_idx)
        call    rd_idx
        jp      c, vo_bad
        ld      hl, IDXBUF
        ld      de, mg_tosg
        call    magic_ok                ; TOSG (count checked
        ret     nc                      ; by idx_first)
        jp      vo_bad

; get_dir: hl = PB directory head (0 = root).  Carry = the
; head is not a plausible directory block.
get_dir:
        ld      hl, FS2PB + PB_DIR
; get_dir_at: hl = LE32 directory head cell (0 = root)
; -> hl = head.  Carry = implausible head.
get_dir_at:
        inc     hl
        inc     hl
        ld      a, (hl)
        inc     hl
        or      (hl)
        jr      nz, gd_bad              ; high half nonzero
        dec     hl
        dec     hl
        dec     hl
        ld      a, (hl)
        inc     hl
        ld      h, (hl)
        ld      l, a
        ld      a, h
        or      l
        jr      nz, gd_chk
        ld      hl, (v_root)
        ret
gd_chk:
        ld      de, (v_dstart)
        call    cmp_hl_de
        jr      c, gd_bad
        call    cmp_cap
        jr      nc, gd_bad              ; head past the end
        or      a                       ; cmp left carry set
        ret
gd_bad:
        jp      vo_bad

; set_pb_dir: PB_DIR = hl (LE32, high half zero).
set_pb_dir:
        ld      (FS2PB + PB_DIR), hl
        xor     a
        ld      (FS2PB + PB_DIR + 2), a
        ld      (FS2PB + PB_DIR + 3), a
        ret

; ---------------------------------------------------------------
; Name handling.  norm_name: validate PB_NAME in place
; (case preserved, space-pad) and validate the character rules
; (0x21-0x7E and 0x80-0xFF except / \ : ; a space ends the
; name).  Carry = bad / empty name.  "." and ".." pass here
; (PATH and FIND need them); create paths reject them with
; name_reserved.
; ---------------------------------------------------------------
norm_name:
        ld      hl, FS2PB + PB_NAME
        ld      b, 16
        ld      c, 0                    ; c = past-the-name flag
nn_lp:
        ld      a, (hl)
        cp      ' '
        jr      z, nn_sp
        ld      a, c
        or      a
        jr      nz, nn_bad              ; junk after the padding
        ld      a, (hl)
nn_chk:
        cp      021h
        jr      c, nn_bad
        cp      07fh
        jr      z, nn_bad
        call    is_sep
        jr      z, nn_bad
        cp      05ch                    ; backslash (D5)
        jr      z, nn_bad
        cp      ':'
        jr      z, nn_bad
        jr      nn_nx
nn_sp:
        inc     c                       ; past-the-name (nonzero)
nn_nx:
        inc     hl
        djnz    nn_lp
        ld      a, (FS2PB + PB_NAME)
        cp      ' '
        jr      z, nn_bad               ; empty name
        or      a
        ret
nn_bad:
        scf
        ret


; is_sep: zero flag set when a is a path separator.
; '/' only (file-specification.md D5): backslash is
; the shell continuation character and is rejected
; as a name character by norm_name, never treated
; as a separator.  MS-DOS-style backslash paths are
; absorbed by the foreign-format wrappers, not here.
is_sep:
        cp      '/'
        ret

; upcase_a: a = upper-case(a) for a-z.
upcase_hl:                              ; a = upper-case((hl))
        ld      a, (hl)
        ; fall into upcase_a
upcase_a:
        cp      'a'
        ret     c
        cp      'z' + 1
        ret     nc
        sub     32
        ret

; name_reserved: carry set if PB_NAME is "." or "..".
; dot_chk: same test on the name at hl (hl clobbered).
name_reserved:
        ld      hl, FS2PB + PB_NAME
dot_chk:
        ld      a, (hl)
        cp      '.'
        jr      nz, nr_ok
        inc     hl
        ld      a, (hl)
        cp      ' '
        jr      z, nr_bad
        cp      '.'
        jr      nz, nr_ok
        inc     hl
        ld      a, (hl)
        cp      ' '
        jr      nz, nr_ok
nr_bad:
        jr      nn_bad
nr_ok:
        or      a
        ret

; ---------------------------------------------------------------
; Directory chain walking.  w_head = directory head block.
; find_in_dir: PB_NAME in (w_head), exact match first,
; then a case-folded match (legacy upper-case volumes
; stay reachable, case variants coexist, exact wins).
; Found: carry clear,
; (e_blk)/(e_slot) locate the entry, entcopy holds it, and
; the PB start/size/load/attr/mtime fields are filled.
; Absent: carry set, A = 0.  Corrupt chain: carry set,
; A = 1.  DIRBUF ends holding the block that decided it.
; ---------------------------------------------------------------
find_in_dir:
        ld      a, (f_fold)
        cp      2
        jr      z, fid_exact_only      ; preset: creation
        xor     a
        ld      (f_fold), a            ; pass 0: exact
        call    fid_scan
        ret     nc
        or      a
        ret     nz                     ; corrupt (A = 1)
        ld      a, 1
        ld      (f_fold), a            ; pass 1: folded
        jr      fid_scan
fid_exact_only:
        xor     a
        ld      (f_fold), a
fid_scan:
        call    walk_head
fid_blk:
        call    rd_scan
        jr      c, fid_corrupt
fid_lp:
        ld      a, (hl)
        or      a
        jr      z, fid_nx
        push    hl
        push    bc
        ld      de, FS2PB + PB_NAME
        ld      b, 16
fid_cmp:
        ld      a, (de)
        cp      (hl)
        jr      z, fid_eq
        ld      a, (f_fold)
        cp      1
        jr      nz, fid_dif
        ld      a, (de)
        call    upcase_a
        ld      c, a
        ld      a, (hl)
        call    upcase_a
        cp      c
        jr      nz, fid_dif
fid_eq:
        inc     hl
        inc     de
        djnz    fid_cmp
        pop     bc
        pop     hl
        ; found: hl = entry in DIRBUF, c = slot
        ld      a, c
        ld      (e_slot), a
        ld      de, (w_blk)
        ld      (e_blk), de
        ld      de, entcopy
        call    ldir32
        jr      ent_to_pb               ; carry clear (or a above)
fid_dif:
        pop     bc
        pop     hl
fid_nx:
        ld      de, 32
        add     hl, de
        inc     c
        djnz    fid_lp
        call    dir_chain_next
        jr      nc, fid_blk
        or      a
        jr      z, fid_absent
fid_corrupt:
        ld      a, 1
        jr      fid_scf
fid_absent:
        xor     a                       ; A = 0: absent
fid_scf:
        scf
        ret

; ent_to_pb: entcopy -> PB start/size/load/attr/mtime.
ent_to_pb:
        ld      a, (entcopy + 16)
        ld      (FS2PB + PB_ATTR), a
        ld      hl, (entcopy + 18)
        ld      (FS2PB + PB_LOAD), hl
        ld      hl, entcopy + 20
        ld      de, FS2PB + PB_START
        call    ldir8                   ; start + size
        ld      hl, entcopy + 28
        ld      de, FS2PB + PB_MTIME
        jp      ldir4

        IF      DEFINED FS2_WRT
; free_slot: (w_head) -> (e_blk)/(e_slot) of a free slot,
; extending the chain by one block when full.  Carry =
; corrupt / disk full.  Clobbers DIRBUF/IDXBUF.
free_slot:
        call    walk_head
fsl_blk:
        call    rd_scan
        ret     c
fsl_lp:
        ld      a, (hl)
        or      a
        jr      z, fsl_found
        ld      de, 32
        add     hl, de
        inc     c
        djnz    fsl_lp
        call    dir_chain_next
        jr      nc, fsl_blk
        or      a
        jr      z, fsl_extend
        jr      fid_scf
fsl_found:
        ld      a, c
        ld      (e_slot), a
        ld      hl, (w_blk)
        ld      (e_blk), hl
        ret                             ; carry clear (or a above)
fsl_extend:
        ; parent of this directory (head block +8) is the new
        ; block's parent too; read it before alloc clobbers
        ; IDXBUF only (DIRBUF still holds the tail block).
        ld      de, (w_head)
        call    rd_dir
        ret     c
        ld      hl, (DIRBUF + 8)
        ld      (t_parent), hl
        call    alloc1_tail             ; hl = new block
        ret     c
        xor     a                       ; plain block, no dots
        call    make_dir_block
        ret     c
        ; link from the old tail
        ld      de, (t_tailblk)
        call    rd_dir
        ret     c
        ld      hl, (t_newblk)
        ld      (DIRBUF + 4), hl
        ld      de, (t_tailblk)
        call    wr_dir
        ret     c
        ld      hl, (t_newblk)
        ld      (e_blk), hl
        xor     a
        ld      (e_slot), a
        ; the parent entry's size field is derived data
        ; (chain bytes); it may lag after an extension and
        ; is repaired by REBUILD / the host tool, spec 3.7.2
        ret                             ; carry clear from xor a

        ENDIF
; write_entry: entcopy -> (e_blk)/(e_slot).  With A = 1 the
; slot is cleared instead.  Carry = I/O error.
write_entry1:                           ; clear-the-slot form
        ld      a, 1
        ; fall into write_entry
write_entry:
        ld      (t_dots), a
        ld      de, (e_blk)
        call    rd_dir
        ret     c
        ld      a, (e_slot)
        add     a, a
        add     a, a
        add     a, a
        add     a, a
        add     a, a                    ; slot * 32
        ld      e, a
        ld      d, 0
        ld      hl, DIRBUF + 32
        add     hl, de
        ex      de, hl                   ; de = slot address
        ld      a, (t_dots)
        or      a
        jr      nz, we_clear
        ld      hl, entcopy
        call    ldir32
        jr      we_save
we_clear:
        ex      de, hl
        ld      b, 32
        call    zero_hl_b
we_save:
        ld      de, (e_blk)
        jp      wr_dir

        IF      DEFINED FS2_WRT
; stamp_ent: entcopy mtime = now.
stamp_ent:
        call    mtime_now
        ld      hl, t_mtime
        ld      de, entcopy + 28
        jp      ldir4

; make_entcopy: entcopy from PB name/attr/load, (t_start),
; PB size, and the current time as mtime.
name_to_entcopy:
        ld      hl, FS2PB + PB_NAME
        ld      de, entcopy
        jp      ldir16
make_entcopy:
        ld      hl, entcopy
        ld      b, 32
        call    zero_hl_b
        call    name_to_entcopy
        ld      a, (FS2PB + PB_ATTR)
        ld      (entcopy + 16), a
        ld      hl, (FS2PB + PB_LOAD)
        ld      (entcopy + 18), hl
        ld      hl, (t_start)
        ld      (entcopy + 20), hl
        ld      hl, FS2PB + PB_SIZE
        ld      de, entcopy + 24
        ld      c, 4                    ; b = 0 from ldir16
        ldir
        jr      stamp_ent

        ENDIF
; mtime_now: (t_mtime) = FAT-packed RTC time, 0 when the
; clock is absent/unset.  RTGET gives yy (2000-based),
; month, day, hour, minute, second as binary bytes.
mtime_now:
        ld      hl, FSMSCR + 100
        call    C_RTGET2                ; RTGET range-checks
        jr      c, mt_zero              ; the month itself
        ; date = ((yy + 20) << 9) | (month << 5) | day
        ld      a, (FSMSCR + 100)
        add     a, 20
        ld      b, 9
        call    a_shl_b
        push    hl
        ld      a, (FSMSCR + 100 + 1)
        call    a_shl5
        pop     de
        add     hl, de
        ld      a, (FSMSCR + 100 + 2)
        call    add_a_hl
        ld      (t_mtime + 2), hl
        ; time = (hour << 11) | (minute << 5) | (second >> 1)
        ld      a, (FSMSCR + 100 + 3)
        ld      b, 11
        call    a_shl_b
        push    hl
        ld      a, (FSMSCR + 100 + 4)
        call    a_shl5
        pop     de
        add     hl, de
        ld      a, (FSMSCR + 100 + 5)
        srl     a
        call    add_a_hl
        ld      (t_mtime), hl
        ret
mt_zero:
        ld      hl, 0
        ld      (t_mtime), hl
        ld      (t_mtime + 2), hl
        ret

; a_shl_b: hl = a << b.  add_a_hl: hl += a.
a_shl5:                                 ; hl = a << 5
        ld      b, 5
        ; fall into a_shl_b
a_shl_b:
        ld      l, a
        ld      h, 0
asb_lp:
        add     hl, hl
        djnz    asb_lp
        ret
add_a_hl:
        ld      e, a
        ld      d, 0
        add     hl, de
        ret

; ---------------------------------------------------------------
; Free index (TOSG chain).  Extents are 8 bytes (start LE32,
; length LE32; high halves zero on current media), 29 per
; block at +16, count at +4, next chain block LE32 at +8.
; The chain is kept sorted by start and non-overlapping.
; ---------------------------------------------------------------

; save_idx: IDXBUF -> (w_blk).
save_idx:
        ld      de, (w_blk)
        jp      wr_idx

; idx_first: IDXBUF <- first TOSG block, (w_blk) = its
; block number.  Carry = I/O / magic error.
idx_first:
        ld      a, 64
        ld      (t_idxguard), a
        ld      hl, (v_idx)
        ld      (w_blk), hl
idx_load_w:
        ld      de, (w_blk)
        call    rd_idx
        ret     c
        ld      hl, IDXBUF
        ld      de, mg_tosg
        jp      magic_ok

        IF      DEFINED FS2_WRT
load_tail:                              ; IDXBUF <- (t_tailblk)
        ld      hl, (t_tailblk)
        ; fall into load_blk
; load_blk: hl = TOSG block -> IDXBUF, (w_blk) set.
load_blk:
        ld      (w_blk), hl
        jr      idx_load_w
        ENDIF

; idx_next: advance (w_blk) along the chain from the block
; in IDXBUF.  Carry set = no further block (or corrupt).
idx_next:
        ld      hl, t_idxguard
        dec     (hl)
        jr      z, in_bad               ; chain cycle guard
        ld      hl, (IDXBUF + 10)
        ld      a, h
        or      l
        jr      nz, in_bad
        ld      hl, (IDXBUF + 8)
        ld      a, h
        or      l
        jr      z, in_bad
        ld      (w_blk), hl
        jr      idx_load_w
in_bad:
        scf
        ret

; ext_ptr: a = slot -> hl = extent address in IDXBUF.
ext_ptr:
        add     a, a
        add     a, a
        add     a, a                    ; slot * 8
        ld      e, a
        ld      d, 0
        ld      hl, IDXBUF + 16
        add     hl, de
        ret

        IF      DEFINED FS2_WRT
; ext_put88: copy the FSMSCR+88 extent into slot a of
; the TOSG block in IDXBUF.
ext_len_ptr:                            ; a = slot -> hl = &len
        call    ext_ptr
        inc     hl
        inc     hl
        inc     hl
        inc     hl
        ret
ext_put88:
        call    ext_ptr
        ex      de, hl
        ld      hl, FSMSCR + 88
        jp      ldir8

; alloc_blocks: hl = blocks wanted (> 0) -> hl = start.
; First-fit over the TOSG chain.  Carry = no fitting extent
; / corrupt index.  (t_want) holds the request.
alloc1_new:                             ; -> (t_newblk), carry = full
        call    alloc1
        ret     c
        ld      (t_newblk), hl
        ret
alloc1_tail:                            ; (w_blk) -> (t_tailblk) first
        ld      hl, (w_blk)
        ld      (t_tailblk), hl
        jr      alloc1_new
alloc1:                                 ; one block
        ld      hl, 1
        ; fall into alloc_blocks
alloc_blocks:
        ld      (t_want), hl
        call    idx_first
        ret     c
ab_blk:
        ld      a, (IDXBUF + 4)
        or      a
        jr      z, ab_next
        ld      b, a
        ld      c, 0                    ; slot
ab_lp:
        ld      a, c
        call    ext_ptr                 ; hl = extent
        push    hl
        pop     ix
        ld      e, (ix + 4)
        ld      d, (ix + 5)             ; de = length (low)
        ld      hl, (t_want)
        or      a
        sbc     hl, de                  ; want - length
        jr      c, ab_fit               ; want < length
        jr      z, ab_exact
        inc     c
        djnz    ab_lp
ab_next:
        call    idx_next
        jr      nc, ab_blk
        scf                             ; disk full
        ret
ab_fit:
        ; shrink the extent from the front (sorted order is
        ; preserved: the new start stays below the next
        ; extent's start).
        call    ab_store
        ld      hl, (t_want)
        add     hl, de
        ld      (ix + 0), l
        ld      (ix + 1), h             ; start += want
        ld      e, (ix + 4)
        ld      d, (ix + 5)
        ld      hl, (t_want)
        ex      de, hl
        or      a
        sbc     hl, de
        ld      (ix + 4), l
        ld      (ix + 5), h             ; len -= want
        call    save_idx
        ret     c
        jr      ab_done
ab_exact:
        call    ab_store
        ld      a, c                     ; remove this extent
        call    ext_remove
        ret     c
ab_done:
        ld      hl, (t_start)
        ret                             ; carry clear from save/remove

; ab_store: (t_start) = extent start at ix.
ab_store:
        ld      e, (ix + 0)
        ld      d, (ix + 1)
        ld      (t_start), de
        ret

; alloc_max: hl = size of the largest free extent (0 when
; the disk is full).  Used by reserve-max ALLOC.
alloc_max:
        ld      hl, 0
        ld      (t_want), hl            ; running maximum
        call    idx_first
        ret     c
am_blk:
        ld      a, (IDXBUF + 4)
        or      a
        jr      z, am_next
        ld      b, a
        ld      c, 0
am_lp:
        ld      a, c
        call    ext_len_ptr
        ld      e, (hl)
        inc     hl
        ld      d, (hl)                 ; de = length
        ld      hl, (t_want)
        or      a
        sbc     hl, de
        jr      nc, am_keep
        ld      (t_want), de
am_keep:
        inc     c
        djnz    am_lp
am_next:
        call    idx_next
        jr      nc, am_blk
        ld      hl, (t_want)
        or      a
        ret

; ext_remove: remove extent slot a from the TOSG block in
; IDXBUF/(w_blk), pulling later extents forward so chain
; order is preserved.  Carry = I/O error.
ext_remove:
        ld      (t_slot), a
er_loop:
        ld      a, (IDXBUF + 4)
        dec     a
        ld      (IDXBUF + 4), a         ; count--
        ld      b, a                    ; b = new count
        ld      a, (t_slot)
        cp      b
        jr      nc, er_pull             ; removed the last one
        ; shift [slot+1 .. count] left by one extent
        call    ext_ptr                 ; a = slot (cp kept it)
        ex      de, hl                  ; de = dest
        ld      hl, 8
        add     hl, de                  ; hl = source
        ld      a, (IDXBUF + 4)
        ld      b, a
        ld      a, (t_slot)
        sub     b
        neg                             ; a = extents to move
        add     a, a
        add     a, a
        add     a, a                    ; bytes
        ld      c, a
        ld      b, 0
        ldir
er_pull:
        ; pull the next chain block's first extent into this
        ; block's tail, then remove it there (iterating).
        ld      hl, (IDXBUF + 8)
        ld      a, h
        or      l
        jp      z, save_idx             ; no next block: done
        ld      (t_nextblk), hl
        ld      hl, (w_blk)
        ld      (t_tailblk), hl
        call    save_idx                  ; save this block first
        ret     c
        ld      hl, (t_nextblk)
        call    load_blk
        ret     c
        ld      a, (IDXBUF + 4)
        or      a
        ret     z                       ; empty tail: stop
        ld      hl, IDXBUF + 16
        ld      de, FSMSCR + 88
        call    ldir8
        ; append the pulled extent to the previous block
        call    load_tail
        ret     c
        ld      a, (IDXBUF + 4)
        call    ext_put88               ; append at the tail slot
        ld      hl, IDXBUF + 4
        inc     (hl)
        call    save_idx
        ret     c
        ; remove slot 0 from the next block, iterating
        ld      hl, (t_nextblk)
        call    load_blk
        ret     c
        xor     a
        ld      (t_slot), a
        jr      er_loop
; fb_record: hl = neighbour cell pair (block, slot);
; record (w_blk) and slot c there.  Preserves bc/de.
fb_record:
        push    de
        ld      de, (w_blk)
        ld      (hl), e
        inc     hl
        ld      (hl), d
        inc     hl
        ld      (hl), c
        pop     de
        ret

; free_blocks: hl = start, de = length (> 0).  Insert into
; the TOSG chain sorted, merging with adjacent extents.
; One scan records the left-adjacent extent (ends at the
; freed start), the right-adjacent extent (starts at the
; freed end) and the insertion point (first extent starting
; above the freed start); the merge/insert then rewrites
; at most two chain blocks.  Carry = I/O error / corrupt
; index.  A length-0 or start-0 request is a no-op.
free_blocks:
        ld      a, d
        or      e
        ret     z
        ld      a, h
        or      l
        ret     z
        ld      (t_start), hl
        ld      (t_len), de
        add     hl, de
        ld      (t_newend), hl          ; freed end
        ld      hl, 0
        ld      (t_leftblk), hl
        ld      (t_rightblk), hl
        ld      (t_insblk), hl
        call    idx_first
        ret     c
fb_blk:
        ld      a, (IDXBUF + 4)
        or      a
        jr      z, fb_next
        ld      b, a
        ld      c, 0
fb_lp:
        ld      a, c
        call    ext_ptr                 ; hl = extent
        ld      e, (hl)
        inc     hl
        ld      d, (hl)                 ; de = extent start
        ld      (t_extstart), de
        inc     hl
        inc     hl
        inc     hl
        ld      a, (hl)
        inc     hl
        ld      h, (hl)
        ld      l, a                    ; hl = extent length
        add     hl, de                  ; hl = extent end
        ld      de, (t_start)
        or      a
        sbc     hl, de
        jr      nz, fb_notleft
        ld      hl, t_leftblk
        call    fb_record
fb_notleft:
        ld      hl, (t_extstart)
        ld      de, (t_newend)
        or      a
        sbc     hl, de
        jr      nz, fb_notright
        ld      hl, t_rightblk
        call    fb_record
fb_notright:
        ld      hl, (t_insblk)
        ld      a, h
        or      l
        jr      nz, fb_nx               ; insertion point known
        ld      hl, (t_start)
        ld      de, (t_extstart)
        or      a
        sbc     hl, de
        jr      nc, fb_nx               ; extent starts at/below
        ld      hl, t_insblk
        call    fb_record
fb_nx:
        inc     c
        djnz    fb_lp
fb_next:
        ld      hl, (w_blk)
        ld      (t_tailblk), hl
        call    idx_next
        jr      nc, fb_blk
        ; decide by which neighbours exist
        ld      hl, (t_leftblk)
        ld      a, h
        or      l
        jr      z, fb_noleft
        ; grow the left extent by t_len (+ right length)
        ld      hl, (t_rightblk)
        ld      a, h
        or      l
        jr      z, fb_growleft
        ; read the right extent's length, remove it, then
        ; grow left by t_len + right length.  Left precedes
        ; right in chain order, so removing right cannot
        ; move left.
        ld      hl, (t_rightblk)
        call    load_blk
        ret     c
        ld      a, (t_rightslot)
        call    ext_len_ptr
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      hl, (t_len)
        add     hl, de
        ld      (t_len), hl
        ld      a, (t_rightslot)
        call    ext_remove
        ret     c
fb_growleft:
        ld      hl, (t_leftblk)
        call    load_blk
        ret     c
        ld      a, (t_leftslot)
        call    ext_ptr
        inc     hl
        inc     hl
        inc     hl
        inc     hl                      ; hl = &len
        jr      fb_addlen
fb_noleft:
        ld      hl, (t_rightblk)
        ld      a, h
        or      l
        jr      z, fb_insert
        ; right extent absorbs from the front
        call    load_blk
        ret     c
        ld      a, (t_rightslot)
        call    ext_ptr
        ld      de, (t_start)
        ld      (hl), e
        inc     hl
        ld      (hl), d
        inc     hl
        inc     hl
        inc     hl                      ; hl = &len
fb_addlen:
        ld      a, (t_len)
        add     a, (hl)
        ld      (hl), a
        inc     hl
        ld      a, (t_len + 1)
        adc     a, (hl)
        ld      (hl), a
        jp      save_idx
fb_insert:
        ld      hl, FSMSCR + 88
        ld      b, 8
        call    zero_hl_b
        ld      hl, (t_start)
        ld      (FSMSCR + 88), hl
        ld      hl, (t_len)
        ld      (FSMSCR + 88 + 4), hl
        ld      hl, (t_insblk)
        ld      a, h
        or      l
        jr      nz, fb_ins_at
        ld      hl, (t_tailblk)         ; append at the tail
        call    load_blk
        ret     c
        ld      a, (IDXBUF + 4)
        jr      fb_ins_slot
fb_ins_at:
        call    load_blk
        ret     c
        ld      a, (t_insslot)
fb_ins_slot:
        ld      (t_slot), a
        ; fall through to ext_insert

; ext_insert: insert FSMSCR + 88 at (w_blk, t_slot) in the
; TOSG chain (IDXBUF holds that block), shifting right and
; cascading overflow extents into later chain blocks,
; allocating and linking a fresh chain block at the tail
; when needed.  The allocation comes from the current
; index, which does not yet contain the cascade carry, so
; it can never hand the carry's own space back.
ext_insert:
        ld      a, (IDXBUF + 4)
        cp      29
        jr      z, ei_full
        call    ei_shift                ; make room at t_slot
        ld      a, (t_slot)
        call    ext_put88
        ld      hl, IDXBUF + 4
        inc     (hl)
        jp      save_idx
ei_full:
        ld      a, 28
        call    ext_ptr
        ld      de, FSMSCR + 80
        call    ldir8                   ; save the last extent
        ld      a, (t_slot)
        cp      29
        jr      z, ei_skip              ; inserting past the end
        call    ei_shift_full
        ld      a, (t_slot)
        call    ext_put88
        call    save_idx
        ret     c
        jr      ei_carry
ei_skip:
        ld      hl, FSMSCR + 88
        ld      de, FSMSCR + 80
        call    ldir8
ei_carry:
        ld      hl, FSMSCR + 80
        ld      de, FSMSCR + 88
        call    ldir8
        xor     a
        ld      (t_slot), a
        call    idx_next
        jr      nc, ext_insert
        ; allocate a fresh tail chain block
        call    alloc1_tail
        ret     c
        ld      hl, IDXBUF
        ld      de, mg_tosg
        call    zero_stamp
        ld      a, 1
        ld      (IDXBUF + 4), a
        ld      hl, FSMSCR + 88
        ld      de, IDXBUF + 16
        call    ldir8
        ld      de, (t_newblk)
        call    wr_idx
        ret     c
        call    load_tail
        ret     c
        ld      hl, (t_newblk)
        ld      (IDXBUF + 8), hl
        jp      save_idx

ei_shift:
        ld      a, (IDXBUF + 4)
        jr      ei_shift_n
ei_shift_full:
        ld      a, 28
ei_shift_n:
        ld      b, a
        ld      a, (t_slot)
        cp      b
        ret     nc                      ; nothing to move
        ld      a, b
        ld      hl, t_slot
        sub     (hl)                    ; extents to move
        add     a, a
        add     a, a
        add     a, a                    ; bytes
        ld      c, a
        ld      b, 0
        push    bc
        ld      a, (t_slot)
        call    ext_ptr                 ; hl = source start
        pop     bc
        add     hl, bc
        dec     hl                      ; hl = last source byte
        push    hl
        ld      de, 8
        add     hl, de
        ex      de, hl                  ; de = last dest byte
        pop     hl
        lddr
        ret

        ENDIF
; scan_refs: hl = start block -> a = number of live
; non-directory entries pointing at it (the hard-link
; reference count; there is no stored count).  Walks every
; directory from the root with a visited set and a depth
; cap of 8; a cycle or deeper tree is corruption (carry).
; Clobbers DIRBUF and FSMSCR.  The target is kept in
; (t_refstart); the count in (t_refcnt).
; ---------------------------------------------------------------
sr_done:
        ld      a, (t_refcnt)
        or      a
        ret
sr_bad:
        scf
        ret
        IF      DEFINED FS2_WRT
scan_refs:
        ld      (t_refstart), hl
        xor     a
        ld      (t_refcnt), a
        ld      (t_viscnt), a
        ld      (t_stkcnt), a
        ld      hl, (v_root)
        xor     a
        call    scan_push               ; root at depth 0
        ret     c
sr_lp:
        ld      a, (t_stkcnt)
        or      a
        jr      z, sr_done
        dec     a
        ld      (t_stkcnt), a
        call    stk_ptr
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        inc     hl
        ld      a, (hl)
        ld      (t_depth), a
        ex      de, hl
        ld      (w_head), hl
        ; visited check
        ld      a, (t_viscnt)
        or      a
        jr      z, sr_new
        ld      b, a
        ld      ix, FSMSCR
sr_vis:
        ld      e, (ix + 0)
        ld      d, (ix + 1)
        ld      hl, (w_head)
        or      a
        sbc     hl, de
        jr      z, sr_bad               ; cycle
        inc     ix
        inc     ix
        djnz    sr_vis
sr_new:
        ld      a, (t_viscnt)
        cp      32
        jr      nc, sr_bad              ; visited table full
        add     a, a
        ld      e, a
        ld      d, 0
        ld      hl, FSMSCR
        add     hl, de
        ld      de, (w_head)
        ld      (hl), e
        inc     hl
        ld      (hl), d
        ld      hl, t_viscnt
        inc     (hl)
        ; walk this directory's chain
        call    walk_head
sr_blk:
        call    rd_scan
        ret     c
sr_ent:
        ld      a, (hl)
        or      a
        jr      z, sr_nx2
        push    hl
        pop     ix
        ld      e, (ix + 20)
        ld      d, (ix + 21)
        ld      (t_start), de
        ld      a, (ix + 16)            ; attr
        and     ATTR_DIR
        jr      nz, sr_dir
        ld      de, (t_start)
        push    hl                      ; entry pointer
        ld      hl, (t_refstart)
        or      a
        sbc     hl, de
        pop     hl
        jr      nz, sr_nx2
        ld      a, (t_refcnt)           ; hl = entry: keep it
        inc     a
        ld      (t_refcnt), a
        jr      sr_nx2
sr_dir:
        ; skip "." and ".."
        push    hl
        call    dot_chk
        pop     hl
        jr      c, sr_nx2
sr_pushdir:
        ld      a, (t_depth)
        inc     a
        cp      9
        jp      nc, sr_bad              ; depth over 8
        push    hl
        ld      hl, (t_start)
        call    scan_push               ; a = depth
        pop     hl
        jp      c, sr_bad
sr_nx2:
        ld      de, 32
        add     hl, de
        djnz    sr_ent
sr_chain:
        call    dir_chain_next
        jr      nc, sr_blk
        or      a
        jp      z, sr_lp
        jp      sr_bad

        ENDIF
; scan_push: hl = head, a = depth.  Stack at FSMSCR+64,
; 3 bytes per entry, at most 16 entries.
scan_push:
        ld      (t_pushdep), a
        ld      a, (t_stkcnt)
        cp      16
        jp      nc, sr_bad
        ld      (t_pushhl), hl
        call    stk_ptr
        ld      de, (t_pushhl)
        ld      (hl), e
        inc     hl
        ld      (hl), d
        inc     hl
        ld      a, (t_pushdep)
        ld      (hl), a
        ld      hl, t_stkcnt
        inc     (hl)
        ret                             ; carry clear from cp
; cmp_hl_de: compare hl with de, preserving hl.
cmp_hl_de:
        push    hl
        or      a
        sbc     hl, de
        pop     hl
        ret
; cmp_cap: hl vs (v_cap), hl preserved.
cmp_cap:
        ld      de, (v_cap)
        jr      cmp_hl_de

; stk_ptr: a = stack count -> hl = FSMSCR + 64 + 3 * a.
stk_ptr:
        ld      e, a
        ld      d, 0
        ld      hl, FSMSCR + 64
        add     hl, de
        add     hl, de
        add     hl, de
        ret

; ---------------------------------------------------------------
; Services.  Each entry is called through the module table
; with the PB set up; carry set = failure (A = 0 absent /
; generic, A = 1 corrupt where the distinction exists).
; ---------------------------------------------------------------

; size_to_sec: PB_SIZE (LE32) -> hl = ceil(size / 256).
; Carry = size >= 16 MB (blocks would not fit 16 bits).
size_to_sec:
        ld      a, (FS2PB + PB_SIZE + 3)
        or      a
        jr      nz, sts_bad             ; size >= 16 MB
        ld      a, (FS2PB + PB_SIZE)
        ld      hl, (FS2PB + PB_SIZE + 1) ; size >> 8
        or      a
        ret     z
        inc     hl
        or      a
        ret
sts_bad:
        scf
        ret

; sec_to_pb_size: hl = sectors -> PB_SIZE = hl * 256.
sec_to_pb_size:
        ld      (FS2PB + PB_SIZE + 1), hl
        xor     a
        ld      (FS2PB + PB_SIZE), a
        ld      (FS2PB + PB_SIZE + 3), a
        ret

; fs2_find: PB drive/dir/name -> entry copy in entcopy,
; HL = entcopy, PB fields filled.  Carry = absent/corrupt.
; svc_open_dir: a = 1 also rejects "." / ".." names.
; v_open + norm_name (+ reserved) + get_dir -> (w_head).
svc_open_dir1:                          ; create-name rules form
        ld      a, 1
        ; fall into svc_open_dir
svc_open_dir:
        ld      (t_dots), a
        call    v_open
        ret     c
        call    norm_name
        ret     c
        ld      a, (t_dots)
        or      a
        call    nz, name_reserved
        ret     c
        call    get_dir
        ret     c
        ld      (w_head), hl
        ret

; find_absent: find_in_dir, carry clear only when the
; name is absent (not corrupt, not present).
find_absent:
        ld      a, 2                   ; creation: exact only,
        ld      (f_fold), a            ; case variants coexist
        call    find_in_dir
        jr      nc, fa_present
        or      a
        ret     z                       ; absent: carry clear
fa_present:
        scf                             ; present / corrupt
        ret

; open_find: svc_open_dir (create-name rules) + find.
open_find:
        call    svc_open_dir1
        ret     c
        jp      find_in_dir

        IF      NOT DEFINED FS2_UTL AND NOT DEFINED FS2_WRT
fs2_find:
        xor     a
        call    svc_open_dir
        ret     c
        call    find_in_dir
        jr      nc, f2f_ok
        dec     a                       ; carry kept: A was
        jp      z, fid_corrupt          ; 1 = corrupt
        inc     a                       ; 0 = absent: fallback
        ; Overlay fallback (spec 3.7.6): a dot-name
        ; absent from the root is sought in /SHARE,
        ; then in old /LIB, on the same drive.  Root
        ; first keeps old flat disks working; PB_DIR
        ; then names the directory that held it.
        ld      hl, (FS2PB + PB_DIR)
        ld      a, h
        or      l
        jp      nz, lt_no               ; not the root
        call    lib_try
        ret     c
f2f_ok:
        ld      hl, entcopy
        ret                             ; carry clear from find

; lib_try: PB_NAME is a dot-name absent from the root
; (v_open done) -> find it in /SHARE, then old /LIB
; (FHS layout, spec 3.7.6).  Found: carry clear,
; entcopy/PB filled, PB_DIR = that directory's head.
; Absent/corrupt: carry set (A = 0/1 as find_in_dir;
; corruption aborts instead of trying the next
; directory), PB_NAME restored.  The saved name
; overlays the scan visited table (FSMSCR+0..15) and
; the stage byte FSMSCR+16, both dead during a find
; (entcopy sits at FSMSCR+32).
lib_try:
        ld      a, (FS2PB + PB_NAME)
        cp      '.'
        jr      nz, lt_no
        ld      hl, FS2PB + PB_NAME
        push    hl
        ld      de, FSMSCR
        call    ldir16                  ; save the name
        pop     hl
        xor     a
        ld      (FSMSCR + 16), a        ; stage 0 = /SHARE
        ld      (hl), 'S'
        inc     hl
        ld      (hl), 'H'
        inc     hl
        ld      (hl), 'A'
        inc     hl
        ld      (hl), 'R'
        inc     hl
        ld      (hl), 'E'
        inc     hl
        ld      b, 11
        call    pad_sp                  ; PB_NAME = "SHARE"
lt_go:
        ld      hl, (v_root)
        ld      (w_head), hl
        call    find_in_dir
        jr      c, lt_next
        call    ent_isdir
        jr      z, lt_next_a0           ; not a directory
        ld      hl, (entcopy + 20)
        ld      (w_head), hl            ; directory head
        call    lt_name_back
        call    find_in_dir
        jr      c, lt_next
        ld      hl, (w_head)
        jp      set_pb_dir              ; PB_DIR = holder
lt_next_a0:
        xor     a                       ; absent, not corrupt
lt_next:
        or      a
        jr      nz, lt_restore          ; corrupt: A = 1
        ld      a, (FSMSCR + 16)
        or      a
        jr      nz, lt_absent           ; /LIB tried too
        inc     a
        ld      (FSMSCR + 16), a        ; stage 1 = /LIB
        ld      hl, FS2PB + PB_NAME
        ld      (hl), 'L'
        inc     hl
        ld      (hl), 'I'
        inc     hl
        ld      (hl), 'B'
        inc     hl
        ld      b, 13
        call    pad_sp                  ; PB_NAME = "LIB"
        jr      lt_go
lt_absent:
        xor     a
        scf
lt_restore:
        push    af
        call    lt_name_back
        pop     af
        ret                             ; carry set, A kept
lt_name_back:
        ld      hl, FSMSCR
        ld      de, FS2PB + PB_NAME
        jp      ldir16
lt_no:
        xor     a
        scf
        ret
        ENDIF

        IF      DEFINED FS2_WRT
; st_e_save: record e_blk/e_slot in the ALLOC state.
st_e_save:
        ld      hl, (e_blk)
        ld      (st_eblk), hl
        ld      a, (e_slot)
        ld      (st_eslot), a
        ret

; fs2_alloc: reserve an extent for PB name in PB dir.
; PB_SIZE = bytes to reserve, or PB_FLAG bit1 = reserve the
; largest extent; bit0 = no-reuse (always fresh, old entry
; readable until COMMIT).  Existing files: reuse in place
; when the reservation fits and the reference count is 1
; and no-reuse is clear; otherwise a fresh extent is taken
; and the old entry/extent are released at COMMIT (this is
; the hard-link copy-on-write rule: a shared extent is
; never written through).  Returns HL = start block,
; DE = sectors reserved; PB start/size describe the
; reservation.  The pending state is kept in the PB; the
; caller writes the sectors itself and calls fs2_commit.
; Between ALLOC and COMMIT no other FS2 service may run
; and the PB must not be touched (PB_SIZE/PB_LOAD are read
; at COMMIT).
fs2_alloc:
        call    svc_open_dir1
        ret     c
        ld      a, (FS2PB + PB_FLAG)
        and     2
        jr      nz, fa_max              ; reserve-max
        call    size_to_sec             ; reservation sectors
        ret     c
        ld      (st_rsec), hl           ; keep the reservation in
        jr      fa_find                 ; the PB state from the
                                        ; start: free_slot chain
                                        ; extension allocates its
                                        ; block via alloc1, which
                                        ; clobbers (t_want) to 1,
                                        ; and a new file over 256
                                        ; bytes in a full directory
                                        ; then reserved 1 sector
                                        ; and failed at COMMIT
fa_max:
        call    alloc_max
        ret     c
        ld      a, h
        or      l
        jp      z, fa_bad               ; disk full
        ; reserve largest-1: a new file in a full
        ; directory extends the chain by one block
        ; (free_slot below) out of this same extent,
        ; and reserving the whole extent then left
        ; alloc_blocks one block short (B12 DD proof;
        ; SAR/TAR reserve-max had the same latent
        ; failure).  COMMIT returns the unused tail.
        dec     hl
        ld      a, h
        or      l
        jr      nz, fa_max1
        inc     hl                      ; largest was 1
fa_max1:
        ld      (st_rsec), hl           ; as above (reserve-max)
fa_find:
        ld      a, 2                   ; creation: exact only
        ld      (f_fold), a
        call    find_in_dir
        jr      c, fa_new
        ; existing entry: keep its stored case on replace
        ld      hl, entcopy
        ld      de, FS2PB + PB_NAME
        call    ldir16
        ; existing entry (entcopy, e_blk/e_slot)
        ld      a, (entcopy + 16)
        and     ATTR_DIR | ATTR_RO
        jp      nz, fa_bad              ; directory / read-only
        ld      de, (entcopy + 20)      ; LO0: lock (B12)
        ld      a, (v_drv)
        call    lo_lock_chk
        jp      c, fa_bad               ; bound backing file
        ld      a, (entcopy + 16)
        ld      (st_attr), a
        call    st_e_save
        ld      hl, (entcopy + 20)
        ld      (st_oldstart), hl
        ; old sectors from the entcopy size, direct
        call    ent_sectors
        jr      c, fa_huge
        ld      (st_oldsec), de
        jr      fa_reuse_dec
fa_huge:
        ld      hl, 0ffffh
        ld      (st_oldsec), hl
        jr      fa_fresh                 ; huge old file: fresh
fa_reuse_dec:
        ; reuse decision
        ld      a, (FS2PB + PB_FLAG)
        and     3
        jr      nz, fa_fresh            ; no-reuse / reserve-max
        ld      hl, (st_oldstart)
        ld      a, h
        or      l
        jr      z, fa_fresh             ; empty file: fresh
        ld      hl, (st_oldsec)
        ld      de, (st_rsec)
        or      a
        sbc     hl, de
        jr      c, fa_fresh             ; does not fit
fa_reuse_chk:
        ld      hl, (st_oldstart)
        call    scan_refs
        ret     c                       ; corrupt tree
        cp      2
        jr      nc, fa_fresh            ; shared: copy-on-write
        ; reuse in place
        xor     a
        ld      (st_kind), a            ; 0 = reuse
        ld      hl, (st_oldstart)
        ld      (st_start), hl
        ld      hl, (st_oldsec)
        ld      (st_rsec), hl
        jr      fa_done
fa_fresh:
        ld      a, 1
        ld      (st_kind), a            ; 1 = fresh, old pending
        jr      fa_alloc
fa_new:
        or      a
        jr      nz, fa_bad              ; A = 1: corrupt
        ld      a, (FS2PB + PB_ATTR)
        and     0feh                    ; never create a directory
        ld      (st_attr), a
        ld      a, 2
        ld      (st_kind), a            ; 2 = fresh, new entry
        ld      hl, 0
        ld      (st_oldstart), hl
        ld      (st_oldsec), hl
        call    free_slot               ; reserve the slot now
        ret     c
        call    st_e_save
fa_alloc:
        ld      hl, (st_rsec)           ; reservation (see above)
        ld      a, h
        or      l
        jr      z, fa_zero
        call    alloc_blocks
        ret     c
        ld      (st_start), hl
        jr      fa_done
fa_zero:
        ld      (st_start), hl          ; hl = 0 here
fa_done:
        ld      a, (v_drv)
        ld      (st_drive), a
        ld      a, '2'
        ld      (FS2PB + PB_STATE), a   ; pending state is in
                                        ; the PB already (st_*)
        ld      hl, (st_start)
        ld      (FS2PB + PB_START), hl
        ld      hl, 0
        ld      (FS2PB + PB_START + 2), hl
        ld      hl, (st_rsec)
        call    sec_to_pb_size
        ld      hl, (st_start)
        ld      de, (st_rsec)
        ret                             ; carry clear from sec_to_pb_size
fa_bad:
        scf
        ret

; fs2_commit: PB_SIZE = exact bytes (within the
; reservation), PB_LOAD = recorded load address.  Fills the
; entry, stamps mtime, returns the unused tail and, for a
; fresh allocation over an existing file, releases the old
; extent when its last reference is gone.
fs2_commit:
        ld      a, (FS2PB + PB_STATE)
        cp      '2'
        jp      nz, fc_bad
        ld      a, (FS2PB + PB_STATE + 14)
        ld      (FS2PB + PB_DRV), a
        call    v_open
        ret     c
        call    size_to_sec             ; hl = used sectors
        ret     c
        ld      (t_len), hl
        ld      de, (FS2PB + PB_STATE + 5)
        ex      de, hl
        or      a
        sbc     hl, de                  ; reserved - used
        jr      c, fc_bad               ; streamed past reserve
        ; entry fields
        ld      a, (FS2PB + PB_STATE + 13)
        ld      (FS2PB + PB_ATTR), a
        ld      hl, (FS2PB + PB_STATE + 7)
        ld      (t_start), hl
        ld      hl, (FS2PB + PB_SIZE)
        ld      a, h
        or      l
        ld      hl, (FS2PB + PB_SIZE + 2)
        or      h
        or      l
        jr      nz, fc_ent
        ld      hl, 0                   ; empty file: start 0
        ld      (t_start), hl
fc_ent:
        call    make_entcopy            ; PB name/size/load/attr
        ld      hl, (FS2PB + PB_STATE + 3)
        ld      (e_blk), hl
        ld      a, (FS2PB + PB_STATE + 2)
        ld      (e_slot), a
        xor     a
        call    write_entry
        ret     c
        ; return the unused tail of the reservation
        ld      hl, (FS2PB + PB_STATE + 5)
        ld      de, (t_len)
        or      a
        sbc     hl, de                  ; tail sectors
        jr      z, fc_old
        ex      de, hl                  ; de = tail length
        ld      hl, (FS2PB + PB_STATE + 7)
        push    de
        ld      de, (t_len)
        add     hl, de                  ; tail start
        pop     de
        call    free_blocks
        ret     c
fc_old:
        ld      a, (FS2PB + PB_STATE + 1)
        cp      1
        jr      nz, fc_done             ; only fresh-over-old
        ld      hl, (FS2PB + PB_STATE + 9)
        ld      a, h
        or      l
        jr      z, fc_done
        ld      de, (FS2PB + PB_STATE + 11)
        call    free_if_unlinked
        ret     c
fc_done:
        xor     a
        ld      (FS2PB + PB_STATE), a   ; pending state consumed
        ret                             ; carry clear from xor a
fc_bad:
        scf
        ret

; ent_sectors: de = ceil(entcopy size / 256).
; Carry = size needs over 16-bit sectors.
ent_sectors:
        ld      a, (entcopy + 27)
        or      a
        jr      nz, es_bad
        ld      a, (entcopy + 24)
        ld      de, (entcopy + 25)      ; size >> 8
        or      a
        ret     z
        inc     de
        or      a
        ret
es_bad:
        scf
        ret

; free_if_unlinked: hl = start, de = sectors.  Free the
; extent when no live entry points at it any more.
free_if_unlinked:
        push    de
        call    scan_refs
        pop     de
        ret     c
        or      a
        ret     nz                      ; still linked: keep
        ld      hl, (t_refstart)
        jp      free_blocks

; fs2_delete: PB drive/dir/name.  Directories and
; read-only files are refused; the extent is freed only
; when this was its last reference.
fs2_delete:
        call    open_find
        ret     c
        ld      a, (entcopy + 16)
        and     ATTR_DIR | ATTR_RO
        jr      nz, fc_bad
        ld      de, (entcopy + 20)      ; LO0: lock (B12)
        ld      a, (v_drv)
        call    lo_lock_chk
        jr      c, fc_bad               ; bound backing file
        ld      hl, (entcopy + 20)
        ld      (t_start), hl
        call    ent_sectors
        jr      c, fc_bad               ; over 16-bit sectors
        ld      (t_len), de
        call    write_entry1            ; clear the slot
        ret     c
        ld      hl, (t_start)
        ld      a, h
        or      l
        ret     z                       ; empty file: done
        ld      de, (t_len)
        jr      free_if_unlinked
; fs2_mkdir: PB drive/dir(parent)/name -> PB_DIR = new
; directory head.  The new directory's "." points at
; itself, ".." at the parent.
fs2_mkdir:
        call    svc_open_dir1
        ret     c
        ld      hl, (w_head)
        ld      (t_parent), hl
        call    find_absent
        jr      c, fc_bad               ; exists / corrupt
        call    free_slot               ; in (w_head) = parent
        ret     c
        call    alloc1_new              ; preserves e_blk/e_slot
        jr      c, fc_bad
        ld      a, 1
        call    make_dir_block          ; parent in t_parent,
                                        ; head in t_newblk
        ret     c
        ld      a, ATTR_DIR
        ld      (FS2PB + PB_ATTR), a
        ld      hl, 0
        ld      (FS2PB + PB_LOAD), hl
        ld      (FS2PB + PB_SIZE + 2), hl
        ld      hl, 256
        ld      (FS2PB + PB_SIZE), hl
        ld      hl, (t_newblk)
        ld      (t_start), hl
        call    make_entcopy
        xor     a
        call    write_entry
        ret     c
        ld      hl, (t_newblk)
        jp      set_pb_dir              ; carry clear (xor in set_pb_dir)
        ENDIF
        IF      DEFINED FS2_WRT OR DEFINED FS2_UTL
; make_dir_block: write a fresh TDIR block at (t_newblk)
; with parent (t_parent); A = 1 adds the "." / ".." head
; entries, A = 0 writes a plain chain-extension block.
make_dir_block:
        ld      (t_dots), a
        ld      hl, DIRBUF
        ld      de, mg_tdir
        call    zero_stamp
        ld      hl, (t_parent)
        ld      (DIRBUF + 8), hl
        ld      a, (t_dots)
        or      a
        jr      z, mdb_write            ; plain extension block
        call    mtime_now
        ; "." entry at +32
        ld      a, '.'
        ld      (DIRBUF + 32), a
        ld      hl, DIRBUF + 33
        ld      b, 15
        call    pad_sp
        ld      a, ATTR_DIR             ; = 1, also size 256
        ld      (DIRBUF + 48), a        ; attr
        ld      (DIRBUF + 57), a        ; size +25
        ld      hl, (t_newblk)
        ld      (DIRBUF + 52), hl       ; start +20
        ld      hl, t_mtime
        ld      de, DIRBUF + 32 + 28
        ld      c, 4                    ; b = 0 from pad_sp
        ldir
        ; ".." entry at +64: copy "." and patch name/start
        ld      hl, DIRBUF + 32
        ld      de, DIRBUF + 64
        call    ldir32
        ld      a, '.'
        ld      (DIRBUF + 64 + 1), a
        ld      hl, (t_parent)
        ld      (DIRBUF + 64 + 20), hl
mdb_write:
        ld      de, (t_newblk)
        jp      wr_dir
        ENDIF

        IF      DEFINED FS2_WRT
; fs2_rmdir: PB drive/dir(parent)/name.  The directory
; must hold only "." and ".."; its chain blocks are freed.
; The root cannot be removed (it has no parent entry).
fs2_rmdir:
        call    open_find
        ret     c
        call    ent_isdir
        jr      z, fr_bad
        ld      hl, (entcopy + 20)
        ld      (t_newblk), hl          ; target head
        ld      de, (v_root)
        or      a
        sbc     hl, de
        jr      z, fr_bad               ; root
        ; emptiness: every live entry must be "." or ".."
        ld      hl, (t_newblk)
        call    walk_init
fr_blk:
        call    rd_scan
        ret     c
fr_lp:
        ld      a, (hl)
        or      a
        jr      z, fr_nx
        push    hl
        call    dot_chk
        pop     hl
        jr      nc, fr_bad              ; a real entry: not empty
fr_nx:
        ld      de, 32
        add     hl, de
        djnz    fr_lp
        call    dir_chain_next
        jr      nc, fr_blk
        or      a
        jr      nz, fr_bad
fr_empty:
        ; clear the parent entry (e_blk/e_slot from the find;
        ; DIRBUF has moved on but the location is recorded)
        call    write_entry1
        ret     c
        ; free the chain blocks
        ld      hl, (t_newblk)
        ld      (w_blk), hl
fr_free:
        call    rd_wblk
        ret     c
        ld      hl, (DIRBUF + 4)
        ld      (t_nextblk), hl
        ld      hl, (w_blk)
        ld      de, 1
        call    free_blocks
        ret     c
        ld      hl, (t_nextblk)
        ld      a, h
        or      l
        ret     z
        ld      (w_blk), hl
        jr      fr_free
fr_bad:
        scf
        ret

; fs2_link: PB drive/dir/name = existing file, PB_PTR =
; new name (16 bytes), PB_DIR2 = new parent head (0 =
; root).  Directory links are refused; linking an empty
; file creates an independent empty file.
fs2_link:
        call    open_find
        ret     c
        call    ent_isdir
        jr      nz, fl_bad
        ; set up the new name (entcopy survives the
        ; absent/slot scans below: neither writes it)
        ld      hl, (FS2PB + PB_PTR)
        ld      de, FS2PB + PB_NAME
        call    ldir16
        call    norm_name
        ret     c
        call    name_reserved
        ret     c
        ; new parent (0 = root, range-checked as PB_DIR)
        ld      hl, FS2PB + PB_DIR2
        call    get_dir_at
        jr      c, fl_bad
        ld      (w_head), hl
        call    find_absent
        jr      c, fl_bad               ; name taken / corrupt
        call    free_slot
        ret     c
        ; build the link entry from the source entry
        call    name_to_entcopy
        ld      hl, (entcopy + 20)
        ld      a, h
        or      l
        jr      nz, fl_write
        ; empty source: independent empty file, fresh mtime
        call    stamp_ent
fl_write:
        xor     a
        jp      write_entry
fl_bad:
        scf
        ret
        ENDIF

        IF      NOT DEFINED FS2_UTL AND NOT DEFINED FS2_WRT
; fs2_path: resolve the NUL-terminated path at PB_PTR.
; Grammar: [FD0:|RD0:|RD1:|HD0:|LO0:] [/] component {/ component}; the
; separator is '/' only (D5), backslash is malformed.  PB_DRV/PB_DIR give the
; starting drive and cwd head (0 = root); a drive prefix
; overrides the drive, a leading slash restarts at that
; drive's root, otherwise resolution is cwd-relative (the
; cwd belongs to the named drive; the caller keeps per-
; drive cwd state, spec 3.7.2).  On return PB_DRV is the
; resolved drive, PB_DIR the parent directory head and
; PB_NAME the last component, ready for FIND/ALLOC/DELETE;
; PB_FLAG reports bit0 exists / bit1 directory / bit2 a
; trailing slash was present.  Carry set = the target does
; not exist (PB still filled for creation), the path is
; malformed, or an intermediate component is not a
; directory (A = 1 then, and for corruption).
fs2_path:
        ld      hl, (FS2PB + PB_PTR)
        ld      (p_ptr), hl
        xor     a
        ld      (p_trail), a
        ; drive prefix?  FD0: / RD0: / RD1: (anything
        ; else with a colon is rejected by norm_name
        ; as a malformed component, as before)
        ld      hl, (p_ptr)
        call    upcase_hl
        ld      c, a                    ; F / R / H / L
        inc     hl
        call    upcase_hl
        ld      b, 'D'
        ld      a, c
        cp      'L'
        jr      nz, fp_2nd
        ld      b, 'O'                  ; LO0:
fp_2nd:
        call    upcase_hl
        cp      b
        jr      nz, fp_nodrive
        inc     hl
        ld      a, (hl)
        sub     '0'
        cp      2
        jr      nc, fp_nodrive          ; unit digit not 0/1
        ld      e, a
        inc     hl
        ld      a, (hl)
        cp      ':'
        jr      nz, fp_nodrive
        ld      a, c
        cp      'R'
        jr      z, fp_rd
        cp      'H'
        jr      z, fp_hd
        cp      'L'
        jr      z, fp_lo
        cp      'F'
        jp      nz, fp_bad              ; unknown device
        ld      a, e
        or      a
        jp      nz, fp_bad              ; FD1: no device
        xor     a
        jr      fp_setdrv
fp_hd:
        ld      a, e
        or      a
        jp      nz, fp_bad              ; HD1: no device
        ld      a, 3                    ; HD0: = drive 3
        jr      fp_setdrv
fp_lo:
        ld      a, e
        or      a
        jp      nz, fp_bad              ; LO1: no device
        ld      a, 4                    ; LO0: = drive 4
        jr      fp_setdrv
fp_rd:
        ld      a, e
        inc     a                       ; RD0 = 1, RD1 = 2
fp_setdrv:
        ld      (FS2PB + PB_DRV), a
        inc     hl                      ; past the colon
        ld      (p_ptr), hl
fp_nodrive:
        call    v_open
        ret     c
        ; starting head: root after a leading slash, else cwd
        ld      hl, (p_ptr)
        ld      a, (hl)
        call    is_sep
        jr      z, fp_root
        call    get_dir                 ; cwd (0 = root)
        ret     c
        jr      fp_head
fp_root:
        ld      hl, (v_root)
fp_head:
        ld      (w_head), hl
        ; component loop
fp_comp:
        call    path_component          ; PB_NAME, carry = end
        jr      nc, fp_havecomp
        ld      a, (p_bad)
        or      a
        jp      nz, fp_bad
        jr      fp_end
fp_havecomp:
        ; is there more path after this component?
        ld      hl, (p_ptr)
        ld      a, (hl)
        or      a
        jr      z, fp_last
        ; intermediate: must be a directory ("." / ".." are
        ; real entries, so the plain find handles them)
        call    find_in_dir
        jr      c, fp_bad1
        call    ent_isdir
        jr      z, fp_bad1
        ld      hl, (entcopy + 20)
        ld      (w_head), hl
        jr      fp_comp
fp_last:
        call    set_pb_parent           ; parent head
        call    find_in_dir
        jr      c, fp_absent
        ld      b, 1                    ; exists
        call    ent_isdir
        jr      z, fp_trailchk
        set     1, b                    ; directory
fp_trailchk:
        ld      a, (p_trail)
        or      a
        jr      z, fp_store
        set     2, b                    ; trailing slash
        bit     1, b
        jr      nz, fp_store            ; slash on a directory
        ld      a, b
        ld      (FS2PB + PB_FLAG), a
        scf                             ; slash on a file: error
        ret
fp_store:
        ld      a, b
        ld      (FS2PB + PB_FLAG), a
        ret                             ; carry clear on both paths
fp_absent:
        or      a
        jr      nz, fp_bad1             ; corrupt
        ; Overlay fallback (spec 3.7.6): "/.NAME" absent
        ; from the root is sought in /LIB (lib_try);
        ; fp_last then re-finds it there (w_head = holder)
        ; and reports exists/directory/trailing as usual.
        ld      hl, (FS2PB + PB_DIR)
        ld      a, h
        or      l
        jr      nz, fp_absent2          ; parent not root
        call    lib_try
        jr      nc, fp_last
fp_absent2:
        ld      a, (p_trail)
        add     a, a
        add     a, a                    ; trailing -> bit2
        ld      (FS2PB + PB_FLAG), a
        xor     a
        scf
        ret
fp_end:
        ; no component at all: the target is the starting
        ; directory itself (root or cwd), named "."
        call    set_pb_parent
        ld      hl, FS2PB + PB_NAME
        ld      b, 16
        call    pad_sp
        ld      a, '.'
        ld      (FS2PB + PB_NAME), a
        ld      b, 1 + 2                ; exists, directory
        jr      fp_trailchk
; set_pb_parent: PB_DIR = (w_head), with the root head
; normalised to 0 (the PB root convention).
set_pb_parent:
        ld      hl, (w_head)
        ld      de, (v_root)
        call    cmp_hl_de               ; hl preserved
        jr      nz, spp_actual
        ld      hl, 0
spp_actual:
        jp      set_pb_dir
fp_bad:
        xor     a
        jr      fp_scf
fp_bad1:
        ld      a, 1
fp_scf:
        scf
        ret


; path_component: copy the next component at (p_ptr) into
; PB_NAME (space-padded, case preserved, validated), advance
; p_ptr past it and any separators, and set (p_trail) when
; the path ended with a separator.  Carry set = no more
; components (end of string).  A malformed component
; (over 16 chars, bad character) also returns carry set
; with (p_bad) = 1; fs2_path treats that as an error via
; the p_bad check in fp_comp's caller path... in fact the
; caller distinguishes by (p_bad) after carry.
path_component:
        xor     a
        ld      (p_bad), a
        ld      hl, (p_ptr)
pc_skip:
        ld      a, (hl)
        call    is_sep
        jr      nz, pc_have
pc_skip1:
        inc     hl
        jr      pc_skip
pc_have:
        or      a
        jr      z, pc_end
        ld      (p_ptr), hl
        ld      de, FS2PB + PB_NAME
        ld      b, 16
pc_copy:
        ld      a, (hl)
        or      a
        jr      z, pc_pad
        call    is_sep
        jr      z, pc_pad
        ld      a, b
        or      a
        jr      z, pc_toolong
        ld      a, (hl)
        ld      (de), a
        inc     hl
        inc     de
        dec     b
        jr      pc_copy
pc_pad:
        ld      (p_ptr), hl
        ld      a, b
        or      a
        jr      z, pc_validate
        ex      de, hl
        call    pad_sp
        ex      de, hl
pc_validate:
        call    norm_name
        jr      c, pc_bad
        ; advance past separators; note a trailing one
        ld      hl, (p_ptr)
        xor     a
        ld      (p_trail), a
pc_adv:
        ld      a, (hl)
        call    is_sep
        jr      nz, pc_advdone
pc_adv1:
        ld      a, 1
        ld      (p_trail), a
        inc     hl
        jr      pc_adv
pc_advdone:
        ld      (p_ptr), hl
        ld      a, (hl)
        or      a
        jr      z, pc_ret               ; end: p_trail stands
        xor     a
        ld      (p_trail), a            ; more follows
pc_ret:
        or      a                       ; carry clear: component
        ret
pc_end:
        scf
        ret
pc_toolong:
pc_bad:
        ld      a, 1
        ld      (p_bad), a
        scf
        ret

        ENDIF
        IF      DEFINED FS2_UTL
; fs2_format: explicitly format the PB drive as FS1 ver.1.
; PB_NAME = volume label, PB_SIZE low word = total blocks
; override (0 = take the total from MINFO; required for a
; RAMDISK that MINFO cannot describe yet).  This is the
; only ver.1 formatting path: the default initialisation
; (FS_INIT / the I command) keeps writing ver.0, and
; system disks stay ver.0 (spec 3.7.2).
; ff_descblk: de = descriptor block (FD 32, else 0).
ff_descblk:
        ld      a, (v_drv)
        or      a
        ld      de, 32
        ret     z
        ld      e, 0
        ret
fs2_format:
        ld      a, (FS2PB + PB_DRV)
        cp      5
        jp      nc, ff_bad
        ld      (v_drv), a
        call    norm_name
        jr      nc, ff_label
        ; a blank label is allowed: substitute the default
        ld      hl, ff_deflabel
        ld      de, FS2PB + PB_NAME
        call    ldir16
ff_label:
        ld      hl, (FS2PB + PB_SIZE)
        ld      a, h
        or      l
        jr      nz, ff_total
        ld      a, (v_drv)
        cp      3
        jr      z, ff_hdtot
        cp      4
        jr      z, ff_lotot
        ld      hl, DIRBUF
        call    C_MINFO2                ; total at +10 even when
        ld      hl, (DIRBUF + 10)       ; the FD read failed
        ld      a, h
        or      l
        jr      nz, ff_total
        ld      a, (v_drv)
        or      a
        jp      nz, ff_bad              ; RAMDISK total unknown
        ld      hl, 1280
        jr      ff_total
ff_hdtot:
        xor     a                       ; HDDRV info: capacity
        call    hd_io                   ; capped at 65535
        jp      c, ff_bad               ; no HDDRV / no device
        ld      a, h
        or      l
        jp      z, ff_bad
        jr      ff_total
ff_lotot:
        ; unbound / read-only is refused by the first
        ; wr_dir below (lo_rec_io), before any write
        ld      hl, (LOOPREC + LO_BLOCKS + 2)
        ld      a, h
        or      l
        ld      hl, 0ffffh              ; cap 65535
        jr      nz, ff_total
        ld      hl, (LOOPREC + LO_BLOCKS)
        ld      a, h
        or      l
        jp      z, ff_bad
ff_total:
        ld      (v_cap), hl
        ld      a, (v_drv)
        or      a
        jr      nz, ff_rd
        ld      hl, 40
        ld      (v_idx), hl
        ld      hl, 48
        ld      (v_dstart), hl
        jr      ff_geom
ff_rd:
        ld      hl, 8
        ld      (v_idx), hl
        ld      hl, 10
        ld      (v_dstart), hl
ff_geom:
        ld      hl, (v_dstart)
        inc     hl
        call    cmp_cap
        jp      nc, ff_bad              ; too small
        ld      hl, (v_dstart)
        ld      (v_root), hl
        ; zero the old directory area (8 blocks), then write
        ; the descriptor into its first block; the rest stays
        ; zero so old tools see an empty directory.
        call    ff_descblk
ff_zdir:
        ld      (t_blk), de
        ld      b, 8
ff_zlp:
        push    bc
        ld      hl, DIRBUF
        ld      b, 0
        call    zero_hl_b
        ld      de, (t_blk)
        call    wr_dir
        pop     bc
        ret     c
        ld      hl, (t_blk)
        inc     hl
        ld      (t_blk), hl
        djnz    ff_zlp
        ld      hl, DIRBUF
        ld      de, mg_tosd
        call    zero_stamp
        ld      a, 3
        ld      (DIRBUF + 4), a         ; generation 3
        xor     a
        ld      (DIRBUF + 5), a         ; +5 = 0: ver.0 guard fails
        ld      hl, (v_cap)
        ld      (DIRBUF + 6), hl        ; next-free pinned to end
        ld      hl, (v_dstart)
        ld      (DIRBUF + 8), hl
        ld      hl, (v_cap)
        ld      (DIRBUF + 10), hl
        ld      hl, (v_idx)
        ld      (DIRBUF + 12), hl
        ld      a, 3
        ld      (DIRBUF + 14), a        ; bit0 index + bit1 ver.1
        call    ff_descblk
ff_wdesc:
        call    wr_dir
        ret     c
        ; FD reserve records 42..47 stay zero
        ld      a, (v_drv)
        or      a
        jr      nz, ff_super
        ld      de, 42
        ld      (t_blk), de
        ld      b, 6
ff_zres:
        push    bc
        ld      hl, DIRBUF
        ld      b, 0
        call    zero_hl_b
        ld      de, (t_blk)
        call    wr_dir
        pop     bc
        ret     c
        ld      hl, (t_blk)
        inc     hl
        ld      (t_blk), hl
        djnz    ff_zres
ff_super:
        ld      hl, IDXBUF
        ld      de, mg_tos1
        call    zero_stamp
        ld      a, 1
        ld      (IDXBUF + 4), a         ; format version 1
        ld      (IDXBUF + 5), a         ; mtime trusted (RTC)
        ld      hl, (v_cap)
        ld      (IDXBUF + 8), hl
        ld      hl, (v_root)
        ld      (IDXBUF + 12), hl
        ld      hl, FS2PB + PB_NAME
        ld      de, IDXBUF + 16
        call    ldir16
        call    mtime_now
        ld      hl, (t_mtime)
        ld      (IDXBUF + 32), hl
        ld      (IDXBUF + 36), hl
        ld      hl, (t_mtime + 2)
        ld      (IDXBUF + 34), hl
        ld      (IDXBUF + 38), hl
        ld      de, (v_idx)
        inc     de
        call    wr_idx
        ret     c
        ; root directory block
        ld      hl, (v_root)
        ld      (t_newblk), hl
        ld      (t_parent), hl
        ld      a, 1                     ; with "." / ".."
        call    make_dir_block
        ret     c
        ; free index: one extent after the root block
        ld      hl, IDXBUF
        ld      de, mg_tosg
        call    zero_stamp
        ld      a, 1
        ld      (IDXBUF + 4), a
        ld      hl, (v_dstart)
        inc     hl
        ld      (IDXBUF + 16), hl
        ld      de, (v_cap)
        ex      de, hl
        or      a
        ld      de, (v_dstart)
        inc     de
        sbc     hl, de                  ; cap - (dstart + 1)
        ld      (IDXBUF + 20), hl
        ld      de, (v_idx)
        call    wr_idx
        ret     c
        ld      hl, (v_root)
        call    set_pb_dir
        or      a
        ret
ff_bad:
        scf
        ret
ff_deflabel:
        db      "FS1V1           "

        ELSE
        IF      NOT DEFINED FS2_WRT
fs2_format:
        scf                             ; in FS2UTL overlay
        ret
        ENDIF
        ENDIF

        IF      NOT DEFINED FS2_UTL AND NOT DEFINED FS2_WRT
; ---------------------------------------------------------------
; Compatibility entries for the existing interfaces on a
; ver.1 volume (root directory only, 10-character names,
; 64 KB files; spec 3.7.2).  The kernel veneer fills the
; PB (drive, dir = 0, name) before calling these.
; ---------------------------------------------------------------

; fs2_compat_find: -> HL = synthetic 16-byte entry in
; DIRBUF + 16 (name 10 / start LE16 / size LE16 / load
; LE16), carry clear; carry set when absent, a directory,
; or beyond the old interface's reach (name over 10 chars
; cannot be asked for, size/start over 16 bits).  The
; synthetic entry is a read-only snapshot: writing it back
; with the old directory-save path is not supported.
fs2_compat_find:
        call    fs2_find
        ret     c
        call    ent_isdir
        jr      nz, cf_bad
        ld      hl, (entcopy + 22)      ; start/size high halves
        ld      a, h
        or      l
        ld      hl, (entcopy + 26)
        or      h
        or      l
        jr      nz, cf_bad
        ld      hl, entcopy
        ld      de, DIRBUF + 16
        ld      bc, 10
        ldir
        ld      hl, (entcopy + 20)
        ld      (DIRBUF + 26), hl       ; start (low)
        ld      hl, (entcopy + 24)
        ld      (DIRBUF + 28), hl       ; size (low)
        ld      hl, (entcopy + 18)
        ld      (DIRBUF + 30), hl
        ld      hl, DIRBUF + 16
        ret                             ; carry clear from fs2_find
cf_bad:
        scf
        ret

; fs2_compat_write: retained in the entry table but not
; dispatched (the veneer synthesises compat WRITE from
; ALLOC + record stream + COMMIT, spec 3.7.3, which is
; what lets ALLOC/COMMIT live in FS2WRT); explicit
; refusal here, the FS1 shape.
fs2_compat_write:
        scf
        ret

; fs2_compat_load: load the PB root file to its recorded
; load address (or PB_LOAD when PB_FLAG bit3 is set, the
; R-override form).  Exactly size bytes land in memory
; (the last partial sector goes through DIRBUF).  PB
; start/size/load describe the load on return.
fs2_compat_load:
        ld      hl, (FS2PB + PB_LOAD)
        ld      (t_load), hl            ; override candidate
        call    fs2_find
        ret     c
        call    ent_isdir
        jr      nz, cl_bad
        ld      hl, (entcopy + 26)
        ld      a, h
        or      l
        jr      nz, cl_bad              ; over 64 KB: old iface
        ld      hl, (entcopy + 20)
        ld      (t_blk), hl
        ld      bc, (entcopy + 24)      ; bytes remaining
        ld      hl, (entcopy + 18)
        ld      (t_ptr), hl
        ld      a, (FS2PB + PB_FLAG)
        and     8
        jr      z, cl_go
        ld      hl, (t_load)
        ld      (t_ptr), hl
cl_go:
        ld      hl, (t_ptr)
        ld      (FS2PB + PB_LOAD), hl
        ; A load into the module seat itself (0D000h-,
        ; e.g. .EPOOL, which shares the seat) would
        ; overwrite this module mid-load.  Run a small
        ; relocatable stub from DIRBUF instead; its
        ; state lives in registers and FSMSCR cells,
        ; and the tail sector goes through IDXBUF.
        ld      a, h
        and     0f0h
        cp      0d0h
        jr      nz, cl_lp
        ld      a, (v_drv)
        cp      3
        jr      nc, cl_bad               ; HD/LO seat load: the
                                        ; stub's hd_io would be
                                        ; overwritten mid-load;
                                        ; copy via FD/RD first
        ld      hl, cl_stub
        ld      de, DIRBUF
        ld      bc, cl_stub_end - cl_stub
        ldir
        ld      de, (t_blk)
        ld      hl, (t_ptr)
        ld      bc, (entcopy + 24)
        jp      DIRBUF
cl_lp:
        ld      a, b
        or      a
        jr      z, cl_tail
        ; a full sector remains
        ld      de, (t_blk)
        ld      hl, (t_ptr)
        call    v_read
        ret     c
        call    adv_blk_ptr
        dec     b                       ; 256 bytes done
        jr      cl_lp
cl_tail:
        ld      a, c
        or      a
        ret     z
        ld      de, (t_blk)
        call    rd_dir
        ret     c
        ld      hl, DIRBUF
        ld      de, (t_ptr)
        ld      b, 0
        ldir
        ret                             ; carry clear from rd_dir
cl_bad:
        scf
        ret
cl_stub:
        ld      a, b
        or      a
        jr      z, cl_stub_tail
        push    bc
        push    de
        push    hl
        call    DIRBUF + (cl_stub_read - cl_stub)
cl_stub_chk:
        pop     hl
        pop     de
        pop     bc
        ret     c
        inc     de
        inc     h
        dec     b
        jr      cl_stub
cl_stub_tail:
        ld      a, c
        or      a
        ret     z
        push    hl
        ld      hl, IDXBUF
        call    DIRBUF + (cl_stub_read - cl_stub)
cl_stub_tchk:
        pop     de
        ret     c
        ld      hl, IDXBUF
        ld      b, 0
        ldir
        ret                             ; carry clear from the read
cl_stub_read:
        ld      a, (v_drv)
        or      a
        jp      z, C_DREAD2
        ld      a, (0e904h)             ; cur_drv: select unit
        ld      (0e9adh), a             ; v_savdrv cell
        ld      a, (v_drv)
        ld      (0e904h), a
        call    C_RREAD2
        push    af
        ld      a, (0e9adh)
        ld      (0e904h), a
        pop     af
        ret
cl_stub_end:

; adv_blk_ptr: (t_blk)++, (t_ptr) += 256.
adv_blk_ptr:
        ld      hl, (t_blk)
        inc     hl
        ld      (t_blk), hl
        ld      hl, t_ptr + 1
        inc     (hl)                    ; ptr += 256
        ret

        ENDIF
; Entry stubs for the split build: each module refuses
; the entries the veneer routes elsewhere (main =
; probe/find/path/compat, FS2WRT = the write classes,
; FS2UTL = format/enum/rename/rebuild; FS2UTL's table
; points at its own bad entry, so it needs no stubs).
        IF      DEFINED FS2_WRT
fs2_find:
fs2_path:
fs2_compat_find:
fs2_compat_write:
fs2_compat_load:
fs2_format:
        scf
        ret
        ELSE
        IF      NOT DEFINED FS2_UTL
fs2_alloc:
fs2_commit:
fs2_delete:
fs2_mkdir:
fs2_rmdir:
fs2_link:
        scf
        ret
        ENDIF
        ENDIF

; ---------------------------------------------------------------
; Module data.
; ---------------------------------------------------------------
mg_tosd:
        db      "TOSD"
mg_tos1:
        db      "TOS1"
mg_tosg:
        db      "TOSG"
mg_tdir:
        db      "TDIR"
; Volume cells live in the module-scratch tail
; (FSMSCR+128.., the hole up to FSMPB), not in the
; module image: the seat cap leaves no room for them.
v_drv           equ     FSMSCR + 128
v_dstart        equ     FSMSCR + 129
v_cap           equ     FSMSCR + 131
v_idx           equ     FSMSCR + 133
v_root          equ     FSMSCR + 135
v_claim         equ     FSMSCR + 137
v_dir           equ     FSMSCR + 138
v_savdrv        equ     FSMSCR + 122
; w_head/w_blk/w_guard/e_blk/e_slot live in the scratch
; tail (FSMSCR+123..127, +139..140; the path prefix
; cells +120..122 are dead, registers carry it now).
w_head          equ     FSMSCR + 123
w_blk           equ     FSMSCR + 125
w_guard         equ     FSMSCR + 127
; e_blk/e_slot stay in the image: ALLOC sets them and
; COMMIT (a later module call) reads them, and the
; scratch is not preserved between calls.
e_blk: dw 0
e_slot: db 0
; entcopy overlays the scan visited table's second half
; (FSMSCR+32..63): scan_refs clobbers it, but every
; scan_refs caller has already extracted what it needs
; from entcopy (alloc reuse/fresh, delete, commit), and
; FIND's returned HL points here for immediate copy.
entcopy         equ     FSMSCR + 32
t_start:
        dw      0
t_len:
        dw      0
t_want:
        dw      0
t_parent:
        dw      0
t_newblk:
        dw      0
t_nextblk:
        dw      0
t_tailblk:
        dw      0
t_blk:
        dw      0
; compat/path temporaries overlay the free scan-scratch
; tail (FSMSCR+112..119; the scan stack ends at +111 and
; the path prefix sits at +120).
t_ptr           equ     FSMSCR + 112
t_load          equ     FSMSCR + 114
t_reqsize       equ     FS2PB + 58      ; PB tail: ALLOC state
                                        ; ends at +57, the
                                        ; veneer scratch is
                                        ; +62/+63; scan/extent
                                        ; temporaries overlay
                                        ; FSMSCR+116..119, so
                                        ; the compat size must
                                        ; not live there
t_mtime         equ     FSMSCR + 112
; free_blocks neighbour cells overlay the scan visited
; table head (FSMSCR+0..12, blk/slot adjacency kept for
; fb_record): they are set before every use and dead
; across scan_refs.
t_newend        equ     FSMSCR + 0
t_leftblk       equ     FSMSCR + 2
t_leftslot      equ     FSMSCR + 4
t_rightblk      equ     FSMSCR + 5
t_rightslot     equ     FSMSCR + 7
t_insblk        equ     FSMSCR + 8
t_insslot       equ     FSMSCR + 10
t_extstart      equ     FSMSCR + 11
t_slot          equ     FSMSCR + 118
t_idxguard      equ     FSMSCR + 117
t_dots          equ     FSMSCR + 120
t_dirblkcnt     equ     FSMSCR + 121
t_refstart:
        dw      0
t_refcnt        equ     FSMSCR + 137
t_viscnt        equ     FSMSCR + 139
t_stkcnt        equ     FSMSCR + 140
t_depth         equ     FSMSCR + 116
t_pushdep       equ     FSMSCR + 117
t_pushhl        equ     FSMSCR + 118
p_ptr           equ     FSMSCR + 112
p_trail         equ     FSMSCR + 114
p_bad           equ     FSMSCR + 115
f_fold          equ     FSMSCR + 119 ; 0 exact / 1 folded / 2 preset exact-only
; ALLOC pending state lives directly in the PB (it must
; survive module eviction between ALLOC and COMMIT).
st_kind         equ     FS2PB + PB_STATE + 1
st_eslot        equ     FS2PB + PB_STATE + 2
st_eblk         equ     FS2PB + PB_STATE + 3
st_rsec         equ     FS2PB + PB_STATE + 5
st_start        equ     FS2PB + PB_STATE + 7
st_oldstart     equ     FS2PB + PB_STATE + 9
st_oldsec       equ     FS2PB + PB_STATE + 11
st_attr         equ     FS2PB + PB_STATE + 13
st_drive        equ     FS2PB + PB_STATE + 14
