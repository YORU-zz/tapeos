; tmake-common.inc - shared path / volume helpers for
; TMAKE's two phases (2026-12-22 extension): the decide
; phase assembled at 0x4000 (src/tmake.z80) and the
; recipe executor assembled at the resident seat
; 0xC600 (src/tmakeexec.z80).  Both include this file;
; the including program defines IOCS_BASE, NAMEBUF,
; CUR_DRV, DIRBUF (256B) and F2PB before the include.
;
; Device descriptors / paths (roadmap 045): a name may
; carry an FD0:/RD0:/RD1: descriptor and, on an FS1
; ver.1 volume, a hierarchical path (FD0:/BIN/FOO,
; RD0:FOO = that drive's cwd, a bare BIN/FOO is
; cwd-relative on the current drive; the DEL/TOUCH
; rule).  The descriptor alone decides that file's
; drive.  On a ver.0 / legacy volume the name after
; the prefix is a plain root name (the current-drive
; cell is switched for the lookup and restored); a
; path there reads as missing.  An unsupported
; descriptor (FD1:/HD0: etc.) and an unreadable /
; blank / foreign volume also read as missing: the
; MINFO gate in path_resolve keeps a search from ever
; reaching FS_BEGIN on a blank volume (which would
; auto-format it; the pathlib.inc rule, spec 3.7.4).

C_CONOUT        equ     IOCS_BASE + 3 * 2
C_PRTMSG        equ     IOCS_BASE + 3 * 3
C_CRLF          equ     IOCS_BASE + 3 * 4
C_DREAD         equ     IOCS_BASE + 3 * 15
C_RREAD         equ     IOCS_BASE + 3 * 24
C_MINFO         equ     IOCS_BASE + 3 * 31

; upcase: a -> upper case (ASCII letters only)
upcase:
        cp      'a'
        ret     c
        cp      'z' + 1
        ret     nc
        sub     32
        ret

; print_str: hl = NUL-terminated string to screen
print_str:
        ld      a, (hl)
        or      a
        ret     z
        push    hl
        call    C_CONOUT
        pop     hl
        inc     hl
        jr      print_str

; skip_sp: hl -> past spaces/tabs
skip_sp:
        ld      a, (hl)
        cp      ' '
        jr      z, ss_adv
        cp      9
        ret     nz
ss_adv:
        inc     hl
        jr      skip_sp

; pfx_drive: hl = text -> a = drive 0/1/2 from an
; FD0:/RD0:/RD1: prefix (hl past it), 0ffh = no prefix
; (hl unchanged); carry = unsupported descriptor.
pfx_drive:
        push    hl
        ld      b, 4
pf_len:
        ld      a, (hl)
        cp      021h
        jr      c, pf_none              ; shorter than "FD0:"
        inc     hl
        djnz    pf_len
        dec     hl
        ld      a, (hl)
        cp      ':'
        jr      nz, pf_none
        pop     hl
        push    hl
        ld      a, (hl)
        call    upcase
        cp      'F'
        jr      z, pf_fd
        cp      'R'
        jr      nz, pf_bad
        ld      b, 1
        jr      pf_rest
pf_fd:
        ld      b, 0
pf_rest:
        inc     hl
        ld      a, (hl)
        call    upcase
        cp      'D'
        jr      nz, pf_bad
        inc     hl
        ld      a, (hl)
        cp      '0'
        jr      z, pf_ok
        cp      '1'
        jr      nz, pf_bad
        ld      a, b
        or      a
        jr      z, pf_bad               ; FD1: no device
        inc     b                       ; RD1: b = 2
pf_ok:
        inc     hl
        inc     hl                      ; past "0:" / "1:"
        ld      a, b
        pop     de                      ; discard saved text
        or      a
        ret
pf_none:
        pop     hl
        ld      a, 0ffh
        or      a
        ret
pf_bad:
        pop     hl
        scf
        ret

; path_resolve: hl = text -> (rf_drv) = effective
; drive (descriptor wins, else CUR_DRV), hl = text
; past any descriptor.  Carry clear = FS1 ver.1
; volume; carry set + a = 0 = ver.0 / legacy readable
; volume; a = 1 = bad descriptor; a = 2 = unreadable /
; blank / foreign volume (never FS_BEGIN there).
path_resolve:
        call    pfx_drive
        jr      c, pr_bad
        cp      0ffh
        jr      nz, pr_drv
        ld      a, (CUR_DRV)
pr_drv:
        ld      (rf_drv), a
        push    hl
        call    f2_is_ver1              ; a = drive
        pop     hl                      ; carry + a kept
        ret
pr_bad:
        ld      a, 1
        scf
        ret

; f2_is_ver1: a = drive -> carry clear when the volume
; claims FS1 ver.1 (generation 3 + flag bit1); carry
; set + a = 0 readable ver.0 / legacy, a = 2 MINFO
; failure (blank / foreign / absent).
f2_is_ver1:
        ld      hl, DIRBUF
        call    C_MINFO
        jr      c, f2v_unread
        ld      a, (DIRBUF + 4)
        cp      3
        jr      nz, f2v_no
        ld      a, (DIRBUF + 14)
        and     2
        jr      z, f2v_no
        or      a
        ret
f2v_no:
        xor     a
        scf
        ret
f2v_unread:
        ld      a, 2
        scf
        ret

; f2_path: hl = stripped path, a = drive.  FS2_PATH
; with that drive's cwd.  Carry = absent / error; PB
; flag/name/parent/start/size/load filled (spec
; 3.7.2).
f2_path:
        push    hl
        push    af
        ld      hl, F2PB
        ld      b, 64
        xor     a
f2p_z:
        ld      (hl), a
        inc     hl
        djnz    f2p_z
        pop     af
        ld      (F2PB), a
        ld      b, a
        ld      a, 4
        rst     008h
        db      05fh                    ; ENV get cwd
        jr      c, f2p_nocwd
        ld      de, F2PB + 18
        ld      bc, 4
        ldir
f2p_nocwd:
        pop     hl
        ld      (F2PB + 36), hl
        rst     008h
        db      059h                    ; FS2_PATH
        ret

        IF      NOT DEFINED EXECUTOR
; cur_switch / cur_restore: point CUR_DRV at (rf_drv)
; for a ver.0 kernel lookup, then put it back.  The
; kernel layer state is re-established by every
; FS_BEGIN, so no other state needs saving.
cur_switch:
        ld      a, (CUR_DRV)
        ld      (st_cur), a
        ld      a, (rf_drv)
        ld      (CUR_DRV), a
        ret
cur_restore:
        ld      a, (st_cur)
        ld      (CUR_DRV), a
        ret

; set_namebuf: hl = name text -> NAMEBUF (10, space
; pad, upper-cased). Carry = bad (empty / too long /
; path separator).
set_namebuf:
        ld      de, NAMEBUF
        ld      b, 10
sn_lp:
        ld      a, (hl)
        cp      021h
        jr      c, sn_pad
        cp      '/'
        jr      z, sn_bad
        cp      ':'
        jr      z, sn_bad
        call    upcase
        ld      (de), a
        inc     hl
        inc     de
        dec     b
        jr      nz, sn_lp
        ld      a, (hl)
        cp      021h
        jr      c, sn_ok
        jr      sn_bad
sn_pad:
        ld      a, b
        cp      10
        jr      z, sn_bad               ; empty name
sn_padlp:
        ld      a, ' '
        ld      (de), a
        inc     de
        dec     b
        jr      nz, sn_padlp
sn_ok:
        or      a
        ret
sn_bad:
        scf
        ret
        ENDIF

; read_sectors: de = start, bc = size, hl = dst,
; on drive (rf_drv).  Carry = read error.
read_sectors:
        ld      a, b
        or      c
        ret     z
        ld      (rs_rec), de
        ld      (rs_dst), hl
        ld      hl, 255
        add     hl, bc
        ld      a, h
        ld      (rs_sec), a
rs_lp:
        ld      a, (rs_sec)
        or      a
        ret     z                       ; carry clear from or
        dec     a
        ld      (rs_sec), a
        ld      hl, (rs_dst)
        ld      de, (rs_rec)
        ld      a, (rf_drv)
        or      a
        jr      nz, rs_ram
        call    C_DREAD
        jr      rs_chk
rs_ram:
        call    C_RREAD
rs_chk:
        ret     c
        ld      hl, (rs_dst)
        ld      de, 256
        add     hl, de
        ld      (rs_dst), hl
        ld      hl, (rs_rec)
        inc     hl
        ld      (rs_rec), hl
        jr      rs_lp

; env_path / env_lib: -> hl = PATH / LIBPATH string
; (ENV service state; do not write).  On a kernel
; without the ENV service the built-in defaults are
; returned, so search still works read-only (the
; pathlib.inc rule).
env_path:
        xor     a
        ld      de, def_path
        jr      env_get
env_lib:
        ld      a, 2
        ld      de, def_lib
env_get:                                ; a = op, de = default
        rst     008h
        db      05fh                    ; ENV service
        ret     nc
        ex      de, hl
        ret
def_path:
        db      "FD0:/BIN;RD0:/BIN", 0
def_lib:
        db      "FD0:/SHARE;FD0:/LIB;RD0:/SHARE;RD0:/LIB", 0

rf_drv:         db      0
st_cur:         db      0
rs_rec:         dw      0
rs_dst:         dw      0
rs_sec:         db      0
