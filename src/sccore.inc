; sccore.inc - the shared Small-C front end for SCC
; (compiler) and SCI (JIT interpreter). Included by both
; drivers; see scc.z80 / sci.z80 for the program shells.
; OUROBO/ROS reproduction project (P2), roadmap item 7.
;
; In the fiction, the C language of the new OS grows out of
; the X1/Z80 TinyBASIC work (ep. 161: the language ancestor
; is TinyBASIC, first written in K&R style); the ANSI-C
; self-hosting compiler of ep. 161 is ROS-era and out of
; scope here. This is the TOS-era Small-C: a Small-C-class
; subset compiler for TOSD programs. The subset definition
; (what is in, what is dropped, and why) is in
; smallc-tos.md.
;
; Architecture (inherited from TinyBASIC's tbcore, see
; tinybasic.md): the source is streamed from FD once per
; pass, like NEWASM. Three passes: pass 1 collects global
; variables and function signatures; pass 2a measures
; (parses everything, computes frame layouts, code sizes,
; the literal pool and the used library set); pass 2b emits
; the identical parse into the output buffer. Every
; emitted instruction has a size that does not depend on
; addresses (absolute jumps and calls everywhere), so the
; two parses agree exactly and no fixup list is needed:
; the TOSR relocation bitmap is written directly during
; emission. The JIT driver (SCI) reuses the same passes
; per function at call time, exactly like TBI.
;
; Differences from the TinyBASIC front end:
;   - C lexer: case-sensitive identifiers, char literals,
;     string escapes, // comments, the full operator set.
;   - A preprocessor: #include (depth <= 2, per-level
;     sector buffers) and object-like #define, expanded
;     through a small expansion stack in the reader.
;   - C statements: blocks with declarations, if/else,
;     while, do/while, for (the increment is parsed twice:
;     the increment's source text is captured at the
;     header and re-parsed after the body), break,
;     continue, return, expression statements.
;   - C expressions: full precedence, assignment as an
;     expression (incl. compound assignment), short-circuit
;     && and ||, ternary ?:, prefix/postfix ++ and --,
;     casts, single-level pointers, 1-D arrays (global and
;     local), string literals as char* values.
;   - Calling convention (unified with CC 2026-12-24;
;     TOSR output is still TinyBASIC's): the argument
;     slots lie in source order at ascending addresses,
;     arg1 lowest -- the layout a CC callee reads at
;     (IX+4), (IX+6), ....  The caller still evaluates
;     arguments left to right and pushes each (the source
;     is streamed; right-to-left evaluation would need
;     argument capture), then calls the x_revargs library
;     routine to reverse the slots before the CALL.  The
;     callee builds an IY frame - saved IY at (IY+0),
;     return address at (IY+2), arg1 at (IY+4), arg2 at
;     (IY+6), ...; locals live below IY at negative
;     displacements (assigned incrementally as
;     declarations are parsed, so declarations may appear
;     at the head of any block). The return value is in
;     HL and the caller cleans the stack, as in CC.
;     Globals live in a heap right behind the loaded
;     module, based at IX; a CC callee preserves IX/IY
;     through its __enter/__leave, so the frame and heap
;     base survive a call into CC code (int/char/pointer
;     arguments only: long/float/struct values have no
;     SCC form to pass).
;
; Type codes (globals, locals, params, exprt alike):
;   0 = int, 1 = char, 2 = void, 3 = int*, 4 = char*,
;   5 = void*, 6 = struct/union value, 7 = struct/union*.
; A struct type also carries a tag index (stid) into
; the struct registry pool; the size is the registry's
; packed size (no padding).  Element size: char 1,
; struct = registry size, everything else 2.
;
; Memory map (the tool's own, in the EDAS zone; the
; binary outgrows the 10,240-byte NEWASM/SCED frame --
; see smallc-tos.md for the size accounting):
;   04000h..0757fh  this program (code + data), plus a
;                   second code chunk at 07d00h..07fffh
;                   (the struct/preprocessor routines;
;                   the file image spans the table area,
;                   whose bytes are scratch at run time)
;   07580h..07cfffh symbol tables (scratch).  SECBUF
;                   shares DIRBUF at 0d500h (one sector
;                   cache for every include level; the
;                   outer level's sector is reloaded on
;                   return from an include, and the
;                   directory sector is never live while
;                   source bytes are being served)
;   0d800h..0da13h  FORBUF / pnames / toksav / exp_seg /
;                   libaddr (roadmap 118: moved above
;                   the output image so the binary could
;                   grow by 512 bytes for the file
;                   library; below LINEBUF at 0da40h;
;                   fdef is at 0da10h in SCC and moved
;                   to 0dd98h in SCI, 2026-12-26 B21)
;   08000h..        output file image (stub at 08000h,
;                   body at 0806dh); the image is capped
;                   so it ends by 0c800h
;   0c800h..0d1ffh  BITMAP: TOSR relocation bitmap
;   0d200h          MACEXP: macro expansion stack buffer
;   0d300h          MACTAB: macro table (10 x 48)
;   0d500h          DIRBUF: TOSD directory sector
; The 0c800h+ scratch sits above the largest image and
; below the stack (STACKTOP 0e000h); SCI additionally
; caps module + heap at 0c800h so this scratch survives
; while a JIT-compiled program runs (see layout).
; (DIRBUF moved 07200h -> 0d500h in the roadmap-61 work:
; the binary outgrew the space below 07200h when the
; Scheme gate library was added; the directory sector
; now sits in the free tail of the 0c800h+ scratch.)

; ---- IOCS (X1) ----
C_CONOUT        equ     0e406h          ; IOCS 2
C_PRTMSG        equ     0e409h          ; IOCS 3
C_CRLF          equ     0e40ch          ; IOCS 4
C_GETLIN        equ     0e40fh          ; IOCS 5
C_DREAD         equ     0e42dh          ; IOCS 15
C_DWRITE        equ     0e430h          ; IOCS 16
C_RREAD         equ     0e448h          ; IOCS 24
K_CURDRV        equ     0e904h          ; shell drive (0 = FD,
                                        ; 1 = RD0, 2 = RD1)
C_MINFO         equ     0e45dh          ; IOCS 31 (spec 3.6)
C_ARGADR        equ     0e460h          ; IOCS 32 ARGADR (spec 1.6, roadmap 82)

MACEXP          equ     0d200h
MACTAB          equ     0d300h
; SCC self-build (2026-12-21): macro entries 10..15 and
; label ids 256..511 spill into the free scratch above
; fdef (0da28h..0dd47h; the stack top is 0e000h), so
; SCC gets MMAX 16 / LABMAX 512 while SCI keeps the
; classic MMAX 10 / LABMAX 128 and layout. fdef itself
; needs FMAX bytes (24 in SCC), hence the 0da28h start:
; at 0da20h fdef[16..23] aliased macro entry 10 and the
; 17th function definition read as a duplicate (E3).
MACTAB2         equ     0da28h          ; SCC macros 10..15 (6 x 48)
labtab2         equ     0db48h          ; SCC labels 256..511 (512)
DIRBUF          equ     0d500h
SECBUF          equ     0d500h          ; = DIRBUF (shared cache)
IF DEFINED SCI_BUILD
BITMAP          equ     0c800h          ; dead in SCI (bm_set
                                        ; is a no-op there)
ELSE
BITMAP          equ     0c940h          ; after the SCC overlay
                                        ; seat (see OVL2SIZE;
                                        ; moved up 64 bytes
                                        ; 2026-12-24 for the
                                        ; runtime-entry helpers.
                                        ; The largest bitmap the
                                        ; 0x32c0 file cap admits
                                        ; is under 0x5e0 bytes,
                                        ; so it still ends below
                                        ; the capstk page)
ENDIF
SIDXBUF         equ     BITMAP          ; FS1 index sector:
                                        ; borrows the bitmap page
                                        ; (dead once emit is done;
                                        ; SCC consults it only
                                        ; inside save_file)
; symbol tables live in the tool scratch area (as in
; NEWASM), not in the binary: 07600h..07dffh
forbuf          equ     0d800h          ; for-increment capture (192)
pnames          equ     0d8c0h          ; pass-1 K&R names (8 x 16)
toksav          equ     0d940h          ; pending-token save (104)
exp_seg         equ     0d9a8h          ; 24 bytes
IF DEFINED SCI_BUILD
libaddr         equ     0d9c0h          ; LIB_NROUT words (42: to 0da13h)
fdef            equ     0dd98h          ; FMAX bytes (24); above
                                        ; fret_stid (0dd80h), below
                                        ; the 0ddc0h temporaries.
                                        ; Moved from 0da10h
                                        ; 2026-12-26 (B21): the
                                        ; unified-ABI pair grew
                                        ; libaddr past it.
ELSE
libaddr         equ     0dd48h          ; SCC: 46 words above labtab2
                                        ; (0d9c0h would cross fdef;
                                        ; lowered 8 bytes
                                        ; 2026-12-26, B21, so the
                                        ; 46th word ends below
                                        ; fret_stid at 0dda8h)
fdef            equ     0da10h          ; FMAX bytes (24)
ENDIF
capstk          equ     0d000h          ; for-capture save stack (256;
                                        ; SCIOVL5 also loads here in
                                        ; SCI, so only write-before-
                                        ; read buffers share the page)
linebuf         equ     0d100h          ; 82: directive / prompt line
incname         equ     0d152h          ; 16: include / tag name
pp_name         equ     0d162h          ; 11: padded file name
pp_word         equ     0d16dh          ; 8: directive word
istk            equ     0d175h          ; 24: include reader states
loopstk         equ     0d18dh          ; 32: loop labels
blkstk          equ     0d1adh          ; 8: block lcount saves
; Transient compiler variables (static/extern work,
; 2026-12-22): write-before-read within one compile /
; layout / emit / save, so they live in the free tail
; after blkstk (0d1b5h..0d1f4h) instead of the binary.
; SCIOVL5 and the editor compose area may overwrite
; this span between compiles; nothing here may hold
; session state.  (Dead sv_need/sv_entry/sv_rec/
; sv_cur/sv_ptr/sv_left and lsw_lo/lsw_hi were deleted
; in the same pass.)
pd_val          equ     0d1b5h
pd_ptr          equ     0d1b7h
pd_buf          equ     0d1b9h          ; 7
sv_len          equ     0d1c0h
sv_addr         equ     0d1c2h
sv_load         equ     0d1c4h
ef_tr           equ     0d1c6h
ef_ck           equ     0d1c8h
ef_val          equ     0d1cah
el_tab          equ     0d1cch
el_len          equ     0d1ceh
el_cnt          equ     0d1d0h
el_ptr          equ     0d1d1h
el_wa           equ     0d1d3h
el_tgt          equ     0d1d5h
lay_cur         equ     0d1d6h
lay_id          equ     0d1d8h
lay_val         equ     0d1d9h
cap_len         equ     0d1dbh
cap_c           equ     0d1ddh
cap_dep         equ     0d1deh
cap_str         equ     0d1dfh
cap_chr         equ     0d1e0h
cap_esc         equ     0d1e1h
fsv_sp          equ     0d1e2h
fsv_len         equ     0d1e4h
pp_ptr          equ     0d1e6h
pp_len          equ     0d1e8h
new_rec         equ     0d1eah
new_size        equ     0d1ech
mac_tmp         equ     0d1eeh
mac_tmp2        equ     0d1f0h
lbs_ret         equ     0d1f2h
; typespec result block (contiguous for td_load's copy):
ts_base         equ     0d1f5h
ts_stid         equ     0d1f6h
ts_elems        equ     0d1f7h          ; typedef array elems
ts_arr          equ     0d1f9h          ; typedef array flag
ts_flag         equ     0d1fah          ; typespec qualifier state
td_cand         equ     0d1fbh          ; typedef candidate (5)
gtab            equ     07880h          ; GMAX * 24 (to 07a5fh)
ftab            equ     07a60h          ; FMAX * 32
; FMAX 24 in both builds (SCI raised 16 -> 24 in the
; static/extern work, 2026-12-22): ftab 07a60h..07d5fh,
; ltab 07d60h..07edfh, stpool 07ee0h..07fffh tile the
; table area exactly, so labtab lives in scratch in
; both builds.  SCC: LABMAX 512, labels 0..255 at
; 0d600h (the page SCI uses for VECTAB/FRAGBUF, dead
; in SCC) and 256..511 in labtab2.  SCI: LABMAX 128
; at 0dc00h, above VARSAVE (0db32h..0dbd1h) and the
; SCI interactive overlay's variable gap (0dbd2h..
; 0dbf1h, sciovl.z80); the JIT
; stubs follow at 0dd00h and fret_stid at 0dd80h, so
; the stack below 0e000h keeps ~600 bytes, the same
; margin SCC's scratch layout leaves.
ltab            equ     07d60h          ; LMAX * 24 (to 07edfh)
IF DEFINED SCI_BUILD
labtab          equ     0dc00h          ; LABMAX * 2 (to 0dcffh)
ELSE
labtab          equ     0d600h          ; labels 0..255 (to 0d7ffh)
ENDIF
stpool          equ     07ee0h          ; struct registry pool
                                        ; (288 bytes, to 07fffh)
ORIGIN          equ     08000h
STUB_LEN        equ     109
IF DEFINED SCI_BUILD
; ---- SCI interactive overlay ABI (roadmap 141) ----
; The interactive half of SCI lives in a separate TOSD
; file (SCIOVL), loaded by the SCI driver into the dead
; bitmap page at OVLBASE when an interactive session
; starts. The overlay's first bytes are a fixed entry
; table; the core calls three of its entries from pass 1
; (gated by (rng_on), which the overlay's init sets).
; The same ABI is intended for TBI (roadmap 143).
; The whole bitmap page (0c800h..0cfffh) is dead in
; SCI (bm_set is a no-op here and SIDXBUF is consulted
; only by SCC's save_file), so the interactive scratch
; lives there: the overlay image first, then the
; fragment areas below the capstk page at 0d000h.
OVLBASE         equ     0c800h          ; overlay load address
OVLSIZE         equ     00700h          ; overlay image cap
OVL_INIT        equ     OVLBASE         ; +0: JP ovl_init
OVL_REPL        equ     OVLBASE + 3     ; +3: JP ovl_repl
OVL_RNG_ITEM    equ     OVLBASE + 6     ; +6: JP rng_item
OVL_RNG_FREC    equ     OVLBASE + 9     ; +9: JP rng_frec
OVL_RNG_FREC_IF equ     OVLBASE + 12    ; +12: JP rng_frec_if
OVL_RNG_GREC    equ     OVLBASE + 15    ; +15: JP rng_grec
FRAGCODE        equ     0cf00h          ; fragment code (128)
FRAGLIT         equ     0cf80h          ; fragment literals (128)
VECTAB          equ     0d600h          ; Scheme vector table
FRAGBUF         equ     0d640h          ; fragment text / file name
RANGETAB        equ     0d740h          ; (FMAX+GMAX) x 4 = 176
                                        ; (to 0d7efh)
STUBS_RAM       equ     0dd00h          ; generated JIT stubs
                                        ; (FMAX * 5 = 120)
LINEBUF         equ     0da40h          ; /e line buffer (142)
OVL_STKTOP      equ     0da40h          ; vector-op private stack
ENDIF
DIRREC          equ     32              ; FD directory record
; (no FDMAXREC: FD capacity is MINFO's media total,
; 1280 on 2D / 2464 on 2HD - roadmap 180)
STBLK           equ     0e640h          ; status block

; ---- tokens ----
T_EOF           equ     0
T_IDENT         equ     1
T_NUM           equ     2
T_STR           equ     3
T_CHR           equ     4
T_EQ            equ     0a0h            ; ==
T_NE            equ     0a1h            ; !=
T_LE            equ     0a2h            ; <=
T_GE            equ     0a3h            ; >=
T_AND           equ     0a4h            ; &&
T_OR            equ     0a5h            ; ||
T_SHL           equ     0a6h            ; <<
T_SHR           equ     0a7h            ; >>
T_INC           equ     0a8h            ; ++
T_DEC           equ     0a9h            ; --
T_AADD          equ     0aah            ; +=
T_ASUB          equ     0abh            ; -=
T_AMUL          equ     0ach            ; *=
T_ADIV          equ     0adh            ; /=
T_AMOD          equ     0aeh            ; %=
T_AAND          equ     0afh            ; &=
T_AOR           equ     0b0h            ; |=
T_AXOR          equ     0b1h            ; ^=
T_ASHL          equ     0b2h            ; <<=
T_ASHR          equ     0b3h            ; >>=
T_ARROW         equ     0b4h            ; ->
K_INT           equ     081h
K_CHAR          equ     082h
K_VOID          equ     083h
K_IF            equ     084h
K_ELSE          equ     085h
K_WHILE         equ     086h
K_DO            equ     087h
K_FOR           equ     088h
K_BREAK         equ     089h
K_CONTINUE      equ     08ah
K_RETURN        equ     08bh
K_STRUCT        equ     08ch
K_UNION         equ     08dh
K_SIZEOF        equ     08eh
K_STATIC        equ     08fh
K_EXTERN        equ     090h
K_TYPEDEF       equ     091h
K_UNSIGNED      equ     092h
K_SIGNED        equ     093h
K_SHORT         equ     094h
K_LONG          equ     095h
K_CONST         equ     096h
K_VOLATILE      equ     097h
K_REGISTER      equ     098h
K_AUTO          equ     099h
K_RESTRICT      equ     09ah

; ---- error codes (also in the status block) ----
E_SYNTAX        equ     1
E_UNDEF         equ     2
E_DUP           equ     3
E_ARGS          equ     4
E_STR           equ     5
E_BIG           equ     6
E_FILE          equ     7
E_NOMAIN        equ     8
E_LOOP          equ     9               ; break/continue outside loop
E_TYPE          equ     10
E_PP            equ     11              ; preprocessor

; ---- table limits ----
GMAX            equ     20              ; globals
FMAX            equ     24              ; functions
IF DEFINED SCI_BUILD
LABMAX          equ     128             ; labels
ELSE
LABMAX          equ     512             ; labels (SCC only)
ENDIF
LMAX            equ     16              ; locals + params
IF DEFINED SCI_BUILD
MMAX            equ     10              ; macros
ELSE
MMAX            equ     16              ; macros (SCC only)
ENDIF
INCMAX          equ     2               ; include nesting

        org     04000h

; ---------------------------------------------------------------
; Entry: the drivers' start code. The shell's G command
; lands here (04000h) and jumps to the driver.
; ---------------------------------------------------------------
        jp      driver_start
core_start:
; err: A = error code. Prints "ERR LINE n En", records the
; status block, and returns to the shell.
err:
        ld      (err_code), a
        ld      hl, STBLK + 3
        ld      (hl), a
        inc     hl
        ld      de, (curline)
        call    st_de_hl
        ld      hl, msg_err
        call    C_PRTMSG
        ld      hl, (curline)
        call    print_dec
        ld      a, ' '
        call    C_CONOUT
        ld      a, 'E'
        call    C_CONOUT
        ld      a, (err_code)
        ld      l, a
        ld      h, 0
        call    print_dec
        call    C_CRLF
        ld      sp, (saved_sp)
        ret

; print_dec: print HL as unsigned decimal.
print_dec:
        ld      (pd_val), hl
        ld      hl, pd_buf + 6
        ld      (pd_ptr), hl
        xor     a
        ld      (hl), a                 ; NUL terminator
pd_lp:
        ld      hl, (pd_val)
        call    pd_div                  ; HL = HL/10, A = rem
        ld      (pd_val), hl
        add     a, '0'
        ld      hl, (pd_ptr)
        dec     hl
        ld      (pd_ptr), hl
        ld      (hl), a
        ld      hl, (pd_val)
        ld      a, h
        or      l
        jr      nz, pd_lp
        ld      hl, (pd_ptr)
        jp      C_PRTMSG
; pd_div: HL = HL / 10 (unsigned), A = remainder.
; Clobbers BC, DE.
pd_div:
        ld      bc, 10
        ld      de, 0                   ; remainder in DE
        ld      a, 16
pdv_lp:
        add     hl, hl                  ; dividend bit -> carry
        ex      de, hl
        adc     hl, hl                  ; remainder = rem*2 + carry
        ex      de, hl
        push    hl
        ld      h, d
        ld      l, e
        or      a
        sbc     hl, bc
        jr      c, pdv_skip
        ld      d, h
        ld      e, l                    ; remainder -= 10
        pop     hl
        inc     hl                      ; quotient bit = 1
        push    hl
pdv_skip:
        pop     hl
        dec     a
        jr      nz, pdv_lp
        ld      a, e                    ; remainder (< 10)
        ret

; ---------------------------------------------------------------
; TOSD file layer (FD, drive 0) - same contracts as NEWASM.
; Directory: record 32; entries of 16 bytes from offset 16:
; name (10, space padded), start record (+10), size (+12),
; load address (+14); next free record at +6.
; ---------------------------------------------------------------

; name_copy: copy the GETLIN input at HL into the 11-byte
; name field at DE: case preserved (case-preserving
; file names; find_entry resolves exact-then-folded),
; truncate to 10 chars, pad with spaces, NUL after
; char 10.
name_copy:
        ld      b, 10
nc_lp:
        ld      a, (hl)
        cp      021h                    ; NUL..space end the token
        jr      c, nc_pad               ; (spec 3.4: TAB too)
        ld      (de), a
        inc     de
        inc     hl
        djnz    nc_lp
        jr      nc_dn
nc_pad:
        ld      a, ' '
nc_pl:
        ld      (de), a
        inc     de
        djnz    nc_pl
nc_dn:
        xor     a
        ld      (de), a
        ret

; ---------------------------------------------------------------
; FS1 directory layer (spec 3.6/3.7): dir_load_n loads
; directory block (dirblk); dir_begin queries MINFO
; (the descriptor is the authority - record 32 is never
; trusted directly) and loads block 0. find_entry pages
; through all directory blocks. fs_mode bit 0 = FS1
; flag; the writing consumer (TBC's save_file) refines
; it with the index check before writing.
; ---------------------------------------------------------------

; blk_read: de = record/block, hl = buffer. The file
; layer follows the shell's current drive (K_CURDRV):
; the TOS use case copies SCI/SCC and their overlays to
; RD0, moves the current drive there, and edits/runs on
; RD0 with the language disk already swapped out, so an
; FD-pinned layer made that loop fail with E7 (found by
; the TOS scaled-down verification, 2026-12-22).
blk_read:
        ld      a, (K_CURDRV)
        or      a
        jp      z, C_DREAD
        jp      C_RREAD

; ent_start: hl = directory entry -> de = start record/
; block, hl = entry + 11 (the size field follows).
ent_start:
        ld      de, 10
        add     hl, de
        jp      ld_de_hl

; dir_load_n: read directory block (dirblk) into DIRBUF.
; The directory starts at record 32 on FD, block 0 on
; RAMDISK.
dir_load_n:
        ld      a, (dirblk)
        ld      e, a
        ld      d, 0
        ld      a, (K_CURDRV)
        or      a
        jr      nz, dln_rd
        ld      hl, DIRREC
        add     hl, de
        ex      de, hl
dln_rd:
        ld      hl, DIRBUF
        jr      blk_read

; dir_begin: MINFO + block 0 -> fs_* state. carry = the
; medium is not a valid TOSD disk.
dir_begin:
        ld      a, (K_CURDRV)           ; MINFO: a = drive
        ld      hl, DIRBUF
        call    C_MINFO
        ret     c
        ld      a, (DIRBUF + 5)
        ld      (fs_nblk), a
        ld      a, (DIRBUF + 14)
        and     1
        ld      (fs_mode), a
        xor     a
        ld      (dirblk), a
        jr      dir_load_n

; find_entry: (find_name) -> 10-byte name. Returns HL =
; entry pointer in DIRBUF (its block stays loaded) and
; carry clear, or carry set. Pages all directory blocks
; (fs_nblk, set by dir_begin; 1 = block 0 only until
; dir_begin has run).
find_entry:
        xor     a
        ld      (fe_fold), a            ; pass 0: exact
fe_pass:
        xor     a
        ld      (dirblk), a
        call    dir_load_n
        ret     c
fe_blk:
        ; block 0 carries the 16-byte header (15 entries);
        ; later blocks hold 16 entries from offset 0 (the
        ; fs_core fe_ptrs rule). Roadmap 106: this loop
        ; used the block-0 shape for every block, so the
        ; 16th, 32nd, ... file was never found.
        ld      a, (dirblk)
        or      a
        jr      nz, fe_p2
        ld      hl, DIRBUF + 16
        ld      b, 15
        jr      fe_lp
fe_p2:
        ld      hl, DIRBUF
        ld      b, 16
fe_lp:
        ld      a, (hl)
        or      a
        jr      z, fe_nx                ; skip empty entries
        push    hl
        push    bc
        ld      de, (find_name)
        ld      b, 10
fe_cmp:
        ld      a, (de)
        cp      (hl)
        jr      z, fe_eq
        ld      a, (fe_fold)
        or      a
        jr      z, fe_dif                ; exact pass
        ld      a, (de)
        xor     (hl)
        cp      32
        jr      nz, fe_dif
        ld      a, (de)                 ; xor was 32: a
        and     0dfh                    ; letter either case
        cp      'A'                     ; means (hl) is the
        jr      c, fe_dif               ; opposite case
        cp      'Z' + 1
        jr      nc, fe_dif
fe_eq:
        inc     hl
        inc     de
        djnz    fe_cmp
        pop     bc
        pop     hl
        or      a
        ret
fe_dif:
        pop     bc
        pop     hl
fe_nx:
        ld      de, 16
        add     hl, de
        djnz    fe_lp
        ld      a, (dirblk)
        inc     a
        ld      (dirblk), a
        ld      hl, fs_nblk
        cp      (hl)
        jr      nc, fe_nf
        call    dir_load_n
        ret     c
        jr      fe_blk
fe_nf:
        ld      a, (fe_fold)
        or      a
        jr      nz, fe_fail
        inc     a                       ; folded pass: legacy
        ld      (fe_fold), a            ; upper-case volumes
        jr      fe_pass                 ; stay reachable
fe_fail:
        scf
        ret
fe_fold: db     0


; ---------------------------------------------------------------
; Streaming source reader with #include levels and macro
; expansion. The current level's state is the contiguous
; 12-byte block src_state:
;   src_rec(2) src_size(2) src_left(2) src_recno(2)
;   src_off(1) src_pad(1) curline(2)
; Suspended levels live in istk (INCMAX blocks of 12).
; Each level reads through its own sector buffer page
; (SECBUF + level * 256).
;
; Macro expansion: exp_seg holds EXPMAX segments of
; (start, ptr, end) word triples, offsets into MACEXP;
; (exp_sp) is the next free MACEXP offset. rd_raw serves
; expansion bytes before file bytes; a segment is popped
; when its ptr reaches its end.
; ---------------------------------------------------------------
EXPMAX          equ     4

; ---- struct/preprocessor overlay (sccovl.z80) ----
; Loaded at OVL2BASE by the driver; see sccovl.z80.
; The seat moved 0b600h -> 0b540h in the static/extern
; work and -> 0b2c0h in the typedef work: the linkage
; and typedef code outgrew both the base binary and
; the overlay, so the overlay gains 832 bytes at the
; cost of the module+heap cap (0x3600 -> 0x32c0,
; set by the drivers).  The CC calling-convention work
; (2026-12-24) grew the overlay again (the runtime
; entry now emits prologue/epilogue helpers into every
; program, compensating the argument-reversal code so
; SCCSELF still fits the generated-file cap): SCC's
; seat grows 64 bytes into the bitmap page (BITMAP
; moved to 0c940h; the SCC cap is unchanged), and
; SCI's seat drops 64 bytes to 0b280h (its module+heap
; cap becomes 0x3280; SCI's seat still ends at 0c800h,
; its interactive overlay seat).
IF DEFINED SCI_BUILD
OVL2BASE        equ     0b280h
OVL2SIZE        equ     01580h          ; to 0c800h
ELSE
OVL2BASE        equ     0b2c0h
OVL2SIZE        equ     01680h          ; to 0c940h
ENDIF
st_reset        equ     OVL2BASE + 4
parse_typespec  equ     OVL2BASE + 7
st_find_member  equ     OVL2BASE + 10
st_size_of      equ     OVL2BASE + 13
pp_ifdef        equ     OVL2BASE + 16
pp_ifndef       equ     OVL2BASE + 19
pp_else         equ     OVL2BASE + 22
pp_endif        equ     OVL2BASE + 25
pp_undef_dir    equ     OVL2BASE + 28
pp_predef_find  equ     OVL2BASE + 31
mac_expand_fn   equ     OVL2BASE + 34
pu_sizeof       equ     OVL2BASE + 37
ppf_dot         equ     OVL2BASE + 40
ppf_arrow       equ     OVL2BASE + 43
pa_struct       equ     OVL2BASE + 46
emit_scale_hl   equ     OVL2BASE + 49
lx_skip         equ     OVL2BASE + 52
ppl_fndef       equ     OVL2BASE + 55
pp_parse_name   equ     OVL2BASE + 58
pp_line         equ     OVL2BASE + 61
layout          equ     OVL2BASE + 64
emit_library    equ     OVL2BASE + 67
p2_item         equ     OVL2BASE + 70
parse_local_decl equ    OVL2BASE + 73
emit_rtentry    equ     OVL2BASE + 76
emit_finish     equ     OVL2BASE + 79   ; SCC only
kw_entry        equ     OVL2BASE + 82   ; jp kwtab (data)
; +85/+88/+94 entries jump back to td_is_type /
; td_is_cast / td_is_name in the base (moved there in
; the typedef work to balance the overlay seat).
td_decl         equ     OVL2BASE + 91
st_skip_entry   equ     OVL2BASE + 97
st_skip_name    equ     OVL2BASE + 100
st_find_tag     equ     OVL2BASE + 103
st_tag_fixed    equ     OVL2BASE + 106

src_rewind:
        ld      hl, (main_rec)
        ld      (src_rec), hl
        ld      hl, (main_size)
        ld      (src_size), hl
        xor     a
        ld      (inc_depth), a
        ld      (exp_depth), a
        ld      (mcount), a
        ld      h, a
        ld      l, a
        ld      (exp_sp), hl
        ld      hl, SECBUF
        ld      (cur_secbuf), hl
        ld      h, a
        ld      l, a
        ld      (src_recno), hl
        ld      hl, (src_size)
        ld      (src_left), hl
        ld      a, 255
        ld      (src_off), a            ; force a load on 1st read
        xor     a
        ld      (pb_valid), a
        ld      hl, 1
        ld      (curline), hl
        ld      a, 1
        ld      (lx_bol), a             ; start of file = line start
        xor     a
        ld      (pp_depth), a           ; conditional state
        ld      (pp_umask), a
        ld      (paren_pend), a         ; scratch cells:
        ld      (lv_valid), a           ; never assume zero
                                        ; (2026-12-24)
        ld      a, 1
        ld      (pp_act), a
        ret

; rd_raw: next raw byte in A (01ah at EOF). Counts lines.
; The pushback is a stack of (byte, exp_depth) pairs:
; a macro name's terminating byte is pushed back at the
; outer depth, then the expansion's own last token pushes
; back its terminator at the inner depth; both must
; survive (a single slot lost the outer byte, e.g. the
; '}' after a macro expanding to "return;").
rd_raw:
        ld      a, (pb_valid)
        or      a
        jr      z, rr_npb
        dec     a
        add     a, a
        ld      e, a
        ld      d, 0
        ld      hl, pb_ch
        add     hl, de
        inc     hl                      ; &top depth
        ld      a, (exp_depth)
        cp      (hl)
        jr      nz, rr_npb
        dec     hl
        ld      a, (hl)
        push    af
        ld      a, (pb_valid)
        dec     a
        ld      (pb_valid), a
        pop     af
        ret
rr_npb:
        ld      a, (exp_depth)
        or      a
        jr      z, rr_file
        ; serve one byte from the top expansion segment
        call    exp_top                 ; HL = &seg (start,ptr,end)
        ld      (seg_tmp), hl
        ld      de, 2
        add     hl, de                  ; &ptr
        call    ld_de_hl
        ld      hl, MACEXP
        add     hl, de
        ld      a, (hl)                 ; the byte
        ld      (exp_byte), a
        inc     de
        ld      (exp_newptr), de        ; DE = ptr + 1
        ld      hl, (seg_tmp)
        inc     hl
        inc     hl                      ; &ptr
        call    st_de_hl
        inc     hl                      ; &end
        call    ld_de_hl
        ld      hl, (exp_newptr)
        or      a
        sbc     hl, de
        jr      nz, rr_exp_ret
        call    exp_pop                 ; segment exhausted
rr_exp_ret:
        ld      a, (exp_byte)
        ret
rr_file:
rr_fresh:
        ld      hl, (src_left)
        ld      a, h
        or      l
        jr      z, rr_eofpop
        ld      a, (src_off)
        inc     a
        ld      (src_off), a
        jr      nz, rr_have
        ; load the next record into this level's buffer
        push    hl
        ld      hl, (src_rec)
        ld      de, (src_recno)
        add     hl, de
        ex      de, hl
        ld      hl, (cur_secbuf)
        call    blk_read
        ld      hl, (src_recno)
        inc     hl
        ld      (src_recno), hl
        pop     hl
        xor     a
        ld      (src_off), a
rr_have:
        dec     hl
        ld      (src_left), hl
        ld      a, (src_off)
        ld      l, a
        ld      h, 0
        ld      de, (cur_secbuf)
        add     hl, de
        ld      a, (hl)
        cp      00ah
        ret     nz
        push    hl
        ld      hl, (curline)
        inc     hl
        ld      (curline), hl
        pop     hl
        ret
rr_eofpop:
        ld      a, (inc_depth)
        or      a
        jr      z, rr_eof
        call    inc_pop
        jp      rd_raw                  ; retry at the outer level
rr_eof:
        ld      a, 01ah
        ret

; rd_unget: push back the byte in A, tagged with the
; current expansion depth (stack of 6; see rd_raw).
; Preserves BC, DE, HL.
rd_unget:
        push    hl
        push    de
        push    bc
        ld      c, a
        ld      a, (pb_valid)
        cp      6
        jr      c, ru_push
        dec     a                       ; full: reuse top slot
        jr      ru_idx
ru_push:
        inc     a
        ld      (pb_valid), a
        dec     a
ru_idx:
        add     a, a
        ld      e, a
        ld      d, 0
        ld      hl, pb_ch
        add     hl, de
        ld      (hl), c
        inc     hl
        ld      a, (exp_depth)
        ld      (hl), a
        pop     bc
        pop     de
        pop     hl
        ret

; exp_top: HL = &exp_seg[top] (6 bytes per segment).
exp_top:
        ld      a, (exp_depth)
        dec     a
        add     a, a
        ld      e, a
        add     a, a
        add     a, e                    ; *6
        ld      e, a
        ld      d, 0
        ld      hl, exp_seg
        add     hl, de
        ret

; exp_pop: drop the top segment; its buffer space is freed
; (exp_sp returns to the segment start).
exp_pop:
        call    exp_top
        call    ld_de_hl
        ld      (exp_sp), de
        ld      a, (exp_depth)
        dec     a
        ld      (exp_depth), a
        ret

; exp_push: push a segment whose text is (pp_ptr) of
; length (pp_len) (both set by the caller). Copies the
; text into MACEXP at (exp_sp).
exp_push:
        ld      a, (exp_depth)
        cp      EXPMAX
        jr      nc, xp_big
        ld      hl, (pp_len)
        ld      de, (exp_sp)
        add     hl, de
        ld      a, h
        or      a
        jr      nz, xp_big              ; > 256 bytes total
        ; copy the text
        ld      hl, (pp_ptr)
        ld      de, MACEXP
        ld      bc, (exp_sp)
        ex      de, hl
        add     hl, bc
        ex      de, hl                  ; DE = MACEXP + exp_sp
        ld      bc, (pp_len)
        ld      a, b
        or      c
        jr      z, xp_rec               ; empty: record only
        ldir
xp_rec:
        ; record (start, start, end) in exp_seg[depth]
        call    exp_slot                ; HL = &exp_seg[depth]
        ld      de, (exp_sp)
        call    st_de_hl
        inc     hl
        call    st_de_hl
        inc     hl                      ; &end
        push    hl
        ld      hl, (exp_sp)
        ld      de, (pp_len)
        add     hl, de
        ex      de, hl                  ; DE = end
        pop     hl                      ; &end
        call    st_de_hl
        ld      (exp_sp), de            ; exp_sp = end
        ld      a, (exp_depth)
        inc     a
        ld      (exp_depth), a
        ret

; exp_slot: HL = &exp_seg[(exp_depth)] (the next free slot).
exp_slot:
        ld      a, (exp_depth)
        add     a, a
        ld      e, a
        add     a, a
        add     a, e                    ; *6
        ld      e, a
        ld      d, 0
        ld      hl, exp_seg
        add     hl, de
        ret
xp_big:
        ld      a, E_BIG
        jp      err

; ---------------------------------------------------------------
; ovl2_ensure: make sure the struct/preprocessor
; overlay (sccovl.z80) is resident at OVL2BASE, loading
; it from the current drive (FD fallback in ov2_load)
; when the magic is absent
; (first compile, or after SCMCORE/CFIO pool loading
; destroyed it).  The registry pool lives in the table
; area, so a reload loses no registered tags.  Called
; at pass1 entry, at JIT entry, and at fragment entry;
; never while the source reader is mid-stream (the
; load clobbers DIRBUF/SECBUF).
; ---------------------------------------------------------------
ovl2_ensure:
        ld      hl, name_ovl2
        ld      (find_name), hl
        ld      hl, OVL2BASE
        ld      (ov2_dest), hl
        ld      hl, OVL2SIZE
        ld      (ov2_cap), hl
        ld      hl, OVL2BASE
        ld      de, ov2_magic
        ld      b, 4
ov2_mlp:
        ld      a, (de)
        cp      (hl)
        jr      nz, ov2_load
        inc     hl
        inc     de
        djnz    ov2_mlp
        ret
ov2_magic:
IF DEFINED SCI_BUILD
        db      "SCIW"
ELSE
        db      "SCCW"
ENDIF
ov2_load:
        ; load the file named by (find_name) to
        ; (ov2_dest), at most (ov2_cap) bytes, from the
        ; current drive with an FD fallback (the
        ; language disk may still be in the drive while
        ; the work area is the RAMDISK, and vice versa).
        ; The SCC driver reuses this for the .SCCOBJ
        ; writer overlay at 0d600h. cur_drv is restored
        ; on every exit.
        ld      a, (K_CURDRV)
        ld      (ov2_drv), a
        call    dir_begin
        jr      c, ov2_fb
        call    find_entry
        jr      nc, ov2_found
ov2_fb:
        ld      a, (ov2_drv)
        or      a
        jp      z, ov2_err              ; FD already tried
        xor     a
        ld      (K_CURDRV), a           ; FD fallback
        call    dir_begin
        jp      c, ov2_err
        call    find_entry
        jp      c, ov2_err
ov2_found:
        call    ent_start
        ld      (ov2_rec), de
        inc     hl
        call    ld_de_hl
        ld      (ov2_size), de
        ld      hl, (ov2_dest)
        ld      (ov2_ptr), hl
        ld      hl, (ov2_size)
        ld      de, (ov2_cap)
        inc     de
        or      a
        sbc     hl, de
        jr      nc, ov2_err             ; image too big
ov2_lp:
        ld      hl, (ov2_size)
        ld      a, h
        or      l
        jr      z, ov2_done
        ld      de, 256
        or      a
        sbc     hl, de
        jr      c, ov2_tail
        ld      (ov2_size), hl
        ld      de, (ov2_rec)
        ld      hl, (ov2_ptr)
        call    blk_read
        jr      c, ov2_err
        ld      hl, (ov2_rec)
        inc     hl
        ld      (ov2_rec), hl
        ld      hl, (ov2_ptr)
        ld      de, 256
        add     hl, de
        ld      (ov2_ptr), hl
        jr      ov2_lp
ov2_tail:
        ld      de, (ov2_rec)
        ld      hl, DIRBUF
        call    blk_read
        jr      c, ov2_err
        ld      hl, DIRBUF
        ld      de, (ov2_ptr)
        ld      bc, (ov2_size)
        ldir
ov2_done:
        ld      a, (ov2_drv)
        ld      (K_CURDRV), a           ; current drive back
        ret
ov2_err:
        ld      a, (ov2_drv)
        ld      (K_CURDRV), a
        ld      a, E_FILE
        jp      err
ov2_drv: db     0
IF DEFINED SCI_BUILD
name_ovl2: db   ".SCIOVL6  "
ELSE
name_ovl2: db   ".SCCOVL   "
ENDIF

; inc_save: push the current reader state onto istk at
; slot (inc_depth); the caller then sets the new level.
inc_save:
        ld      a, (inc_depth)
        add     a, a
        add     a, a
        ld      e, a
        add     a, a
        add     a, e                    ; *12
        ld      e, a
        ld      d, 0
        ld      hl, istk
        add     hl, de
        ex      de, hl
        ld      hl, src_state
        ld      bc, 12
        ldir
        ret

; inc_pop: restore the level below; (inc_depth) decreases.
inc_pop:
        ld      a, (inc_depth)
        dec     a
        ld      (inc_depth), a
        add     a, a
        add     a, a
        ld      e, a
        add     a, a
        add     a, e                    ; *12
        ld      e, a
        ld      d, 0
        ld      hl, istk
        add     hl, de
        ld      de, src_state
        ld      bc, 12
        ldir
        xor     a
        ld      (pb_valid), a
        ; SECBUF is one shared cache: the inner level
        ; overwrote the outer sector, so reload the
        ; sector holding the next outer byte
        ; (pos = src_size - src_left).  At a sector
        ; boundary just arm the lazy load in rd_raw.
        ld      hl, (src_left)
        ld      a, h
        or      l
        ret     z                       ; outer EOF: no reload
        ld      hl, (src_size)
        ld      de, (src_left)
        or      a
        sbc     hl, de                  ; HL = pos
        ld      a, l
        or      a
        jr      z, ip_bnd
        dec     a
        ld      (src_off), a            ; last served = pos%256-1
        ld      a, h
        inc     a
        ld      l, a
        ld      h, 0
        ld      (src_recno), hl         ; next record to load
        dec     hl
        ld      de, (src_rec)
        add     hl, de
        ex      de, hl                  ; DE = sector record
        ld      hl, SECBUF
        jp      blk_read
ip_bnd:
        ld      l, h
        ld      h, 0
        ld      (src_recno), hl
        ld      a, 255
        ld      (src_off), a
        ret

; do_include: (incname) holds the file name text. Finds
; the file, pushes the current level, opens the new one.
do_include:
        ld      a, (inc_depth)
        cp      INCMAX
        jr      nc, di_pp
        ld      hl, incname
        ld      de, pp_name
        call    name_copy
        call    dir_begin
        jr      c, di_file
        ld      hl, pp_name
        ld      (find_name), hl
        call    find_entry
        jr      c, di_file
        call    ent_start
        ld      (new_rec), de
        inc     hl
        call    ld_de_hl
        ld      (new_size), de
        call    inc_save
        ld      hl, (new_rec)
        ld      (src_rec), hl
        ld      hl, (new_size)
        ld      (src_size), hl
        ld      (src_left), hl
        ld      hl, 0
        ld      (src_recno), hl
        ld      a, 255
        ld      (src_off), a
        ld      hl, 1
        ld      (curline), hl
        ld      a, (inc_depth)
        inc     a
        ld      (inc_depth), a
        xor     a
        ld      (pb_valid), a
        ld      (paren_pend), a
        ld      (lv_valid), a
        ret
di_pp:
        ld      a, E_PP
        jp      err
di_file:
        ld      a, E_FILE
        jp      err

; reg_macro: register namebuf with replacement text at
; (pp_ptr), length (pp_len). Redefinition replaces.
reg_macro:
        call    mac_find
        jr      nc, rm_have             ; HL = entry
        ld      a, (mcount)
        cp      MMAX
        jp      nc, xp_big
        call    mac_ptr                 ; HL = entry
        push    hl
        call    copy_name               ; name (16 bytes) -> entry
        pop     hl
        ld      a, (mcount)
        inc     a
        ld      (mcount), a
rm_have:
        ld      de, 16
        add     hl, de                  ; &repl
        push    hl                      ; repl base
        ex      de, hl
        ld      hl, (pp_ptr)
        ld      bc, (pp_len)
        ld      a, b
        or      c
        jr      z, rm_z
        ldir
rm_z:
        xor     a
        ld      (de), a                 ; NUL-terminate
        pop     hl
        ld      de, 31
        add     hl, de
        ld      a, (mac_flag)
        ld      (hl), a                 ; kind / nparams + 1
        ret

; mac_find: namebuf in mactab -> HL = entry, carry clear;
; carry set if absent.
mac_find:
        xor     a
        ld      (mac_idx), a
        ld      a, (mcount)
        or      a
        jr      z, mf_nf
        ld      b, a
mf_lp:
        ld      a, (mac_idx)
        call    mac_ptr                 ; HL = entry
        push    hl
        push    bc
        call    name_eq
        jr      z, mf_yes
        pop     bc
        pop     hl
        ld      a, (mac_idx)
        inc     a
        ld      (mac_idx), a
        djnz    mf_lp
mf_nf:
        scf
        ret
mf_yes:
        pop     bc
        pop     hl
        or      a
        ret

; mac_ptr: A = macro index -> HL = entry (48 bytes).
; SCC entries 10..15 live in MACTAB2 (see MACTAB2).
mac_ptr:
IF DEFINED SCI_BUILD
        ld      de, MACTAB
ELSE
        cp      10
        ld      de, MACTAB
        jr      c, mp_base
        sub     10
        ld      de, MACTAB2
mp_base:
ENDIF
        ld      l, a
        ld      h, 0
        add     hl, hl
        add     hl, hl
        add     hl, hl
        add     hl, hl                  ; *16
        ld      c, l
        ld      b, h
        add     hl, hl                  ; *32
        add     hl, bc                  ; *48
        add     hl, de
        ret

; ---------------------------------------------------------------
; Lexer. lex reads the next token into (tok); numbers set
; (tokval), identifiers set namebuf (case preserved),
; strings set strbuf and (tokslen), char literals set
; (tokval). The parser's current token is whatever lex
; produced last. Clobbers all registers.
; ---------------------------------------------------------------
lex:
        ld      a, (pp_act)
        or      a
        jr      nz, lx_ws
        jp      lx_skip                 ; inactive group skip
lx_ws:
        call    rd_raw
        cp      01ah
        jr      z, lx_eof
        cp      ' '
        jr      z, lx_ws
        cp      009h
        jr      z, lx_ws
        cp      00dh
        jr      z, lx_ws
        cp      00ah
        jr      z, lx_nl
        cp      '#'
        jr      z, lx_pp
        cp      '/'
        jr      z, lx_slash
        jr      lx_tok
lx_nl:
        ld      a, 1
        ld      (lx_bol), a
        jr      lx_ws
lx_pp:
        ld      a, (lx_bol)
        or      a
        jp      z, lx_synerr            ; '#' not at line start
        call    pp_line
        jr      lex
lx_slash:
        call    rd_raw                  ; maybe a comment
        cp      '*'
        jr      z, lx_comment
        cp      '/'
        jr      z, lx_lcomment
        call    rd_unget
        ld      a, '/'
        jr      lx_div
lx_comment:
        call    rd_raw
        cp      01ah
        jp      z, lx_synerr
        cp      '*'
        jr      nz, lx_comment
        call    rd_raw
        cp      '/'
        jr      z, lx_ws
        call    rd_unget
        jr      lx_comment
lx_lcomment:
        call    rd_raw
        cp      00ah
        jr      z, lx_nl                ; newline ends it (sets bol)
        cp      01ah
        jr      z, lx_eof
        jr      lx_lcomment
lx_eof:
        ld      a, (pp_depth)
        or      a
        jr      z, lx_eof2
        ld      a, E_PP                 ; unterminated #ifdef
        jp      err
lx_eof2:
        xor     a                       ; T_EOF = 0
        ld      (tok), a
        ret
lx_div:
        ; '/' as an operator: '/=' or plain '/'
        xor     a
        ld      (lx_bol), a
        call    rd_raw
        cp      '='
        jr      z, lx_adiv
        call    rd_unget
        ld      a, '/'
        jp      lx_single
lx_adiv:
        ld      a, T_ADIV
        jp      lx_single
lx_tok:
        ; any token character clears the line-start flag
        push    af
        xor     a
        ld      (lx_bol), a
        pop     af
IF DEFINED SCI_BUILD
        ; roadmap 141: record the file offset of this
        ; token's first byte for the source range table.
        ; The byte was just served by rd_raw, so its
        ; offset is src_size - src_left - 1 on both the
        ; file path and the pushback path (pushback does
        ; not re-count). Expansion bytes leave src_left
        ; unrelated; pass 1 marks such items invalid.
        push    hl
        push    de
        ld      hl, (src_size)
        ld      de, (src_left)
        or      a
        sbc     hl, de
        dec     hl
        ld      (tok_start), hl
        pop     de
        pop     hl
ENDIF
        ; letter or '_' -> identifier / keyword
        cp      '_'
        jp      z, lx_ident
        cp      'A'
        jr      c, lx_numchk
        cp      'Z' + 1
        jp      c, lx_ident
        cp      'a'
        jr      c, lx_numchk
        cp      'z' + 1
        jp      c, lx_ident
lx_numchk:
        cp      '0'
        jr      c, lx_strchk
        cp      '9' + 1
        jp      c, lx_number
lx_strchk:
        cp      '"'
        jp      z, lx_string
        cp      027h                    ; '\''
        jp      z, lx_charlit
        ; operators and punctuation
        cp      '='
        jr      z, lx_eq
        cp      '!'
        jr      z, lx_ne
        cp      '<'
        jp      z, lx_lt
        cp      '>'
        jp      z, lx_gt
        cp      '&'
        jr      z, lx_amp
        cp      '|'
        jp      z, lx_bar
        cp      '+'
        jp      z, lx_plus
        cp      '-'
        jp      z, lx_minus
        cp      '*'
        jp      z, lx_star
        cp      '%'
        jp      z, lx_pct
        cp      '^'
        jp      z, lx_caret
        cp      '~'
        jr      z, lx_single
        cp      '('
        jr      z, lx_single
        cp      ')'
        jr      z, lx_single
        cp      ','
        jr      z, lx_single
        cp      ';'
        jr      z, lx_single
        cp      '{'
        jr      z, lx_single
        cp      '}'
        jr      z, lx_single
        cp      '['
        jr      z, lx_single
        cp      ']'
        jr      z, lx_single
        cp      '?'
        jr      z, lx_single
        cp      ':'
        jr      z, lx_single
        cp      '.'
        jr      z, lx_single
lx_synerr:
        ld      a, E_SYNTAX
        jp      err
lx_single:
        ld      (tok), a
        ret

; two/three-char operators. lx_op2 tests the next char
; against (lx_want): match -> (lx_two), else unget and
; (lx_one).
lx_eq:
        ld      a, '='
        ld      (lx_want), a
        ld      a, T_EQ
        ld      (lx_two), a
        ld      a, '='
        ld      (lx_one), a
        jp      lx_op2
lx_ne:
        ld      a, '='
        ld      (lx_want), a
        ld      a, T_NE
        ld      (lx_two), a
        ld      a, '!'
        ld      (lx_one), a
        jp      lx_op2
lx_amp:
        call    rd_raw
        cp      '&'
        jr      z, lx_and2
        cp      '='
        jr      z, lx_aand
        call    rd_unget
        ld      a, '&'
        jr      lx_single
lx_and2:
        ld      a, T_AND
        jr      lx_single
lx_aand:
        ld      a, T_AAND
        jr      lx_single
lx_bar:
        call    rd_raw
        cp      '|'
        jr      z, lx_or2
        cp      '='
        jr      z, lx_aor
        call    rd_unget
        ld      a, '|'
        jr      lx_single
lx_or2:
        ld      a, T_OR
        jr      lx_single
lx_aor:
        ld      a, T_AOR
        jr      lx_single
lx_plus:
        call    rd_raw
        cp      '+'
        jr      z, lx_inc
        cp      '='
        jr      z, lx_aadd
        call    rd_unget
        ld      a, '+'
        jr      lx_single
lx_inc:
        ld      a, T_INC
        jr      lx_single
lx_aadd:
        ld      a, T_AADD
        jr      lx_single
lx_minus:
        call    rd_raw
        cp      '-'
        jr      z, lx_mdec
        cp      '='
        jr      z, lx_asub
        cp      '>'
        jr      z, lx_arrow
        call    rd_unget
        ld      a, '-'
        jp      lx_single
lx_arrow:
        ld      a, T_ARROW
        jp      lx_single
lx_mdec:
        ld      a, T_DEC
        jp      lx_single
lx_asub:
        ld      a, T_ASUB
        jp      lx_single
lx_star:
        ld      a, '='
        ld      (lx_want), a
        ld      a, T_AMUL
        ld      (lx_two), a
        ld      a, '*'
        ld      (lx_one), a
        jr      lx_op2
lx_pct:
        ld      a, '='
        ld      (lx_want), a
        ld      a, T_AMOD
        ld      (lx_two), a
        ld      a, '%'
        ld      (lx_one), a
        jr      lx_op2
lx_caret:
        ld      a, '='
        ld      (lx_want), a
        ld      a, T_AXOR
        ld      (lx_two), a
        ld      a, '^'
        ld      (lx_one), a
        jr      lx_op2
lx_lt:
        call    rd_raw
        cp      '<'
        jr      z, lx_shl
        cp      '='
        jr      z, lx_le
        call    rd_unget
        ld      a, '<'
        jp      lx_single
lx_shl:
        call    rd_raw
        cp      '='
        jr      z, lx_ashl
        call    rd_unget
        ld      a, T_SHL
        jp      lx_single
lx_ashl:
        ld      a, T_ASHL
        jp      lx_single
lx_le:
        ld      a, T_LE
        jp      lx_single
lx_gt:
        call    rd_raw
        cp      '>'
        jr      z, lx_shr
        cp      '='
        jr      z, lx_ge
        call    rd_unget
        ld      a, '>'
        jp      lx_single
lx_shr:
        call    rd_raw
        cp      '='
        jr      z, lx_ashr
        call    rd_unget
        ld      a, T_SHR
        jp      lx_single
lx_ashr:
        ld      a, T_ASHR
        jp      lx_single
lx_ge:
        ld      a, T_GE
        jp      lx_single
lx_op2:
        call    rd_raw
        ld      hl, lx_want
        cp      (hl)
        jr      z, lx_two_t
        call    rd_unget
        ld      a, (lx_one)
        jp      lx_single
lx_two_t:
        ld      a, (lx_two)
        jp      lx_single

; identifier: first char in A. Collect into namebuf,
; case preserved, at most 15 chars (extras consumed).
; Then: keyword lookup, macro expansion, else T_IDENT.
lx_ident:
        ; zero all 16 bytes of namebuf first: name_eq
        ; compares the full field, so a tail left by a
        ; longer earlier identifier must not survive
        push    af
        ld      hl, namebuf
        ld      b, 16
lx_id_z:
        ld      (hl), 0
        inc     hl
        djnz    lx_id_z
        pop     af
        ld      hl, namebuf
        ld      b, 0                    ; stored length
lx_id_lp:
        cp      '_'
        jr      z, lx_id_st
        cp      'A'
        jr      c, lx_id_num            ; digits (and enders)
        cp      'Z' + 1
        jr      c, lx_id_st
        cp      'a'
        jr      c, lx_id_end            ; between 'Z' and 'a'
        cp      'z' + 1
        jr      nc, lx_id_end
lx_id_st:
        ld      c, a
        ld      a, b
        cp      15
        jr      nc, lx_id_skip
        ld      (hl), c
        inc     hl
        inc     b
lx_id_skip:
        push    hl
        call    rd_raw
        pop     hl
        jr      lx_id_lp
lx_id_num:
        cp      '0'
        jr      c, lx_id_end
        cp      '9' + 1
        jr      nc, lx_id_end
        jr      lx_id_st
lx_id_end:
        call    rd_unget
        xor     a
        ld      (hl), a                 ; NUL-terminate namebuf
        ; keyword lookup (table in the overlay: the
        ; typedef/qualifier keywords outgrew the base)
        call    kw_find                 ; A = code or 0
        or      a
        jr      z, lx_kw_no
        ld      (tok), a
        ret
lx_kw_no:
        ; macro? expand and re-lex
        call    mac_find
        jr      c, lx_predef
        ; HL = macro entry; replacement at +16
        ld      de, 16
        add     hl, de
        push    hl
        ld      de, 31
        add     hl, de
        ld      a, (hl)                 ; kind / nparams + 1
        pop     hl
        or      a
        jp      nz, mac_expand_fn       ; function-like
        jr      lx_exp
lx_predef:
        call    pp_predef_find          ; HL = replacement
        jr      c, lx_id_tok
lx_exp:
        ld      (pp_ptr), hl
        ld      de, 0                   ; length = strlen
lx_ml:
        ld      a, (hl)
        or      a
        jr      z, lx_md
        inc     hl
        inc     de
        jr      lx_ml
lx_md:
        ld      (pp_len), de
        ld      a, d
        or      e
        jp      z, lex                  ; empty expansion
        call    exp_push
        jp      lex
lx_id_tok:
        ld      a, T_IDENT
        ld      (tok), a
        ret

; number: first digit in A. Decimal, 0x hex, or 0-octal.
; A trailing l/L/u/U suffix is consumed and ignored.
lx_number:
        ld      hl, 0
        ld      (tokval), hl
        cp      '0'
        jr      nz, lx_dec
        call    rd_raw
        cp      'x'
        jr      z, lx_hex
        cp      'X'
        jr      z, lx_hex
        cp      '0'
        jr      c, lx_num_end0          ; just "0"
        cp      '7' + 1
        jr      c, lx_oct
        jr      lx_num_end0             ; 8/9 after 0: end
lx_oct:
        sub     '0'
        ld      e, a
        ld      d, 0
        ld      hl, (tokval)
        add     hl, hl
        add     hl, hl
        add     hl, hl                  ; *8
        add     hl, de
        ld      (tokval), hl
        call    rd_raw
        cp      '0'
        jr      c, lx_num_end0
        cp      '7' + 1
        jr      c, lx_oct
        jr      lx_num_end0
lx_dec:
        sub     '0'
        jr      c, lx_num_end           ; char < '0'
        cp      10
        jr      nc, lx_num_end          ; char > '9'
        ld      e, a
        ld      d, 0
        ld      hl, (tokval)
        add     hl, hl                  ; *2
        ld      b, h
        ld      c, l                    ; BC = *2
        add     hl, hl                  ; *4
        add     hl, hl                  ; *8
        add     hl, bc                  ; *10
        add     hl, de
        ld      (tokval), hl
        call    rd_raw
        jr      lx_dec
lx_num_end:
        add     a, '0'                  ; restore the char
lx_num_end0:
        ; suffix letters are consumed
        cp      'l'
        jr      z, lx_sfx
        cp      'L'
        jr      z, lx_sfx
        cp      'u'
        jr      z, lx_sfx
        cp      'U'
        jr      z, lx_sfx
        call    rd_unget
lx_num_ok:
        ld      a, T_NUM
        ld      (tok), a
        ret
lx_sfx:
        call    rd_raw
        jr      lx_num_end0
lx_hex:
        call    rd_raw
        cp      '0'
        jr      c, lx_hex_end
        cp      '9' + 1
        jr      c, lx_hex_d
        cp      'A'
        jr      c, lx_hex_end2
        cp      'F' + 1
        jr      c, lx_hex_l
        cp      'a'
        jr      c, lx_hex_end2
        cp      'f' + 1
        jr      nc, lx_hex_end2
        sub     020h
lx_hex_l:
        sub     'A' - 10
        jr      lx_hex_add
lx_hex_d:
        sub     '0'
lx_hex_add:
        ld      e, a
        ld      hl, (tokval)
        add     hl, hl
        add     hl, hl
        add     hl, hl
        add     hl, hl                  ; *16
        ld      d, 0
        add     hl, de
        ld      (tokval), hl
        jr      lx_hex
lx_hex_end:
        jr      lx_num_end0
lx_hex_end2:
        jr      lx_num_end0

; escape: the char after a backslash is in A; returns the
; escaped value in A. Roadmap 106: \0nnn (a '0' followed
; by up to three octal digits; a bare \0 is NUL, as
; before) and \xhh (one or two hex digits; \x with no
; hex digit after it stays 'x' itself, as before). The
; value is a byte: \0nnn past 0377 wraps modulo 256.
; Preserves B (the string length in lx_string).
lx_escape:
        cp      'n'
        jr      z, lxe_n
        cp      't'
        jr      z, lxe_t
        cp      'r'
        jr      z, lxe_r
        cp      '0'
        jr      z, lxe_oct
        cp      'x'
        jr      z, lxe_hex
        ret                             ; \\, \', \" and any
                                        ; other char = itself
lxe_n:
        ld      a, 10
        ret
lxe_t:
        ld      a, 9
        ret
lxe_r:
        ld      a, 13
        ret
; numeric escape: B = digits left, C = value so far,
; D = base (8 or 16). A terminator (or a digit outside
; the base, like 8/9 after \0) is pushed back.
lxe_oct:
        push    bc
        ld      bc, 00300h
        ld      d, 8
        jr      lxe_lp
lxe_hex:
        push    bc
        ld      bc, 00200h
        ld      d, 16
lxe_lp:
        push    de
        call    rd_raw                  ; preserves BC
        pop     de
        ld      e, a                    ; terminator candidate
        cp      '0'
        jr      c, lxe_end
        cp      '9' + 1
        jr      c, lxe_dig
        and     0dfh                    ; fold a-f to A-F
        cp      'A'
        jr      c, lxe_end
        cp      'F' + 1
        jr      nc, lxe_end
        sub     'A' - 10
        jr      lxe_have
lxe_dig:
        sub     '0'
lxe_have:
        cp      d                       ; digit < base?
        jr      nc, lxe_end
        sla     c
        sla     c
        sla     c
        bit     4, d                    ; base 16: one more
        jr      z, lxe_add
        sla     c
lxe_add:
        add     a, c
        ld      c, a
        djnz    lxe_lp
        ld      a, c
        pop     bc
        ret
lxe_end:
        ld      a, e
        call    rd_unget
        ld      a, b                    ; \x with no hex
        cp      2                       ; digit consumed is
        jr      nz, lxe_retc            ; 'x' itself (the
        ld      a, d                    ; pre-106 reading)
        cp      16
        jr      nz, lxe_retc
        ld      a, 'x'
        pop     bc
        ret
lxe_retc:
        ld      a, c
        pop     bc
        ret

; char literal: '\'' was consumed. One char (or escape),
; then the closing '\''. Value in (tokval), type int (C).
lx_charlit:
        call    rd_raw
        cp      027h
        jr      z, lx_str_err           ; '' is invalid
        cp      01ah
        jr      z, lx_str_err
        cp      '\'
        jr      nz, lx_cl_v
        call    rd_raw
        call    lx_escape
lx_cl_v:
        ld      l, a
        ld      h, 0
        ld      (tokval), hl
        call    rd_raw
        cp      027h
        jr      nz, lx_str_err
        ld      a, T_CHR
        ld      (tok), a
        ret

; string literal: collect into strbuf with escapes
; processed (max 63 chars; longer is E_STR).
lx_string:
        ld      hl, strbuf
        ld      b, 0
lx_str_lp:
        push    hl
        call    rd_raw
        pop     hl
        cp      '"'
        jr      z, lx_str_dn
        cp      01ah
        jr      z, lx_str_err
        cp      00ah
        jr      z, lx_str_err
        cp      '\'
        jr      nz, lx_str_st
        push    hl
        call    rd_raw
        call    lx_escape
        pop     hl
lx_str_st:
        ld      c, a
        ld      a, b
        cp      63
        jr      nc, lx_str_err          ; too long
        ld      (hl), c
        inc     hl
        inc     b
        jr      lx_str_lp
lx_str_dn:
        xor     a
        ld      (hl), a
        ld      a, b
        ld      (tokslen), a
        ld      a, T_STR
        ld      (tok), a
        ret
lx_str_err:
        ld      a, E_STR
        jp      err

; ---------------------------------------------------------------
; Emit machinery. epc is the current body offset. In the
; measure pass (pass = 1) bytes are only counted; in the
; emit pass (pass = 2) they are stored at OUTBASE + epc,
; and e_wm also sets the relocation bitmap bit for the
; high byte. In pass 0 (the no-emit scan used for the
; for-increment) e_b returns at once: nothing is counted
; or stored, but parsing, label allocation and library
; marking proceed exactly as in the real passes.
; All e_* routines preserve registers.
; ---------------------------------------------------------------
e_b:
        push    hl
        push    de
        push    af                      ; the byte to emit
        ld      a, (pass)
        or      a
        jr      z, e_b_done             ; pass 0: scan only
        ld      hl, (epc)
        ld      de, 03e00h
        or      a
        sbc     hl, de
        jr      nc, e_big
        cp      2                       ; A still holds pass
        jr      nz, e_b_cnt             ; measure: count only
        ld      hl, (epc)
        ld      de, (outbase_v)
        add     hl, de
        pop     af                      ; the byte
        push    af
        ld      (hl), a
e_b_cnt:
        ld      hl, (epc)
        inc     hl
        ld      (epc), hl
e_b_done:
        pop     af
        pop     de
        pop     hl
        ret
e_big:
        ld      a, E_BIG
        jp      err

; e_w: emit HL as a word (low, high). Not relocated.
; (No push/pop af here: e_b preserves AF, so the pair
; was dead -- roadmap 123.)
e_w:
        ld      a, l
        call    e_b
        ld      a, h
        jr         e_b

; e_wm: emit HL as a word and mark the high byte as a
; relocation target. (Same: e_bm/e_b preserve AF.)
e_wm:
        ld      a, l
        call    e_b
        ld      a, h
        jr         e_bm

; e_bm: emit the byte in A, marking its position.
e_bm:
        ld      hl, (epc)
        call    bm_set
        jr      e_b

; bm_set: set the bitmap bit for image offset HL (the
; stub applies the bitmap from the image base, stub
; included -- mktosr.py / relocdemo.z80 convention; the
; stub's own bytes simply never get marked).
bm_set:
IF DEFINED SCI_BUILD
        ; roadmap 141: the bitmap is read only by SCC's
        ; TOSR composition. In SCI it is a dead write --
        ; and a dangerous one: a JIT compile writes at
        ; BITMAP + epc/8, up to 0cfc0h, across the
        ; interactive overlay and fragment scratch that
        ; now share the page. Drop it in SCI.
        ret
ELSE
        push    af
        push    bc
        push    de
        push    hl
        ld      a, (pass)
        cp      2
        jr      nz, bm_done
        ld      a, l
        and     7
        ld      b, a
        srl     h
        rr      l
        srl     h
        rr      l
        srl     h
        rr      l                       ; HL = offset / 8
        ld      de, BITMAP
        add     hl, de
        ld      a, 080h
        ld      c, b
        inc     c
bm_rot:
        dec     c
        jr      z, bm_or
        rrca
        jr      bm_rot
bm_or:
        or      (hl)
        ld      (hl), a
bm_done:
        pop     hl
        pop     de
        pop     bc
        pop     af
        ret
ENDIF

; e_seq: emit B bytes from HL.
e_seq:
        ld      a, (hl)
        call    e_b
        inc     hl
        djnz    e_seq
        ret

; ---------------------------------------------------------------
; Labels. def_label records the current epc in the measure
; pass; jumps always emit absolute addresses (JP), so the
; emit pass just looks the offsets up.
; ---------------------------------------------------------------
new_label:
        ld      hl, (label_cnt)
        inc     hl
        ld      (label_cnt), hl
IF DEFINED SCI_BUILD
        ld      a, h
        or      a
        jr      nz, nl_big
        ld      a, l
        cp      LABMAX
        jr      nc, nl_big
ELSE
        ld      a, h
        cp      LABMAX / 256
        jr      nc, nl_big
ENDIF
        ret
nl_big:
        ld      a, E_BIG
        jp      err

; def_label: HL = label id.
def_label:
        ld      a, (pass)
        cp      1
        ret     nz
        push    hl
        call    lab_ptr
        ld      de, (epc)
        call    st_de_hl
        pop     hl
        ret

; label_addr: HL = label id -> HL = ORIGIN + its offset.
; (SCI fragments: outbase_v + its offset; outbase_v is
; ORIGIN outside fragment compiles, so module code is
; unaffected. The swap is the same length in both forms.)
label_addr:
        call    lab_ptr
        call    ld_de_hl
IF DEFINED SCI_BUILD
        ld      hl, (outbase_v)
ELSE
        ld      hl, ORIGIN
ENDIF
        add     hl, de
        ret

; lab_ptr: HL = label id -> HL = &labtab[id].  SCC ids
; 256..511 live in labtab2 (see labtab2).
lab_ptr:
IF DEFINED SCI_BUILD
        add     hl, hl
        ld      de, labtab
        add     hl, de
        ret
ELSE
        ld      a, h
        or      a
        ld      de, labtab
        jr      z, lp_base
        ld      de, labtab2 - 512
lp_base:
        add     hl, hl
        add     hl, de
        ret
ENDIF

; ---------------------------------------------------------------
; Symbol tables. Name at +0 (16 bytes, NUL padded).
; Globals (24 bytes): +16 off, +18 type, +19 kind
; (0 scalar, 1 array), +20 elems, +22 stid.
; Functions (32 bytes): +16 addr, +18 ret type,
; +19 nargs, +20 ptypes[8], +28 frame size,
; +30 literal start.  The parallel byte array fdef
; marks defined functions; fret_stid[] (BSS) holds a
; struct* return's stid, which has no room here.
; Locals (24 bytes): +16 disp (signed), +18 type,
; +19 block depth | isparam<<7, +20 kind,
; +21 stid, +22 elems.
; ---------------------------------------------------------------
gtab_ptr:                               ; A = index -> HL
        ld      de, gtab
        jr      ptr24

ftab_ptr:                               ; A = index -> HL
        ld      l, a
        ld      h, 0
        add     hl, hl
        add     hl, hl
        add     hl, hl
        add     hl, hl
        add     hl, hl                  ; *32
        ld      de, ftab
        add     hl, de
        ret

ltab_ptr:                               ; A = index -> HL
        ld      de, ltab
ptr24:                                  ; DE = base, A = index
        ld      l, a
        ld      h, 0
        add     hl, hl
        add     hl, hl
        add     hl, hl                  ; *8
        ld      c, l
        ld      b, h
        add     hl, hl                  ; *16
        add     hl, bc                  ; *24
        add     hl, de
        ret

; name_eq: compare namebuf with the 16-byte name at HL.
; Z set iff equal. Clobbers A, DE, HL.
name_eq:
        ld      de, namebuf
ne_lp:
        ld      a, (de)
        cp      (hl)
        ret     nz
        or      a
        ret     z
        inc     hl
        inc     de
        jr      ne_lp

kw_find:                                ; namebuf -> A code/0
        ld      hl, (kw_entry + 1)      ; overlay jp operand
        ld      b, K_INT                ; candidate code
kwf_lp:
        ld      de, namebuf
        push    hl
kwf_cmp:
        ld      a, (hl)
        and     07fh
        ld      c, a
        ld      a, (de)
        cp      c
        jr      nz, kwf_no
        ld      a, (hl)
        inc     hl
        inc     de
        and     080h
        jr      z, kwf_cmp
        ld      a, (de)
        or      a
        jr      nz, kwf_no              ; name is longer
        pop     hl
        ld      a, b
        ret
kwf_no:
        pop     hl
kwf_skip:
        ld      a, (hl)
        inc     hl
        and     080h
        jr      z, kwf_skip
        inc     b
        ld      a, b
        cp      K_RESTRICT + 1
        jr      nz, kwf_lp
kwf_nf:
        xor     a
        ret

; mul48: A -> HL = A * 48.
mul48:
        ld      l, a
        ld      h, 0
        add     hl, hl
        add     hl, hl
        add     hl, hl
        add     hl, hl                  ; *16
        ld      e, l
        ld      d, h
        add     hl, hl                  ; *32
        add     hl, de                  ; *48
        ret

; pp_sp: A = level -> HL = &pp_stack[level].
pp_sp:
        ld      l, a
        ld      h, 0
        ld      de, pp_stack
        add     hl, de
        ret

; pp_bit: A = index -> A = 1 << index.
pp_bit:
        ld      b, a
        ld      a, 1
ppb_lp:
        dec     b
        ret     m
        add     a, a
        jr      ppb_lp

; mef_argp: A = index -> HL = &mac_argp[index].
mef_argp:
        add     a, a
        ld      e, a
        ld      d, 0
        ld      hl, mac_argp
        add     hl, de
        ret

; copy16: HL -> DE, 16 bytes.
copy16:
        ld      bc, 16
        ldir
        ret
; st_tag_fixed2: A = stid of the entry at (st_cur).
st_tag_fixed2:
        ld      hl, (st_cur)
        jp      st_tag_fixed
; pp_defined: namebuf defined (macro or predefined)?
; Carry clear = defined.
pp_defined:
        call    mac_find
        ret     nc
        jp      pp_predef_find


; td_find: namebuf in the typedef entries -> HL = entry,
; carry clear; carry set when absent.
td_find:
        ld      hl, stpool
tdf_lp:
        ld      a, (hl)
        or      a
        scf
        ret     z
        cp      'D'
        jr      nz, tdf_nx
        push    hl
        inc     hl
        call    name_eq
        pop     hl
        ret     z                       ; carry clear (NUL cmp)
tdf_nx:
        call    st_skip_entry
        jr      nc, tdf_lp
        ret

; td_is_name: Z iff namebuf is a typedef name.
td_is_name:
        call    td_find
        ld      a, 0
        sbc     a, a                    ; Z iff found
        ret
td_no:
        ld      a, 1
        or      a
        ret
td_yes:
        xor     a
        ret

; td_is_type / td_is_cast: Z iff (tok) can start a type
; specifier (cast excludes the typedef keyword itself).
td_is_type:
        ld      b, 1
        jr      td_is_common
td_is_cast:
        ld      b, 0
td_is_common:
        ld      a, (tok)
        sub     K_INT
        cp      K_RESTRICT - K_INT + 1
        jr      nc, tdic_ident
        cp      3
        jr      c, td_yes               ; int/char/void
        cp      11
        jr      c, td_no                ; if..return
        cp      13
        jr      c, td_yes               ; struct/union
        cp      17
        jr      nc, td_yes              ; qualifiers
        cp      16
        jr      c, td_no                ; sizeof/static/extern
        ld      a, b                    ; typedef itself
        or      a
        jr      z, td_no
        jr      td_yes
tdic_ident:
        ld      a, (tok)
        cp      T_IDENT
        jr      z, td_is_name
        jr      td_no


td_load:
        inc     hl                      ; past 'D'
        call    st_skip_name
        ld      de, ts_base             ; type/stid/elems/arr
        ld      bc, 5
        ldir
        ld      de, incname             ; tag name follows
        ld      bc, 16
        ldir
        ld      a, 1
        ld      (ts_complete), a
        ld      a, (incname)
        or      a
        ret     z                       ; no tag to resolve
        ld      hl, incname
        ld      (st_namep), hl
        call    st_find_tag             ; sets stid/complete
        jp      c, type_err
        ld      (ts_stid), a
        ret


; find_global / find_local / find_func: namebuf in the
; table -> HL = entry, (find_i) = index, carry clear;
; carry set when absent.  One walker for the three
; tables (static/extern work golfed the copies).
find_global:
        ld      hl, gcount
        ld      de, gtab
        ld      a, 24
        jr      find_tab
find_local:
        ld      hl, lcount
        ld      de, ltab
        ld      a, 24
        jr      find_tab
find_func:
        ld      hl, fcount
        ld      de, ftab
        ld      a, 32
find_tab:                               ; HL = &count, DE = base,
                                        ; A = entry size
        ld      b, (hl)
        ld      c, a
        xor     a
        ld      (find_i), a
        ex      de, hl
        ld      a, b
        or      a
        jr      z, fg_nf
fg_lp:
        push    hl
        push    bc
        call    name_eq
        jr      z, fg_yes
        pop     bc
        pop     hl
        ld      e, c
        ld      d, 0
        add     hl, de
        ld      a, (find_i)
        inc     a
        ld      (find_i), a
        djnz    fg_lp
fg_nf:
        scf
        ret
fg_yes:
        pop     bc
        pop     hl
        or      a
        ret

; copy_name: copy namebuf (16 bytes) to HL.
copy_name:
        ex      de, hl                  ; DE = dest
        ld      hl, namebuf
        ld      bc, 16
        ldir
        ret

; ---------------------------------------------------------------
; Library table access (clibtab.inc, generated from
; clib.z80). Entry = 4 bytes: len, nself(1), ndum(1);
; off/selfidx/dumidx are cumulative sums over the
; preceding entries (2026-12-26, B21; the dep mask
; was dropped 2026-12-24 and lay_sweep walks libdum).
; ---------------------------------------------------------------
lib_ptr:                                ; A = id -> HL
        ld      l, a
        ld      h, 0
        add     hl, hl                  ; *2
        add     hl, hl                  ; *4 (entry size)
        ld      de, libtab
        add     hl, de
        ret

; Library-walk helpers for the overlay's layout /
; emit_library (B21 cumulative indices).  They live
; in the base because the overlay seat is full; the
; base gained the room from the 4-byte libtab entry.
; el_entry: (el_tab) = entry of (lay_id); Z iff the
; routine is not used.
el_entry:
        ld      a, (lay_id)
        call    lib_ptr
        ld      (el_tab), hl
        ld      a, (lay_id)
        jp      used_test
; el_cnt_at: A = entry offset (2 nself / 3 ndum) ->
; A = that count byte.
el_cnt_at:
        ld      e, a
        ld      d, 0
        ld      hl, (el_tab)
        add     hl, de
        ld      a, (hl)
        ret
; el_bump: HL = running-index word, A = delta byte.
el_bump:
        ld      e, a
        ld      d, 0
        ld      a, (hl)
        add     a, e
        ld      (hl), a
        ret     nc
        inc     hl
        inc     (hl)
        ret
; el_prep: HL = pair table, DE = cumulative index,
; A = count.  Sets (el_ptr)/(el_cnt); Z if none.
el_prep:
        ld      (el_cnt), a
        push    hl
        ex      de, hl                  ; HL = index
        add     hl, hl
        add     hl, hl                  ; *4 (pair size)
        pop     de
        add     hl, de                  ; &table[index]
        ld      (el_ptr), hl
        ld      a, (el_cnt)
        or      a
        ret

; mark_used: A = library id; set its bit in used_mask.
mark_used:
        push    af
        ld      a, (pass)
        or      a
        jr      nz, mu_go2
        pop     af                      ; sizeof scan: no mark
        ret
mu_go2:
        pop     af
        push    hl
        push    de
        push    af
        ld      hl, used_mask
mu_lp:
        cp      8
        jr      c, mu_go
        inc     hl
        sub     8
        jr      mu_lp
mu_go:
        call    bit_rot                 ; A = 1 << index
mu_set:
        or      (hl)
        ld      (hl), a
        pop     af
        pop     de
        pop     hl
        ret

; used_test: A = id -> Z clear iff used (closure mask).
used_test:
        push    hl
        push    de
        ld      hl, used_mask
ut_lp:
        cp      8
        jr      c, ut_go
        inc     hl
        sub     8
        jr      ut_lp
ut_go:
        call    bit_rot                 ; A = 1 << index
ut_and:
        and     (hl)
        pop     de
        pop     hl
        ret

; bit_rot: A = bit index (0..7) -> A = 1 << index.
; Shared by mark_used / used_test (roadmap 123: the
; two copies of this loop were identical). Clobbers
; A, E; preserves HL, BC, D. The callers' flag
; contracts still come from their own or/and.
bit_rot:
        ld      e, a
        ld      a, 1
        inc     e
br_rot:
        dec     e
        ret     z
        add     a, a
        jr      br_rot

; ---------------------------------------------------------------
; Type helpers.
; ---------------------------------------------------------------
; type_size2: A = type, (cur_stid) = stid for type 6
; -> HL = element size.  Clobbers A, DE.
type_size2:
        cp      1
        jr      z, tsz_1
        cp      6
        jp      z, st_size_of           ; (cur_stid) -> HL
        ld      hl, 2
        ret
tsz_1:
        ld      hl, 1
        ret

; is_ptr: A = type -> carry set iff a pointer type
; (3, 4, 5, 7; struct value 6 is not a pointer).
is_ptr:
        cp      3
        jr      c, isp_no
        cp      6
        jr      z, isp_no
        scf
        ret
isp_no:
        or      a
        ret

; star_type: A = base type -> A = pointer-to type.
; Pointer-to-pointer is E_TYPE (single-level only).
star_type:
        call    is_ptr
        jp      c, type_err
        cp      6
        jr      z, stt_st
        add     a, 3
        ret
stt_st:
        ld      a, 7
        ret

; ptr_base: A = pointer type -> A = pointee type.
ptr_base:
        cp      7
        jr      z, pbs_st
        sub     3
        ret
pbs_st:
        ld      a, 6
        ret

; ---------------------------------------------------------------
; Pass 1: collect globals and function signatures.
; Top-level grammar:
;   [type] [*] name ( params ) [{ | kr-decls { | ;]
;   type [*] name [ [ n ] ] (, [*] name [ [ n ] ])* ;
; A function with no type keyword is implicit int (K&R).
; Parameter lists may be ANSI (typed) or K&R (names only,
; types declared between ) and {). Prototypes (header
; ending in ';') register the signature only.
; ---------------------------------------------------------------
pass1:
        call    ovl2_ensure
        xor     a
        ld      (gcount), a
        ld      (fcount), a
        ld      (mcount), a
        ld      hl, 0
        ld      (gtotal), hl
        ld      hl, fdef
        ld      de, fdef + 1
        ld      bc, FMAX - 1
        ld      (hl), 0
        ldir
        call    st_reset                ; struct registry
        call    src_rewind
        call    lex
p1_lp:
        ld      a, (tok)
        or      a
        ret     z                       ; EOF: done
        call    p1_item
        jr      p1_lp

; p1_item: one top-level item. The current token is a
; type keyword or an identifier (implicit-int function).
p1_item:
IF DEFINED SCI_BUILD
        ; roadmap 141: the overlay records this item's
        ; source range (helpers live in the overlay; the
        ; gate keeps them out of -s runs and SCC).
        ld      a, (rng_on)
        or      a
        call    nz, OVL_RNG_ITEM
ENDIF
        ; optional storage class (static/extern): one
        ; keyword, before the type or the implicit-int
        ; name.  A second one falls into the type/name
        ; parse and is a syntax error there.
        xor     a
        ld      (gk_link), a
        ld      a, (tok)
        cp      K_STATIC
        jr      z, p1_static
        cp      K_EXTERN
        jr      nz, p1_nolink
        ld      a, 2
        jr      p1_setlink
p1_static:
        ld      a, 1
p1_setlink:
        ld      (gk_link), a
        call    lex
p1_nolink:
        ld      a, (tok)
        cp      K_TYPEDEF
        jr      nz, p1_notd
        ld      a, (gk_link)
        or      a
        jp      nz, p1_syn              ; static/extern typedef
        xor     a
        ld      (ts_mode), a
        jp      td_decl
p1_notd:
        ; optional base type
        ld      a, (tok)
        cp      T_IDENT
        jr      nz, p1_tspec
        call    td_is_name              ; typedef name?
        jr      nz, p1_impl             ; implicit int func
p1_tspec:
        xor     a
        ld      (ts_mode), a            ; register mode
        call    parse_typespec
        ld      (gk_base), a
        ld      a, (ts_stid)
        ld      (gk_stid), a
        ld      a, (ts_complete)
        ld      (gk_comp), a
        ld      a, (tok)
        cp      ';'
        jr      nz, p1_decl
        ld      a, (gk_base)
        cp      6
        jp      nz, p1_syn              ; "int;" and friends
        jp         lex                  ; definition / forward
                                        ; declaration only
p1_impl:
        xor     a
        ld      (ts_arr), a
        ld      (gk_base), a            ; int
        ld      a, 0ffh
        ld      (gk_stid), a
        ; namebuf already holds the name; tok is T_IDENT
        ld      a, (gk_base)
        ld      (gk_type), a
        jr      p1_after_name
p1_decl:
        ; pointer stars
        ld      a, (gk_base)
        ld      (gk_type), a
p1_star:
        ld      a, (tok)
        cp      '*'
        jr      nz, p1_name
        ld      a, (ts_arr)
        or      a
        jp      nz, p1_type_err
        ld      a, (gk_type)
        call    star_type               ; ptr-to-ptr: E_TYPE
        ld      (gk_type), a
        call    lex
        jr      p1_star
p1_name:
        ld      a, (tok)
        cp      T_IDENT
        jp      nz, p1_syn
p1_after_name:
        call    lex_tok
        cp      '('
        jp      z, p1_func
        ; global declarator(s): the first is in
        ; namebuf/(gk_type); more may follow after ','
p1_gitem:
        ld      a, (gk_type)
        cp      2
        jp      z, p1_type_err          ; void variable
        cp      6
        jr      nz, p1_gitem2
        ld      a, (gk_comp)
        or      a
        jr      z, p1_type_err          ; incomplete struct
p1_gitem2:
        ld      a, (ts_arr)
        ld      (gk_arr), a
        ld      hl, (ts_elems)
        ld      (gk_elems), hl
        ld      a, (tok)
        cp      '['
        jr      nz, p1_greg
        call    lex_tok
        cp      ']'
        jr      nz, p1_gsize
        ; extern int a[]; -- unsized extern array: the
        ; element count is the defining module's
        ; business; register as an array of 1 (decay
        ; only) and allocate nothing.
        ld      a, (gk_link)
        cp      2
        jr      nz, p1_syn
        ld      a, 1
        ld      (gk_arr), a
        call    lex                     ; past ']'
        jr      p1_greg
p1_gsize:
        cp      T_NUM
        jr      nz, p1_syn
        ld      hl, (tokval)
        ld      a, h
        or      l
        jr      z, p1_syn               ; size must be >= 1
        ld      de, (ts_elems)
        call    mul_hl_de               ; typedef array x [n]
        ld      (gk_elems), hl
        ld      a, 1
        ld      (gk_arr), a
        call    lex_tok
        cp      ']'
        jr      nz, p1_syn
        call    lex
p1_greg:
        call    reg_global
        ld      a, (tok)
        cp      ','
        jr      nz, p1_gend
        call    lex                     ; next declarator
        ld      a, (gk_base)
        ld      (gk_type), a
        jp      p1_star
p1_gend:
        cp      ';'
        jr      nz, p1_syn
IF DEFINED SCI_BUILD
        ; roadmap 141: (tok_start) is the ';' token's
        ; start; the overlay closes the range(s) of the
        ; global(s) this statement registered.
        ld      a, (rng_on)
        or      a
        call    nz, OVL_RNG_GREC
ENDIF
        jp         lex
p1_syn:
        ld      a, E_SYNTAX
        jp      err
p1_type_err:
        ld      a, E_TYPE
        jp      err

; reg_global: register namebuf as a global with type
; (gk_type), array flag (gk_arr), count (gk_elems) and
; storage class (gk_link).  The linkage flags live at
; entry +23 (bit0 static, bit1 extern-undefined; the
; gk_link values 1/2 are the flag values).  Merge
; rules: an extern declaration allocates nothing and
; does not advance gtotal; a later definition fills
; the same entry and allocates then; an extern
; redeclaration is a no-op; static after extern and
; any second definition are E_DUP; a global and a
; function of the same name are E_DUP.
reg_global:
        call    td_is_name
        jr      z, p1_dup               ; typedef name reuse
        call    find_global
        jr      nc, rg_have
        call    find_func
        jr      nc, p1_dup
        ld      a, (gcount)
        cp      GMAX
        jr      nc, p1_big
        call    gtab_ptr
        push    hl
        call    copy_name
        pop     hl
        ld      a, (gcount)
        inc     a
        ld      (gcount), a
        jr      rg_fill
rg_have:
        push    hl
        ld      de, 23
        add     hl, de
        ld      a, (hl)                 ; linkage flags
        pop     hl
        bit     1, a
        jr      z, p1_dup               ; already defined
        ld      a, (gk_link)
        cp      1
        jr      z, p1_dup               ; static after extern
        cp      2
        ret     z                       ; extern redeclaration
rg_fill:                                ; HL = entry
        ld      de, 16
        add     hl, de
        ld      de, (gtotal)
        call    st_de_hl
        inc     hl
        ld      a, (gk_type)
        ld      (hl), a                 ; type
        inc     hl
        ld      a, (gk_arr)
        ld      (hl), a                 ; kind: 0 scalar 1 array
        inc     hl
        ld      de, (gk_elems)
        call    st_de_hl
        inc     hl
        ld      a, (gk_stid)
        ld      (hl), a                 ; +22 stid
        inc     hl
        ld      a, (gk_link)
        ld      (hl), a                 ; +23 linkage flags
        cp      2
        ret     z                       ; extern: no allocation
        ; byte size = elems * element size
        ld      a, (gk_stid)
        ld      (cur_stid), a
        ld      a, (gk_type)
        call    type_size2              ; HL = element size
        ex      de, hl
        ld      hl, (gk_elems)
        call    mul_hl_de               ; HL = elems * size
        ld      de, (gtotal)
        add     hl, de
        ld      (gtotal), hl
        ret
p1_dup:
        ld      a, E_DUP
        jp      err
p1_big:
        ld      a, E_BIG
        jp      err

; mul_hl_de: HL = HL * DE (small values; clobbers A, BC).
mul_hl_de:
        ld      b, h
        ld      c, l
        ld      hl, 0
        ld      a, 16
mhd_lp:
        srl     b
        rr      c
        jr      nc, mhd_no
        add     hl, de
mhd_no:
        sla     e
        rl      d
        dec     a
        jr      nz, mhd_lp
        ret

; p1_func: the current token is '(' after a declarator
; name; (gk_type) is the return type. Parses the
; parameter list (ANSI or K&R), registers the signature,
; then handles ';' (prototype), K&R declarations, and
; the body skip.
p1_func:
        ld      a, (ts_arr)
        or      a
        jp      nz, p1_type_err         ; array return
        call    td_is_name
        jr      z, p1_dup
        ld      a, (gk_type)
        cp      6
        jp      z, p1_type_err          ; struct value return
        call    find_global
        jr      nc, p1_dup              ; global of same name
        ; find or create the function entry
        call    find_func
        jr      nc, p1f_have
        ld      a, (fcount)
        cp      FMAX
        jr      nc, p1_big
        call    ftab_ptr
        ld      (gk_fptr), hl
        call    copy_name
        ; the address field starts as the fake extern
        ; address 0f000h + index: OBJ mode emits it as a
        ; marked word and the object writer turns it
        ; into an EXT/REL pair; a definition (parse_
        ; function) or the SCI skeleton overwrites it.
        ; TOSR/SCI references to an undefined function
        ; are E2 before this can be emitted.
        ld      hl, (gk_fptr)
        ld      de, 16
        add     hl, de
        ld      a, (fcount)
        ld      (hl), a
        inc     hl
        ld      (hl), 0f0h
        ld      a, (fcount)
        inc     a
        ld      (fcount), a
        jr      p1f_sig
p1f_have:
        ld      (gk_fptr), hl
        ld      a, (find_i)
        ld      (gk_fidx), a
        ; a prototype after the definition is fine if it
        ; matches; a second definition is caught below.
        jr      p1f_sig2
p1f_sig:
        ld      a, (fcount)
        dec     a
        ld      (gk_fidx), a
p1f_sig2:
        xor     a
        ld      (gk_nargs), a
        ld      hl, pnames
        ld      (pn_ptr), hl
        call    lex_tok
        cp      ')'
        jp      z, p1f_done             ; no params
        cp      K_VOID
        jr      nz, p1f_plp
        call    lex_tok
        cp      ')'
        jp      z, p1f_done
        cp      '*'
        jp      nz, p1_syn
        ld      a, 2                    ; void* parameter
        ld      (gk_ptype), a
        xor     a
        ld      (ts_arr), a
        jr      p1f_pstar
p1f_plp:
        ; one parameter: [type] [*] [name]
        ld      a, (tok)
        cp      T_IDENT
        jr      nz, p1f_ptype
        call    td_is_name
        jr      nz, p1f_pkr             ; K&R: name only
p1f_ptype:
        ld      a, 2
        ld      (ts_mode), a
        call    parse_typespec
        ld      (gk_ptype), a
        ld      a, (ts_arr)
        or      a
        jr      z, p1f_pstar
        ld      a, (gk_ptype)           ; array param decays
        call    star_type
        ld      (gk_ptype), a
        jr      p1f_pstar
p1f_pkr:
        xor     a
        ld      (gk_ptype), a           ; default int (K&R)
        jr      p1f_pname
p1f_pstar:
        ld      a, (tok)
        cp      '*'
        jr      nz, p1f_pchk
        ld      a, (ts_arr)
        or      a
        jp      nz, p1_type_err
        ld      a, (gk_ptype)
        call    star_type
        ld      (gk_ptype), a
        call    lex
        jr      p1f_pstar
p1f_pchk:
        ld      a, (gk_ptype)
        cp      6
        jp      z, p1_type_err           ; struct value param
        cp      2
        jp      z, p1_type_err           ; void param
p1f_pname:
        ld      a, (tok)
        cp      T_IDENT
        jr      nz, p1f_pnoname
        ; save the name in pnames (16 bytes each)
        ld      hl, (pn_ptr)
        ld      de, namebuf
        ld      bc, 16
        ex      de, hl
        ldir
        ld      (pn_ptr), de
        call    lex
        jr      p1f_preg
p1f_pnoname:
        ; unnamed parameter (prototype style): zero its
        ; pnames slot so K&R matching can never hit it
        ld      hl, (pn_ptr)
        ld      b, 16
p1f_pnn:
        ld      (hl), 0
        inc     hl
        djnz    p1f_pnn
        ld      (pn_ptr), hl
p1f_preg:
        ld      a, (gk_nargs)
        cp      8
        jp      nc, p1_big
        ld      hl, (gk_fptr)
        ld      de, 20
        add     hl, de
        ld      e, a
        ld      d, 0
        add     hl, de
        ld      a, (gk_ptype)
        ld      (hl), a                 ; ptypes[nargs]
        ld      a, (gk_nargs)
        inc     a
        ld      (gk_nargs), a
        ld      a, (tok)
        cp      ','
        jr      nz, p1f_pend
        call    lex
        jp      p1f_plp
p1f_pend:
        cp      ')'
        jp      nz, p1_syn
p1f_done:
        ld      a, (gk_fidx)
        ld      l, a
        ld      h, 0
        ld      de, fret_stid
        add     hl, de
        ld      a, (gk_stid)
        ld      (hl), a                 ; struct* return stid
        ; store ret + nargs (checking an earlier prototype)
        ld      hl, (gk_fptr)
        ld      de, 18
        add     hl, de
        ld      a, (gk_type)
        ld      (hl), a                 ; ret type
        inc     hl
        ld      a, (gk_nargs)
        ld      (hl), a                 ; nargs
        call    lex_tok
        cp      ';'
        jr      z, p1f_proto
        cp      '{'
        jp      z, p1f_body
        ; K&R declarations: type [*] name (, [*] name)* ;
        ; repeated until '{'
p1f_kr:
        ld      a, 2
        ld      (ts_mode), a
        call    parse_typespec
        ld      (gk_ptype), a
        ld      a, (ts_arr)
        or      a
        jr      z, p1f_kr2
        ld      a, (gk_ptype)
        call    star_type
        ld      (gk_ptype), a
p1f_kr2:
        ld      a, (gk_ptype)
        ld      (gk_kbase), a
p1f_klp:
        ld      a, (tok)
        cp      '*'
        jr      nz, p1f_kchk
        ld      a, (ts_arr)
        or      a
        jp      nz, p1_type_err
        ld      a, (gk_ptype)
        call    star_type
        ld      (gk_ptype), a
        call    lex
        jr      p1f_klp
p1f_kchk:
        ld      a, (gk_ptype)
        cp      6
        jp      z, p1_type_err
        cp      2
        jp      z, p1_type_err
p1f_kn:
        ld      a, (tok)
        cp      T_IDENT
        jp      nz, p1_syn
        call    kr_assign               ; type -> ptypes[name]
        call    lex
        cp      ','
        jr      nz, p1f_kend
        call    lex
        ld      a, (gk_kbase)
        ld      (gk_ptype), a           ; pointer part resets
        jr      p1f_klp
p1f_kend:
        cp      ';'
        jp      nz, p1_syn
        call    lex_tok
        cp      '{'
        jr      z, p1f_body
        jr      p1f_kr
p1f_proto:
        ; linkage merge for a declaration (fdef bits:
        ; 1 defined, 2 static, 4 extern-undefined).
        ; static after extern is E_DUP; extern after
        ; static or after a definition keeps the
        ; existing linkage; plain/extern declarations
        ; of a defined function change nothing.
        call    fdef_ptr
        ld      a, (gk_link)
        cp      1
        jr      z, pfp_static
        cp      2
        jr      nz, pfp_done
        ld      a, (hl)
        and     3
        jr      nz, pfp_done
        ld      a, (hl)
        or      4
        ld      (hl), a
        jr      pfp_done
pfp_static:
        ld      a, (hl)
        bit     2, a
        jp      nz, p1_dup
        or      2
        ld      (hl), a
pfp_done:
IF DEFINED SCI_BUILD
        ; roadmap 141: a prototype records its range
        ; too; the definition, when it comes later in
        ; the file, overwrites it (last writer wins).
        ld      a, (rng_on)
        or      a
        call    nz, OVL_RNG_FREC_IF
ENDIF
        jp         lex
p1f_body:
        ; a second definition is an error.  A static
        ; definition after an extern declaration is
        ; E_DUP; an extern definition is a public
        ; definition (as in C); a plain definition
        ; after a static declaration stays static.
        call    fdef_ptr
        bit     0, a
        jp      nz, p1_dup
        ld      a, (gk_link)
        cp      1
        jr      nz, pfb_def
        ld      a, (hl)
        bit     2, a
        jp      nz, p1_dup
        or      3
        ld      (hl), a
        jr      pfb_skip
pfb_def:
        ld      a, (hl)
        and     2
        or      1
        ld      (hl), a
pfb_skip:
        ; skip the body by brace counting (the depth
        ; lives in memory: lex clobbers all registers)
        ld      a, 1
        ld      (p1_depth), a
p1f_sk:
        call    lex_tok
        or      a
        jp      z, p1_syn               ; EOF inside function
        cp      '{'
        jr      z, p1f_ski
        cp      '}'
        jr      z, p1f_skd
        jr      p1f_sk
p1f_ski:
        ld      a, (p1_depth)
        inc     a
        ld      (p1_depth), a
        jr      p1f_sk
p1f_skd:
        ld      a, (p1_depth)
        dec     a
        ld      (p1_depth), a
        jr      nz, p1f_sk
IF DEFINED SCI_BUILD
        ; roadmap 141: (tok_start) is the closing '}'
        ; token's start; the overlay closes the range.
        ld      a, (rng_on)
        or      a
        call    nz, OVL_RNG_FREC
ENDIF
        jp         lex                     ; past '}'

; fdef_ptr: HL = &fdef[gk_fidx], A = its linkage bits.
fdef_ptr:
        ld      a, (gk_fidx)
        ld      l, a
        ld      h, 0
        ld      de, fdef
        add     hl, de
        ld      a, (hl)
        ret

; kr_assign: namebuf names a K&R parameter; set its
; ptypes entry to (gk_ptype). Unknown name is E_UNDEF.
kr_assign:
        ld      hl, pnames
        ld      a, (gk_nargs)
        or      a
        jr      z, ka_undef
        ld      b, a
        ld      c, 0                    ; index
ka_lp:
        push    hl
        push    bc
        call    name_eq
        jr      z, ka_yes
        pop     bc
        pop     hl
        ld      de, 16
        add     hl, de
        inc     c
        djnz    ka_lp
ka_undef:
        ld      a, E_UNDEF
        jp      err
ka_yes:
        pop     bc
        pop     hl
        ld      hl, (gk_fptr)
        ld      de, 20
        add     hl, de
        ld      e, c
        ld      d, 0
        add     hl, de
        ld      a, (gk_ptype)
        ld      (hl), a
        ret

; ---------------------------------------------------------------
; parse_program (measure and emit passes): the same
; top-level walk as pass 1; globals are consumed, each
; function is compiled by parse_function.
; ---------------------------------------------------------------
parse_program:
        call    src_rewind
        ld      hl, 0
        ld      (label_cnt), hl
        ld      (litcur), hl
        ld      hl, (rt_stub)
        ld      (epc), hl
        ; the used mask is reset only in the measure pass:
        ; layout closes it over dependencies, and the emit
        ; pass (and emit_library) must see the closed set.
        ld      a, (pass)
        cp      1
        jr      nz, pp_nrs
        xor     a
        ld      hl, used_mask
        ld      b, 6
pp_umclr:
        ld      (hl), a
        inc     hl
        djnz    pp_umclr
pp_nrs:
        xor     a
        ld      (st_anon_want), a
        ld      (loopdep), a
        ld      h, a
        ld      l, a
        ld      (fsv_sp), hl            ; for-capture stack
                                        ; offset (scratch;
                                        ; 2026-12-24)
        call    lex
        call    emit_rtentry
pp_lp:
        ld      a, (tok)
        or      a
        ret     z                       ; EOF
        call    p2_item
        jr      pp_lp

syn_err:
        ld      a, E_SYNTAX
        jp      err
type_err:
        ld      a, E_TYPE
        jp      err

; ---------------------------------------------------------------
; parse_function: compile one function. On entry the
; current token is '(' and (gk_type) is the declared
; return type; pass 1 registered the signature, which is
; authoritative for parameter types and the frame size.
; ---------------------------------------------------------------
parse_function:
        call    find_func
        ld      a, E_UNDEF
        jp      c, err
        ld      (cfun_ptr), hl
        ; return type from the entry (+18)
        ld      de, 18
        add     hl, de
        ld      a, (hl)
        ld      (cfun_ret), a
        inc     hl
        ld      a, (hl)
        ld      (cfun_nargs), a
        ; a prototype records nothing: its address
        ; field keeps the fake extern address (OBJ) or
        ; the definition's address (prototype after
        ; definition), never the current epc.
        ld      a, (find_i)
        ld      l, a
        ld      h, 0
        ld      de, fdef
        add     hl, de
        ld      a, (hl)
        and     1
        jr      z, pf_norec
        ; record the function address: ORIGIN + epc
        ld      hl, (cfun_ptr)
        ld      de, 16
        add     hl, de
        ld      de, (epc)
        push    hl
        ld      hl, ORIGIN
        add     hl, de
        ex      de, hl
        pop     hl
        call    st_de_hl
        ; record where this function's literals begin
        ld      hl, (cfun_ptr)
        ld      de, 30
        add     hl, de
        ld      de, (litcur)
        call    st_de_hl
pf_norec:
        ; locals: none yet; frame accumulator zero
        xor     a
        ld      (lcount), a
        ld      (blkdep), a              ; scratch cell:
                                        ; never assume zero
                                        ; (2026-12-24: garbage
                                        ; blkdep made every
                                        ; guest compile E6)
        ld      (cur_bdepth), a
        ld      hl, 0
        ld      (pf_cum), hl
        ; ---- parameters ----
        call    lex                     ; first param token
        xor     a
        ld      (pf_idx), a
        ld      a, (tok)
        cp      ')'
        jp      z, pf_pdone
        cp      K_VOID
        jr      nz, pf_plp
        call    lex_tok
        cp      ')'
        jp      z, pf_pdone
        cp      '*'
        jp      nz, syn_err
        ld      a, 0ffh                 ; void* parameter
        ld      (al_stid), a
        xor     a
        ld      (ts_arr), a
        jr      pf_pstar
pf_plp:
        ; one parameter: [type] [*] name, or a K&R name.
        ; The TYPE always comes from ftab ptypes[idx];
        ; the stid comes from the type specifier here.
        ld      a, 0ffh
        ld      (al_stid), a
        ld      a, (tok)
        cp      T_IDENT
        jr      nz, pf_ptype
        call    td_is_name
        jr      nz, pf_pname            ; K&R name
pf_ptype:
        ld      a, 2
        ld      (ts_mode), a
        call    parse_typespec
        ld      a, (ts_stid)
        ld      (al_stid), a
pf_pstar:
        ld      a, (tok)
        cp      '*'
        jr      nz, pf_pname
        ld      a, (ts_arr)
        or      a
        jp      nz, type_err
        call    lex
        jr      pf_pstar
pf_pname:
        ld      a, (tok)
        cp      T_IDENT
        jp      nz, syn_err
        ; type = ptypes[pf_idx]
        ld      hl, (cfun_ptr)
        ld      de, 20
        add     hl, de
        ld      a, (pf_idx)
        ld      e, a
        ld      d, 0
        add     hl, de
        ld      a, (hl)
        ld      (al_type), a
        ; disp = 4 + 2*idx (CC layout: arg1 at IY+4)
        ld      a, (pf_idx)
        add     a, a
        add     a, 4
        ld      e, a
        ld      d, 0
        ld      (al_disp), de
        ld      a, 1
        ld      (al_param), a
        xor     a
        ld      (al_arr), a
        ld      hl, 1
        ld      (al_elems), hl
        call    add_local
        ld      a, (pf_idx)
        inc     a
        ld      (pf_idx), a
        call    lex
        cp      '['                     ; array parameter:
        jr      nz, pf_pcomma           ; decays to pointer
        call    lex_tok
        cp      T_NUM
        jr      nz, pf_parr2
        call    lex
pf_parr2:
        ld      a, ']'
        call    expect
        ld      a, (tok)
pf_pcomma:
        cp      ','
        jr      nz, pf_pend
        call    lex
        jp      pf_plp
pf_pend:
        cp      ')'
        jp      nz, syn_err
pf_pdone:
        ld      a, (pf_idx)
        ld      hl, cfun_nargs
        cp      (hl)
        jp      nz, pf_args_err
        call    lex_tok
        cp      '{'
        jr      z, pf_body
        cp      ';'
        jr      z, pf_proto             ; prototype: no code
        ; K&R declarations: consume until '{'
pf_kr:
        ld      a, 2
        ld      (ts_mode), a
        call    parse_typespec
        ld      a, (ts_stid)
        ld      (gk_stid), a
pf_krlp:
        ld      a, (tok)
        cp      '*'
        jr      nz, pf_krn
        ld      a, (ts_arr)
        or      a
        jp      nz, type_err
        call    lex
        jr      pf_krlp
pf_krn:
        ld      a, (tok)
        cp      T_IDENT
        jp      nz, syn_err
        call    find_local              ; apply the stid
        jr      c, pf_krn2
        ld      de, 21
        add     hl, de
        ld      a, (gk_stid)
        ld      (hl), a
pf_krn2:
        call    lex
        cp      ','
        jr      nz, pf_krend
        call    lex
        jr      pf_krlp
pf_krend:
        cp      ';'
        jp      nz, syn_err
        call    lex_tok
        cp      '{'
        jr      z, pf_body
        jr      pf_kr
pf_proto:
        jp         lex
pf_body:
        ; frame size: the emit pass uses the value the
        ; measure pass stored at +28; the measure pass
        ; emits a placeholder (byte counts are identical).
        ld      hl, (cfun_ptr)
        ld      de, 28
        add     hl, de
        call    ld_de_hl
        ld      (pf_frame), de
        ; prologue: CALL enter / DW frame (the helpers
        ; sit after the runtime entry; see emit_rtentry)
        ld      a, 0cdh                 ; CALL enter
        call    e_b
        ld      hl, (rt_help)
        call    e_wm
        ld      hl, (pf_frame)
        call    e_w
        ; body block
        call    new_label
        ld      (retlab), hl
        call    parse_block
        ; measure pass: store the final frame size
        ld      a, (pass)
        cp      1
        jr      nz, pf_epi2
        ld      hl, (cfun_ptr)
        ld      de, 28
        add     hl, de
        ld      de, (pf_cum)
        call    st_de_hl
pf_epi2:
        ld      hl, (retlab)
        call    def_label
        ; epilogue: JP leave (enter + 24)
        ld      a, 0c3h                 ; JP leave
        call    e_b
        ld      hl, (rt_help)
        ld      de, 24
        add     hl, de
        jp      e_wm
pf_args_err:
        ld      a, E_ARGS
        jp      err

; add_local: register namebuf as a local. (al_type),
; (al_param), (al_arr), (al_elems) describe it; for
; parameters (al_disp) is preset, for locals the
; displacement is allocated from (pf_cum).
add_local:
        call    td_is_name
        jp      z, p1_dup               ; typedef name reuse
        call    find_local
        jp      nc, p1_dup              ; no shadowing at all
        ld      a, (lcount)
        cp      LMAX
        jp      nc, p1_big
        call    ltab_ptr
        ld      (al_ep), hl
        call    copy_name
        ; displacement
        ld      a, (al_param)
        or      a
        jr      nz, al_pd
        ld      a, (al_stid)
        ld      (cur_stid), a
        ld      a, (al_type)
        call    type_size2              ; HL = element size
        ex      de, hl                  ; DE = element size
        ld      a, (al_arr)
        or      a
        jr      z, al_alc
        ld      hl, (al_elems)
        call    mul_hl_de
        ex      de, hl                  ; DE = byte size
al_alc:
        ld      hl, (pf_cum)
        add     hl, de
        ld      (pf_cum), hl            ; HL = new cum
        xor     a
        sub     l
        ld      e, a
        ld      a, 0
        sbc     a, h
        ld      d, a                    ; DE = -cum
        jr      al_st
al_pd:
        ld      de, (al_disp)
al_st:
        ld      hl, (al_ep)
        ld      bc, 16
        add     hl, bc                  ; +16
        call    st_de_hl
        inc     hl
        ld      a, (al_type)
        ld      (hl), a                 ; +18 type
        inc     hl
        ld      a, (cur_bdepth)
        ld      b, a
        ld      a, (al_param)
        or      a
        jr      z, al_dep
        ld      a, b
        or      080h                     ; isparam in bit 7
        ld      b, a
al_dep:
        ld      (hl), b                 ; +19 depth|isparam
        inc     hl
        ld      a, (al_arr)
        ld      (hl), a                 ; +20 kind
        inc     hl
        ld      a, (al_stid)
        ld      (hl), a                 ; +21 stid
        inc     hl
        ld      de, (al_elems)
        call    st_de_hl
        ld      a, (lcount)
        inc     a
        ld      (lcount), a
        ret

; ---------------------------------------------------------------
; Blocks and statements.
; Label registers lb1..lb6 are per-statement scratch:
; nested statements clobber them, so every handler that
; uses them saves them on entry and restores on exit.
; (Same pattern as TinyBASIC.)
; ---------------------------------------------------------------
lb_save:
        pop     hl                      ; return address (live
        ld      (lbs_ret), hl           ; only inside lb_save)
        ld      hl, lb1
        ld      b, 6
lbs_lp:
        call    ld_de_hl
        inc     hl
        push    de
        djnz    lbs_lp
        ld      hl, (lbs_ret)
        push    hl                      ; return address on top
        ret
lb_restore:
        ; the stack holds lb6..lb1 (lb6 on top) with the
        ; statement routine's return address beneath them
        ; (lb_save left its own return address on top for
        ; its ret, and the routine's calls balanced out).
        ld      hl, lb1 + 11
        ld      b, 6
lbr_lp:
        pop     de
        ld      (hl), d
        dec     hl
        ld      (hl), e
        dec     hl
        djnz    lbr_lp
        ret

; expect: A = token that must be current; then advance.
expect:
        ld      hl, tok
        cp      (hl)
        jp      nz, syn_err
        jp         lex

; e_jz: emit "LD A,H / OR L / JP Z, label HL".
e_jz:
        push    hl
        ld      hl, sq_jz
        ld      b, 3
        call    e_seq
        pop     hl
        call    label_addr
        jp      e_wm
sq_jz:
        db      07ch, 0b5h, 0cah

; e_jnz: emit "LD A,H / OR L / JP NZ, label HL".
e_jnz:
        push    hl
        ld      hl, sq_jnz
        ld      b, 3
        call    e_seq
        pop     hl
        call    label_addr
        jp      e_wm
sq_jnz:
        db      07ch, 0b5h, 0c2h

; e_jp: emit "JP label HL".
e_jp:
        push    hl
        ld      a, 0c3h
        call    e_b
        pop     hl
        call    label_addr
        jp      e_wm

; push_loop: break label in HL, continue label in DE.
push_loop:
        ld      a, (loopdep)
        cp      8
        jp      nc, p1_big
        push    hl                      ; break
        push    de                      ; cont
        add     a, a
        add     a, a                    ; *4
        ld      e, a
        ld      d, 0
        ld      hl, loopstk
        add     hl, de                  ; HL = &entry
        pop     de                      ; cont
        pop     bc                      ; break in BC
        ld      (hl), c
        inc     hl
        ld      (hl), b
        inc     hl
        call    st_de_hl
        ld      a, (loopdep)
        inc     a
        ld      (loopdep), a
        ret

; pop_loop: drop the innermost loop context.
pop_loop:
        ld      a, (loopdep)
        dec     a
        ld      (loopdep), a
        ret

; loop_break: HL = the innermost break label.
loop_break:
        ld      a, (loopdep)
        dec     a
        add     a, a
        add     a, a
        ld      e, a
        ld      d, 0
        ld      hl, loopstk
        add     hl, de
        call    ld_de_hl
        ex      de, hl
        ret

; loop_cont: HL = the innermost continue label.
loop_cont:
        ld      a, (loopdep)
        dec     a
        add     a, a
        add     a, a
        ld      e, a
        ld      d, 0
        ld      hl, loopstk
        add     hl, de
        inc     hl
        inc     hl
        call    ld_de_hl
        ex      de, hl
        ret

; ---------------------------------------------------------------
; parse_block: the current token is '{'. Declarations may
; appear at the head of the block (and, as in C99, before
; any statement of the block -- here: anywhere before the
; closing brace, since each is registered as it is met);
; locals are function-scoped (no shadowing).
; ---------------------------------------------------------------
parse_block:
        ld      a, (blkdep)
        cp      8
        jp      nc, p1_big
        ld      hl, blkstk
        ld      e, a
        ld      d, 0
        add     hl, de
        ld      a, (lcount)
        ld      (hl), a                 ; save lcount
        ld      a, (blkdep)
        inc     a
        ld      (blkdep), a
        ld      a, (cur_bdepth)
        inc     a
        ld      (cur_bdepth), a
        call    lex                     ; past '{'
pb_lp:
        ld      a, (tok)
        cp      '}'
        jr      z, pb_done
        or      a
        jp      z, syn_err              ; EOF inside block
        sub     K_STATIC
        cp      2
        jr      c, pb_link              ; static/extern local
        call    td_is_type              ; type/typedef start?
        jr      z, pb_decl
        call    parse_stmt
        jr      pb_lp
pb_decl:
        call    parse_local_decl
        jr      pb_lp
pb_link:
        ; local static/extern are not supported: locals
        ; are frame displacements with no persistent
        ; storage or lifetime machinery (static), and
        ; an extern local would need a second symbol
        ; resolution path for no gain over a file-scope
        ; extern declaration.  Explicit E_TYPE.
        ld      a, E_TYPE
        jp      err
pb_done:
        call    lex                     ; past '}'
        ld      a, (cur_bdepth)
        dec     a
        ld      (cur_bdepth), a
        ld      a, (blkdep)
        dec     a
        ld      (blkdep), a
        ld      hl, blkstk
        ld      e, a
        ld      d, 0
        add     hl, de
        ld      a, (hl)
        ld      (lcount), a             ; restore lcount
        ret

; ---------------------------------------------------------------
; parse_stmt: the current token starts a statement.
; ---------------------------------------------------------------
parse_stmt:
        ld      a, (tok)
        cp      '{'
        jr      z, parse_block
        cp      K_IF
        jr      z, st_if
        cp      K_WHILE
        jr      z, st_while
        cp      K_DO
        jp      z, st_do
        cp      K_FOR
        jp      z, st_for
        cp      K_BREAK
        jp      z, st_break
        cp      K_CONTINUE
        jp      z, st_continue
        cp      K_RETURN
        jp      z, st_return
        cp      ';'
        jr      z, st_empty
        call    td_is_type              ; declaration statement
        jp      z, parse_local_decl
        jp      st_expr
st_empty:
        jp         lex

st_if:
        call    lb_save
        call    lex                     ; '('
        ld      a, '('
        call    expect
        call    parse_expr
        call    lv_chk
        ld      a, ')'
        call    expect
        call    new_label
        ld      (lb1), hl               ; else label
        call    new_label
        ld      (lb2), hl               ; end label
        ld      hl, (lb1)
        call    e_jz
        call    parse_stmt
        ld      a, (tok)
        cp      K_ELSE
        jr      nz, si_noelse
        call    lex
        ld      hl, (lb2)
        call    e_jp
        ld      hl, (lb1)
        call    def_label
        call    parse_stmt
        ld      hl, (lb2)
        call    def_label
        jp      lb_restore
si_noelse:
        ld      hl, (lb1)
        call    def_label
        jp      lb_restore

st_while:
        call    lb_save
        call    new_label
        ld      (lb1), hl               ; top
        call    new_label
        ld      (lb2), hl               ; end
        ld      hl, (lb1)
        call    def_label
        call    lex                     ; '('
        ld      a, '('
        call    expect
        call    parse_expr
        call    lv_load
        ld      a, ')'
        call    expect
        ld      hl, (lb2)
        call    e_jz
        ld      hl, (lb2)
        ld      de, (lb1)
        call    push_loop               ; break=end, cont=top
        call    parse_stmt
        call    pop_loop
        ld      hl, (lb1)
        call    e_jp
        ld      hl, (lb2)
        call    def_label
        jp      lb_restore

st_do:
        call    lb_save
        call    new_label
        ld      (lb1), hl               ; top
        call    new_label
        ld      (lb2), hl               ; cond
        call    new_label
        ld      (lb3), hl               ; end
        ld      hl, (lb1)
        call    def_label
        call    lex                     ; past DO
        ld      hl, (lb3)
        ld      de, (lb2)
        call    push_loop               ; break=end, cont=cond
        call    parse_stmt
        call    pop_loop
        ld      a, K_WHILE
        call    expect
        ld      a, '('
        call    expect
        ld      hl, (lb2)
        call    def_label
        call    parse_expr
        call    lv_load
        ld      a, ')'
        call    expect
        ld      a, ';'
        call    expect
        ld      hl, (lb1)
        call    e_jnz
        ld      hl, (lb3)
        call    def_label
        jp      lb_restore

st_for:
        call    lb_save
        call    new_label
        ld      (lb1), hl               ; top (condition)
        call    new_label
        ld      (lb2), hl               ; increment
        call    new_label
        ld      (lb3), hl               ; end
        call    lex                     ; '('
        ld      a, '('
        call    expect
        ld      a, (tok)
        cp      ';'
        jr      z, sf_noinit
        call    parse_expr              ; init
        call    lv_load
sf_noinit:
        ld      a, ';'
        call    expect
        ld      hl, (lb1)
        call    def_label
        ld      a, (tok)
        cp      ';'
        jr      z, sf_nocond
        call    parse_expr              ; condition
        call    lv_chk
        ld      hl, (lb3)
        call    e_jz
sf_nocond:
        ; the current token must be the ';' after the
        ; condition. Do NOT lex here: ';' is a single-
        ; char token with no lookahead, so the raw
        ; stream sits right after it, at the increment.
        ld      a, (tok)
        cp      ';'
        jp      nz, syn_err
        ; Capture the increment's raw source bytes into
        ; FORBUF (paren/quote aware), consuming the ')'.
        ; After the body, the captured text plus a ')'
        ; is pushed as a macro expansion segment and the
        ; increment is parsed from it; the file reader is
        ; already positioned past the real ')'.
        call    cap_incr
        ; a nested for in the body would overwrite
        ; FORBUF with its own capture: stack ours away
        ; until the body is parsed
        call    fsv_push
        call    lex                     ; body's first token
        ld      hl, (lb3)
        ld      de, (lb2)
        call    push_loop               ; break=end, cont=incr
        call    parse_stmt              ; body
        call    pop_loop
        call    fsv_pop                 ; our capture back
        ; The body's parse has already lexed the first
        ; token of the NEXT statement (the parser always
        ; holds one token of lookahead). The segment
        ; re-parse below would discard it, so save the
        ; whole pending-token state first and restore it
        ; at sf_noincr instead of lexing there.
        call    toksave
        ; push FORBUF (+ ')') as an expansion segment
        ld      hl, forbuf
        ld      (pp_ptr), hl
        ld      hl, (cap_len)
        inc     hl                      ; room for the ')'
        ld      (pp_len), hl
        call    exp_push
        ld      hl, (lb2)
        call    def_label
        call    lex_tok
        cp      ')'
        jr      z, sf_noincr
        call    parse_expr              ; the increment
        call    lv_load
sf_noincr:
        ld      a, (tok)
        cp      ')'
        jp      nz, syn_err
        call    tokrestore              ; the saved token
        ld      hl, (lb1)
        call    e_jp
        ld      hl, (lb3)
        call    def_label
        jp      lb_restore

; cap_incr: copy raw source bytes (via rd_raw) into
; FORBUF until the ')' that closes the for-header at
; paren depth 0; that ')' is consumed but not stored.
; A ')' byte is appended at forbuf + (cap_len) by the
; caller through (pp_len); here (cap_len) counts only
; the captured bytes. String/char literals and nested
; parens are tracked so a ')' inside them is copied.
; FORBUF is 192 bytes in the scratch page; a longer
; increment is E_BIG.
cap_incr:
        ld      hl, 0
        ld      (cap_len), hl
        xor     a
        ld      (cap_dep), a
        ld      (cap_str), a
        ld      (cap_chr), a
        ld      (cap_esc), a
ci_lp:
        call    rd_raw
        cp      01ah
        jp      z, syn_err              ; EOF in for-header
        ld      (cap_c), a
        ld      a, (cap_esc)
        or      a
        jr      z, ci_nesc
        xor     a
        ld      (cap_esc), a
        jr      ci_store
ci_nesc:
        ld      a, (cap_str)
        or      a
        jr      z, ci_nstr
        ld      a, (cap_c)
        cp      '\'
        jr      z, ci_esc1
        cp      '"'
        jr      nz, ci_store
        xor     a
        ld      (cap_str), a
        jr      ci_store
ci_nstr:
        ld      a, (cap_chr)
        or      a
        jr      z, ci_nchr
        ld      a, (cap_c)
        cp      '\'
        jr      z, ci_esc1
        cp      027h
        jr      nz, ci_store
        xor     a
        ld      (cap_chr), a
        jr      ci_store
ci_esc1:
        ld      a, 1
        ld      (cap_esc), a
        jr      ci_store
ci_nchr:
        ld      a, (cap_c)
        cp      '"'
        jr      z, ci_str1
        cp      027h
        jr      z, ci_chr1
        cp      '('
        jr      z, ci_op
        cp      ')'
        jr      z, ci_cl
        jr      ci_store
ci_str1:
        ld      a, 1
        ld      (cap_str), a
        jr      ci_store
ci_chr1:
        ld      a, 1
        ld      (cap_chr), a
        jr      ci_store
ci_op:
        ld      a, (cap_dep)
        inc     a
        ld      (cap_dep), a
        jr      ci_store
ci_cl:
        ld      a, (cap_dep)
        or      a
        jr      z, ci_done              ; the header's ')'
        dec     a
        ld      (cap_dep), a
ci_store:
        ld      hl, (cap_len)
        ld      a, h
        or      a
        jp      nz, p1_big
        ld      a, l
        cp      191
        jp      nc, p1_big
        ld      de, forbuf
        add     hl, de
        ld      a, (cap_c)
        ld      (hl), a
        ld      hl, (cap_len)
        inc     hl
        ld      (cap_len), hl
        jp      ci_lp
ci_done:
        ; append the synthetic ')' the re-parse expects
        ld      hl, (cap_len)
        ld      de, forbuf
        add     hl, de
        ld      (hl), ')'
        ret

; fsv_push / fsv_pop: stack the current for-capture
; (cap_len + FORBUF[0..cap_len], the appended ')'
; included) in the capture stack at capstk (0d000h,
; 512 bytes below MACEXP; the relocation bitmap ends
; by 0cfc0h at the largest body, so this is free).
; Entry: [cap_len(2)][bytes][total(2)], total =
; cap_len + 5. Overflow is E_BIG.
fsv_push:
        ld      hl, (cap_len)
        ld      de, 5
        add     hl, de                  ; HL = total
        ld      (fsv_len), hl
        ld      de, (fsv_sp)
        add     hl, de
        ld      a, h
        cp      1
        jp      nc, p1_big              ; > 256 bytes
        ld      (fsv_sp), hl
        ld      hl, capstk
        add     hl, de                  ; HL = entry start
        ld      de, (cap_len)
        call    st_de_hl
        inc     hl
        ex      de, hl
        ld      hl, forbuf
        ld      bc, (cap_len)
        inc     bc                      ; + the ')'
        ldir
        ex      de, hl
        ld      de, (fsv_len)
        jp      st_de_hl
fsv_pop:
        ; (fsv_sp) is an OFFSET into capstk, not a
        ; pointer: form the absolute entry-end first
        ld      hl, (fsv_sp)
        ld      de, capstk
        add     hl, de                  ; HL = entry end
        dec     hl
        ld      d, (hl)                 ; total, high byte
        dec     hl
        ld      e, (hl)                 ; total, low byte
        inc     hl
        inc     hl                      ; HL = entry end
        or      a
        sbc     hl, de                  ; HL = entry start
        push    hl
        ld      de, capstk
        or      a
        sbc     hl, de                  ; HL = entry offset
        ld      (fsv_sp), hl
        pop     hl                      ; HL = entry start
        call    ld_de_hl
        ld      (cap_len), de
        inc     hl                      ; HL = the bytes
        ld      de, forbuf
        ld      bc, (cap_len)
        inc     bc                      ; + the ')'
        ldir
        ret

; toksave / tokrestore: copy the pending-token state
; to / from the save area at 07f40h (free scratch after
; pnames). The state is the contiguous BSS span from
; pb_valid through strbuf (pb_valid, pb_ch stack,
; lx_bol, tok, tokval, tokslen, namebuf, strbuf = 98
; bytes); lx_bol rides along harmlessly. (savname, a
; dead 16-byte slot in the middle of the span, was
; removed in roadmap 123; the count fell 104 -> 88,
; then the pushback stack grew it to 98.)
; Used by st_for around the increment re-parse.
toksave:
        ld      hl, pb_valid
        ld      de, toksav
        ld      bc, 98
        ldir
        ; the saved pushback belongs to the token stream
        ; after the re-parse; the segment parse must
        ; start with a clean pushback
        xor     a
        ld      (pb_valid), a
        ret
tokrestore:
        ld      hl, toksav
        ld      de, pb_valid
        ld      bc, 98
        ldir
        ret

st_break:
        ld      a, (loopdep)
        or      a
        jr      z, st_looperr
        call    loop_break
        call    e_jp
        call    lex
        ld      a, ';'
        jp      expect
st_continue:
        ld      a, (loopdep)
        or      a
        jr      z, st_looperr
        call    loop_cont
        call    e_jp
        call    lex
        ld      a, ';'
        jp      expect
st_looperr:
        ld      a, E_LOOP
        jp      err

st_return:
        call    lex_tok
        cp      ';'
        jr      z, sr_jp                ; bare return: jump
                                        ; to the epilogue too
                                        ; (was sr_done, which
                                        ; emitted no code and
                                        ; fell through)
        ld      a, (cfun_ret)
        cp      2
        jp      z, type_err             ; value in void func
        call    parse_expr
        call    lv_load
        ld      a, (exprt)
        cp      6
        jr      nz, sr_chk
        ld      a, (cfun_ret)
        cp      7
        jp      nz, type_err            ; struct value return
        jr      sr_jp                   ; address as struct*
sr_chk:
        call    chk_val
        ld      a, (cfun_ret)
        cp      1
        jr      nz, sr_jp               ; not char: keep HL
        ld      a, (exprt)
        cp      1
        jr      z, sr_jp                ; already char (H=0)
        ld      hl, sq_ldh0             ; truncate: LD H, 0
        ld      b, 2
        call    e_seq
sr_jp:
        ld      hl, (retlab)
        call    e_jp
sr_done:
        ld      a, ';'
        jp      expect

st_expr:
        call    parse_expr
        call    lv_load
        ld      a, ';'
        jp      expect

; ---------------------------------------------------------------
; Expressions. Values are computed into HL; (exprt) is
; the result type (C type codes). Binary operators
; evaluate the left side, PUSH it, evaluate the right
; side, POP DE, and combine (DE = left, HL = right).
;
; Lvalues: a designator (variable, array subscript, *p)
; is parsed in "address mode": the emitted code computes
; the ADDRESS in HL, and (lv_valid) = 1 with (lv_type)
; the element type and (lv_isarray) marking an array
; designator (whose address is its base). lv_load turns
; an lvalue into its value (for arrays: decay to a
; pointer, no code). Every consumer of a value calls
; lv_load first; assignment and ++/-- use the address
; form directly.
; ---------------------------------------------------------------

; chk_val: a void or struct value used as a scalar
; is E_TYPE (struct assignment handles its own RHS).
; Size wrappers (2026-12-24, CC calling-convention
; work): the base binary sits at the gtab cap, so the
; most repeated instruction sequences in this
; file are factored into calls.  Each wrapper is
; register- and flag-identical to the sequence it
; replaces; the only cost is one return address of
; stack at the call site.
lv_chk:
        call    lv_load
        jr      chk_val
lex_tok:
        call    lex
        ld      a, (tok)
        ret
e_pushhl:
        ld      a, 0e5h                 ; PUSH HL
        jp      e_b
e_ldhl:
        ld      a, 021h                 ; LD HL, imm16
        jp      e_b
exprt_isptr:
        ld      a, (exprt)
        jp      is_ptr
ld_de_hl:
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ret
st_de_hl:
        ld      (hl), e
        inc     hl
        ld      (hl), d
        ret

chk_val:
        ld      a, (exprt)
        cp      2
        jp      z, type_err
        cp      6
        ret     nz
        jp      type_err

; lv_load: if (lv_valid), emit the load through HL (or
; decay an array to a pointer). Sets (exprt).
lv_load:
        ld      a, (lv_valid)
        or      a
        ret     z
        xor     a
        ld      (lv_valid), a
        ld      a, (lv_isarray)
        or      a
        jr      nz, ll_decay
        ld      a, (lv_stid)
        ld      (expr_stid), a
        ld      a, (lv_type)
        ld      (exprt), a
        cp      6
        ret     z                       ; struct: address is
                                        ; the value
        cp      1
        jr      z, ll_c
        ld      hl, sq_ldw              ; LD E,(HL)/INC/LD D/EX
        ld      b, 4
        jp      e_seq
ll_c:
        ld      hl, sq_ldb              ; LD L,(HL)/LD H,0
        ld      b, 3
        jp      e_seq
ll_decay:
        xor     a
        ld      (lv_isarray), a
        ld      a, (lv_stid)
        ld      (expr_stid), a
        ld      a, (lv_type)
        call    star_type               ; pointer to element
        ld      (exprt), a
        ret
sq_ldw: db      05eh, 023h, 056h, 0ebh
sq_ldb: db      06eh, 026h, 0

; lv_store_de: emit a store of HL through the address in
; DE, at the element size of (lv_type). HL is preserved
; (it is the assignment's result value).
lv_store_de:
        ld      a, (lv_type)
        cp      6
        jp      z, type_err             ; struct: copy path
        cp      1
        jr      z, lsd_c
        ld      a, 07dh                 ; LD A, L
        call    e_b
        ld      a, 012h                 ; LD (DE), A
        call    e_b
        ld      a, 013h                 ; INC DE
        call    e_b
        ld      a, 07ch                 ; LD A, H
        call    e_b
        ld      a, 012h                 ; LD (DE), A
        jp      e_b
lsd_c:
        ld      a, 07dh                 ; LD A, L
        call    e_b
        ld      a, 012h                 ; LD (DE), A
        jp      e_b

; lv_step: emit INC/DEC of HL by the step for (lv_type):
; int* steps by 2, struct* by the struct size, else 1.
; A = 0: increment, A = 1: decrement.  DE is clobbered
; in the emitted code for the struct* form.
lv_step:
        ld      (pre_dec), a
        ld      a, (lv_type)
        cp      6
        jp      z, type_err             ; struct ++/--
        cp      3
        jr      z, lvs_big
        cp      7
        jr      z, lvs_big
        ld      a, (pre_dec)
        or      a
        ld      a, 023h                 ; INC HL
        jp      z, e_b
        ld      a, 02bh                 ; DEC HL
        jp      e_b
lvs_big:
        ld      a, (lv_stid)
        ld      (cur_stid), a
        ld      a, (lv_type)
        call    ptr_base
        call    type_size2              ; HL = step size
        ld      a, (pre_dec)
        or      a
        jr      z, lvs_pos
        ld      a, h
        cpl
        ld      h, a
        ld      a, l
        cpl
        ld      l, a
        inc     hl                      ; HL = -size
lvs_pos:
        push    hl
        ld      a, 011h                 ; LD DE, step
        call    e_b
        pop     hl
        call    e_w
        ld      a, 019h                 ; ADD HL, DE
        jp      e_b

; frag_q: carry set iff compiling an SCI interactive
; fragment (outbase_v is FRAGCODE, not ORIGIN).  Static
; symbols are invisible there; module compiles and SCC
; always run at ORIGIN.
frag_q:
        ld      a, (outbase_v + 1)
        cp      080h
        ret     z
        scf
        ret

; find_var2: resolve namebuf as a variable (locals first,
; then globals). On success: (lv_kind) 0 = local /
; 1 = global, (lv_disp) = IY displacement or IX offset,
; (lv_type), (lv_isarray); carry clear. Carry set if not
; found.
find_var2:
        call    find_local
        jr      nc, fv2_loc
        call    find_global
        ret     c
        ; global: HL = entry
        ld      de, 16
        add     hl, de
        call    ld_de_hl
        ld      (lv_disp), de
        inc     hl
        ld      a, (hl)                 ; type
        ld      (lv_type), a
        inc     hl
        ld      a, (hl)                 ; kind (array?)
        ld      (lv_isarray), a
        inc     hl
        call    ld_de_hl
        ld      (lv_elems), de
        inc     hl
        ld      a, (hl)                 ; stid
        ld      (lv_stid), a
        inc     hl
        ld      a, (hl)                 ; +23 linkage flags
        bit     1, a
        jr      nz, fv2_ext
        bit     0, a
        jr      z, fv2_def
        call    frag_q                  ; static: invisible
        jr      nc, fv2_def             ; to SCI fragments
        scf
        ret
fv2_def:
        ld      a, 1
        ld      (lv_kind), a
        or      a
        ret
fv2_ext:
        ; extern global reference: OBJ mode emits the
        ; fake address 0f000h + 24 + index (EXT/REL in
        ; the object); TOSR/SCI have no linker, so a
        ; referenced extern is E2 (an unused extern
        ; declaration is fine).  Pass 0 is the sizeof
        ; scan: unevaluated, no reference is made.
        ld      a, (obj_mode)
        or      a
        jr      nz, fv2_ext2
        ld      a, (pass)
        or      a
        jp      nz, pp_undef
fv2_ext2:
        ld      a, (find_i)
        add     a, 24
        ld      l, a
        ld      h, 0f0h
        ld      (lv_disp), hl
        ld      a, 2
        ld      (lv_kind), a
        or      a
        ret
fv2_loc:
        ld      de, 16
        add     hl, de
        call    ld_de_hl
        ld      (lv_disp), de
        inc     hl
        ld      a, (hl)                 ; type
        ld      (lv_type), a
        inc     hl                      ; +19 depth|isparam
        inc     hl                      ; +20 kind
        ld      a, (hl)
        ld      (lv_isarray), a
        inc     hl                      ; +21 stid
        ld      a, (hl)
        ld      (lv_stid), a
        inc     hl                      ; +22 elems
        call    ld_de_hl
        ld      (lv_elems), de
        xor     a
        ld      (lv_kind), a
        or      a
        ret

; emit_addr: emit code computing the address of the
; variable described by (lv_kind)/(lv_disp) into HL.
emit_addr:
        ld      a, (lv_kind)
        cp      2
        jr      z, ea_abs               ; extern: fake address
        or      a
        jr      z, ea_disp              ; local
        ld      a, (obj_mode)
        or      a
        jr      nz, ea_obj              ; OBJ defined global
ea_disp:
        call    e_ldhl
        ld      hl, (lv_disp)
        call    e_w
        ld      a, (lv_kind)
        or      a
        jr      nz, ea_g
        ld      hl, sq_iyde             ; PUSH IY/POP DE/ADD
        ld      b, 4
        jp      e_seq
ea_g:
        ld      hl, sq_ixde             ; PUSH IX/POP DE/ADD
        ld      b, 4
        jp      e_seq
ea_obj:
        ; OBJ globals live in the DATA tail, addressed
        ; absolutely (marked) so any module can reach
        ; its own and, via EXT, another module's.
        call    e_ldhl
        ld      hl, (obj_globase)
        ld      de, (lv_disp)
        add     hl, de
        ld      de, ORIGIN
        add     hl, de
        jp      e_wm
ea_abs:
        call    e_ldhl
        ld      hl, (lv_disp)
        jp      e_wm
sq_iyde: db     0fdh, 0e5h, 0d1h, 019h
sq_ixde: db     0ddh, 0e5h, 0d1h, 019h

; parse_expr: assignment level (the full expression).
parse_expr:
        jr      parse_assign

; parse_assign: conditional expression, then an optional
; assignment (right-associative).
parse_assign:
        call    parse_cond
        ld      a, (tok)
        cp      '='
        jr      z, pa_eq
        cp      T_AADD
        jr      nc, pa_comp             ; compound ops are
        ret                             ; AADD..ASHR (0aah+)
pa_eq:
        ld      a, (lv_valid)
        or      a
        jp      z, type_err
        ld      a, (lv_isarray)
        or      a
        jp      nz, type_err
        ld      a, (lv_type)
        ld      (asv_type), a
        ld      a, (lv_stid)
        ld      (asv_stid), a
        call    lex                     ; past '='
        call    e_pushhl
        call    parse_assign            ; right side
        call    lv_load
        ld      a, (asv_type)
        cp      6
        jp      z, pa_struct
        call    chk_val
        ld      a, 0d1h                 ; POP DE (address)
        call    e_b
        ld      a, (asv_type)
        ld      (lv_type), a
        call    lv_store_de
        ld      a, (asv_type)
        ld      (exprt), a
        xor     a
        ld      (lv_valid), a
        ret
pa_comp:
        cp      T_ASHR + 1
        ret     nc                      ; not an assignment
        ld      (asv_op), a
        ld      a, (lv_valid)
        or      a
        jp      z, type_err
        ld      a, (lv_isarray)
        or      a
        jp      nz, type_err
        ld      a, (lv_type)
        ld      (asv_type), a
        ld      a, (lv_stid)
        ld      (asv_stid), a
        ld      a, (asv_type)
        cp      6
        jp      z, type_err             ; struct compound
        call    is_ptr
        jr      nc, pac_ok              ; int/char target
        ; pointer target: only += and -=
        ld      a, (asv_op)
        cp      T_AADD
        jr      z, pac_ok
        cp      T_ASUB
        jp      nz, type_err
pac_ok:
        call    lex                     ; past the operator
        call    e_pushhl
        call    lv_load                 ; old value into HL
        call    e_pushhl
        call    parse_assign            ; right side
        call    lv_chk
        ; scale the right side for pointer += / -=
        ld      a, (asv_type)
        call    is_ptr
        jr      nc, pac_ns
        ld      a, (asv_stid)
        ld      (cur_stid), a
        ld      a, (asv_type)
        call    emit_scale_hl           ; HL *= elem size
pac_ns:
        ld      a, 0d1h                 ; POP DE (old value)
        call    e_b
        ld      a, (asv_op)
        call    asv_map                 ; A = binary op token
        ld      (emit_op_tok), a
        call    emit_op                 ; DE op HL -> HL
        ld      a, 0d1h                 ; POP DE (address)
        call    e_b
        ld      a, (asv_type)
        ld      (lv_type), a
        call    lv_store_de
        ld      a, (asv_type)
        ld      (exprt), a
        xor     a
        ld      (lv_valid), a
        ret

; asv_map: compound-assignment token in A -> binary op
; token in A.
asv_map:
        sub     T_AADD
        ld      hl, asv_tab
        ld      e, a
        ld      d, 0
        add     hl, de
        ld      a, (hl)
        ret
asv_tab:
        db      '+', '-', '*', '/', '%', '&', '|', '^'
        db      T_SHL, T_SHR

; parse_cond: ternary ?: over parse_lor.
parse_cond:
        call    parse_lor
        ld      a, (tok)
        cp      '?'
        ret     nz
        call    lb_save
        call    new_label
        ld      (lb1), hl               ; else label
        call    new_label
        ld      (lb2), hl               ; end label
        call    lv_chk
        ld      hl, (lb1)
        call    e_jz
        call    lex                     ; past '?'
        call    parse_expr              ; middle (full expr)
        call    lv_chk
        ld      a, (exprt)
        ld      (cond_mt), a
        ld      a, ':'
        call    expect
        ld      hl, (lb2)
        call    e_jp
        ld      hl, (lb1)
        call    def_label
        call    parse_cond              ; right branch
        call    lv_chk
        ld      hl, (lb2)
        call    def_label
        ; result type: equal types win, else int (unless a
        ; pointer is involved, which wins over int)
        ld      a, (cond_mt)
        ld      hl, exprt
        cp      (hl)
        jr      z, pcd_done
        cp      3
        jr      nc, pcd_done            ; middle is pointer
        ld      a, (exprt)
        cp      3
        jr      nc, pcd_done            ; right is pointer
        xor     a
        ld      (exprt), a
pcd_done:
        jp      lb_restore

; parse_lor: short-circuit || over parse_land.
parse_lor:
        call    parse_land
        ld      a, (tok)
        cp      T_OR
        ret     nz
        call    lb_save
        call    new_label
        ld      (lb1), hl               ; true label
        call    new_label
        ld      (lb2), hl               ; end label
plo_lp:
        call    lv_chk
        call    chk_val
        ld      hl, (lb1)
        call    e_jnz
        call    lex                     ; past '||'
        call    parse_land
        ld      a, (tok)
        cp      T_OR
        jr      z, plo_lp
        call    lv_chk
        call    chk_val
        ld      hl, (lb1)
        call    e_jnz
        call    e_ldhl
        ld      hl, 0
        call    e_w
        ld      hl, (lb2)
        call    e_jp
        ld      hl, (lb1)
        call    def_label
        call    e_ldhl
        ld      hl, 1
        call    e_w
        ld      hl, (lb2)
        call    def_label
        xor     a
        ld      (exprt), a
        jp      lb_restore

; parse_land: short-circuit && over parse_bin(1).
parse_land:
        call    parse_bin1
        ld      a, (tok)
        cp      T_AND
        ret     nz
        call    lb_save
        call    new_label
        ld      (lb1), hl               ; false label
        call    new_label
        ld      (lb2), hl               ; end label
pla_lp:
        call    lv_chk
        ld      hl, (lb1)
        call    e_jz
        call    lex                     ; past '&&'
        call    parse_bin1
        ld      a, (tok)
        cp      T_AND
        jr      z, pla_lp
        call    lv_chk
        ld      hl, (lb1)
        call    e_jz
        call    e_ldhl
        ld      hl, 1
        call    e_w
        ld      hl, (lb2)
        call    e_jp
        ld      hl, (lb1)
        call    def_label
        call    e_ldhl
        ld      hl, 0
        call    e_w
        ld      hl, (lb2)
        call    def_label
        xor     a
        ld      (exprt), a
        jp      lb_restore

parse_bin1:
        ld      a, 1
        jr      parse_bin

; parse_bin: precedence climbing over the binary levels
; | ^ & == != relational shift additive multiplicative
; (&& and || live one level up: they short-circuit).
; A = minimum precedence (1..8).
parse_bin:
        push    af                      ; [minp]
        call    parse_unary
pbn_lp:
        ld      a, (tok)
        call    op_prec                 ; A = precedence, 0 = none
        or      a
        jr      z, pbn_done
        pop     bc                      ; B = minp
        push    bc
        cp      b
        jr      c, pbn_done              ; prec < minp: stop
        ld      (pb_prec), a
        xor     a
        ld      (sz_str), a
        call    lv_chk
        ld      a, (tok)
        push    af                      ; [minp][op]
        call    lex                     ; consume the operator
        call    e_pushhl
        ld      a, (exprt)
        push    af                      ; [minp][op][ltype]
        ld      a, (expr_stid)
        push    af                      ; [..][lstid]
        ld      a, (pb_prec)
        inc     a                       ; right: prec + 1
        call    parse_bin
        pop     af
        ld      (op_stid), a            ; left stid
        pop     af
        ld      (op_lt), a              ; left type
        pop     af                      ; op token
        ld      (emit_op_tok), a
        call    lv_chk
        ld      a, 0d1h                 ; POP DE (left)
        call    e_b
        call    binop_pre               ; scaling + type rules
        call    emit_op
        call    binop_post              ; ptr-diff scale, exprt
        jr      pbn_lp
pbn_done:
        pop     af
        ret

; op_prec: A = token -> A = precedence (0 if not a
; binary operator at this level).
op_prec:
        ld      hl, op_prec_tab
        ld      b, 16
opp_lp:
        cp      (hl)
        inc     hl
        jr      z, opp_hit
        inc     hl
        djnz    opp_lp
        xor     a
        ret
opp_hit:
        ld      a, (hl)
        ret
op_prec_tab:
        db      '|', 1, '^', 2, '&', 3
        db      T_EQ, 4, T_NE, 4
        db      '<', 5, '>', 5, T_LE, 5, T_GE, 5
        db      T_SHL, 6, T_SHR, 6
        db      '+', 7, '-', 7
        db      '*', 8, '/', 8, '%', 8

; binop_pre: type rules and pointer scaling for the
; operator (emit_op_tok), left type (op_lt), right type
; (exprt). DE = left value, HL = right value. Sets
; (binop_rt) = result type and (ptrdiff) = 0/1/2.
; Pointer comparisons use the signed compare of emit_op
; (a documented limitation, shared with TinyBASIC).
binop_pre:
        xor     a
        ld      (ptrdiff), a
        ld      a, (emit_op_tok)
        cp      '+'
        jr      z, bp_add
        cp      '-'
        jp      z, bp_sub
        cp      T_EQ
        jr      z, bp_cmp
        cp      T_NE
        jr      z, bp_cmp
        cp      '<'
        jr      z, bp_cmp
        cp      '>'
        jr      z, bp_cmp
        cp      T_LE
        jr      z, bp_cmp
        cp      T_GE
        jr      z, bp_cmp
        ; arithmetic/bitwise/shift: pointers forbidden
        ld      a, (op_lt)
        call    is_ptr
        jp      c, type_err
        call    exprt_isptr
        jp      c, type_err
        xor     a
        ld      (binop_rt), a
        ret
bp_cmp:
        xor     a
        ld      (binop_rt), a
        ret
bp_add:
        ld      a, (op_lt)
        call    is_ptr
        jr      c, bp_add_lp            ; left is a pointer
        call    exprt_isptr
        jr      c, bp_add_rp            ; right is a pointer
        xor     a
        ld      (binop_rt), a
        ret
bp_add_lp:
        call    exprt_isptr
        jp      c, type_err             ; ptr + ptr
        ld      a, (op_lt)
        ld      (binop_rt), a
        ld      a, (op_stid)
        ld      (binop_stid), a
        ld      (cur_stid), a
        ld      a, 0d5h                 ; PUSH DE (left)
        call    e_b
        ld      a, (op_lt)
        call    emit_scale_hl           ; scale the right
        ld      a, 0d1h                 ; POP DE
        jp      e_b
bp_add_rp:
        ld      a, (exprt)
        ld      (binop_rt), a
        ld      a, (expr_stid)
        ld      (binop_stid), a
        ld      (cur_stid), a
        call    e_pushhl
        ld      a, 0ebh                 ; EX DE, HL (left)
        call    e_b
        ld      a, (exprt)
        call    emit_scale_hl           ; scale the left
        ld      a, 0ebh                 ; EX DE, HL
        call    e_b
        ld      a, 0e1h                 ; POP HL
        jp      e_b
bp_sub:
        ld      a, (op_lt)
        call    is_ptr
        jr      c, bp_sub_lp
        call    exprt_isptr
        jp      c, type_err             ; int - ptr
        xor     a
        ld      (binop_rt), a
        ret
bp_sub_lp:
        call    exprt_isptr
        jr      c, bp_sub_pp            ; ptr - ptr
        ld      a, (op_lt)
        ld      (binop_rt), a
        ld      a, (op_stid)
        ld      (binop_stid), a
        ld      (cur_stid), a
        ld      a, 0d5h                 ; PUSH DE (left)
        call    e_b
        ld      a, (op_lt)
        call    emit_scale_hl
        ld      a, 0d1h                 ; POP DE
        jp      e_b
bp_sub_pp:
        ld      hl, op_lt
        cp      (hl)
        jp      nz, type_err            ; mismatched pointers
        ld      a, (op_lt)
        cp      7
        jr      nz, bp_sp1
        ld      a, (expr_stid)
        ld      hl, op_stid
        cp      (hl)
        jp      nz, type_err            ; different tags
bp_sp1:
        ld      a, (op_stid)
        ld      (cur_stid), a
        ld      a, (op_lt)
        call    ptr_base
        call    type_size2              ; HL = elem size
        ld      (sub_size), hl          ; divide by it after
        ld      a, 1
        ld      (ptrdiff), a
        xor     a
        ld      (binop_rt), a
        ret

; binop_post: after emit_op. Applies the pointer
; difference scale and sets the final (exprt).
binop_post:
        ld      a, (ptrdiff)
        or      a
        jr      z, bpo_t
        ld      hl, (sub_size)
        ld      a, h
        or      a
        jr      nz, bpo_div
        ld      a, l
        cp      1
        jr      z, bpo_t                ; size 1: no divide
        cp      2
        jr      nz, bpo_div
        ld      a, 0cbh
        call    e_b
        ld      a, 02ch                 ; SRA H
        call    e_b
        ld      a, 0cbh
        call    e_b
        ld      a, 01dh                 ; RR L
        call    e_b
        jr      bpo_t
bpo_div:
        ld      a, 0ebh                 ; EX DE, HL (dividend)
        call    e_b
        call    e_ldhl
        ld      hl, (sub_size)
        call    e_w
        ld      a, 1                     ; CALL div (lib 1)
        call    mark_used
        ld      a, 0cdh
        call    e_b
        ld      hl, (libaddr + 2)
        call    e_wm
bpo_t:
        ld      a, (binop_rt)
        ld      (exprt), a
        ld      a, (binop_stid)
        ld      (expr_stid), a
        ret

; emit_op: combine DE (left) and HL (right) per
; (emit_op_tok), result in HL. Sets (exprt) = int.
; (Sequences as in TinyBASIC's emit_op.)
emit_op:
        xor     a
        ld      (exprt), a
        ld      a, (emit_op_tok)
        cp      '+'
        jr      z, eo_add
        cp      '-'
        jr      z, eo_sub
        cp      '*'
        jr      z, eo_mul
        cp      '/'
        jr      z, eo_div
        cp      '%'
        jr      z, eo_mod
        cp      T_SHL
        jr      z, eo_shl
        cp      T_SHR
        jr      z, eo_shr
        cp      '&'
        jr      z, eo_and
        cp      '|'
        jr      z, eo_or
        cp      '^'
        jr      z, eo_xor
        cp      T_EQ
        jr      z, eo_eq
        cp      T_NE
        jp      z, eo_ne
        cp      '<'
        jp      z, eo_lt
        cp      '>'
        jp      z, eo_gt
        cp      T_LE
        jp      z, eo_le
        cp      T_GE
        jp      z, eo_ge
        ret                             ; cannot happen
eo_add:
        ld      a, 019h                 ; ADD HL, DE
        jp      e_b
eo_sub:
        ld      hl, sq_sub              ; EX/OR A/SBC HL,DE
        ld      b, 4
        jp      e_seq
sq_sub: db      0ebh, 0b7h, 0edh, 052h
eo_mul:
        xor     a
        jr      eo_lib
eo_div:
        ld      a, 1
        jr      eo_lib
eo_mod:
        ld      a, 2
        jr      eo_lib
eo_shl:
        ld      a, 3
        jr      eo_lib
eo_shr:
        ld      a, 4
; eo_lib: CALL library routine A (DE, HL -> HL).
eo_lib:
        call    mark_used
        push    af
        ld      a, 0cdh
        call    e_b
        pop     af
        add     a, a
        ld      l, a
        ld      h, 0
        ld      de, libaddr
        add     hl, de
        call    ld_de_hl
        ex      de, hl
        jp      e_wm
eo_and:
        ld      hl, sq_b_and
        ld      b, 6
        jp      e_seq
sq_b_and: db    07ah, 0a4h, 067h, 07bh, 0a5h, 06fh
eo_or:
        ld      hl, sq_b_or
        ld      b, 6
        jp      e_seq
sq_b_or: db     07ah, 0b4h, 067h, 07bh, 0b5h, 06fh
eo_xor:
        ld      hl, sq_b_xor
        ld      b, 6
        jp      e_seq
sq_b_xor: db    07ah, 0ach, 067h, 07bh, 0adh, 06fh
eo_eq:
        call    eo_cmp
        ld      hl, sq_eq               ; HL=1; JR Z,+3; HL=0
        ld      b, 8
        jp      e_seq
sq_eq:  db      021h, 1, 0, 028h, 3, 021h, 0, 0
eo_ne:
        call    eo_cmp
        ld      hl, sq_ne               ; HL=1; JR NZ,+3; HL=0
        ld      b, 8
        jp      e_seq
sq_ne:  db      021h, 1, 0, 020h, 3, 021h, 0, 0
eo_cmp:
        ld      hl, sq_sub
        ld      b, 4
        jp      e_seq
eo_lt:
        call    eo_cmp
        call    eo_sgn
        ld      hl, sq_lt               ; HL=1; JR C,+3; HL=0
        ld      b, 8
        jp      e_seq
sq_lt:  db      021h, 1, 0, 038h, 3, 021h, 0, 0
eo_ge:
        call    eo_cmp
        call    eo_sgn
        ld      hl, sq_ge               ; HL=0; JR C,+3; HL=1
        ld      b, 8
        jp      e_seq
sq_ge:  db      021h, 0, 0, 038h, 3, 021h, 1, 0
eo_le:
        call    eo_cmp
        call    eo_sgn
        ld      hl, sq_le
        ld      b, 13
        jp      e_seq
sq_le:  db      021h, 1, 0, 038h, 8, 079h, 0e6h, 040h, 020h, 3
        db      021h, 0, 0
eo_gt:
        call    eo_cmp
        call    eo_sgn
        ld      hl, sq_gt
        ld      b, 13
        jp      e_seq
sq_gt:  db      021h, 0, 0, 038h, 8, 079h, 0e6h, 040h, 020h, 3
        db      021h, 1, 0
eo_sgn:
        ld      hl, sq_sgn
        ld      b, 16
        jp      e_seq
sq_sgn: db      0f5h, 0c1h, 079h, 0e6h, 4, 07h, 07h, 07h, 07h
        db      07h, 047h, 079h, 0e6h, 080h, 0a8h, 07h

; parse_unary: prefix operators and casts, then a
; postfix expression.
parse_unary:
        ld      a, (tok)
        cp      '-'
        jr      z, pu_neg
        cp      '!'
        jr      z, pu_not
        cp      '~'
        jr      z, pu_bnot
        cp      '+'
        jp      z, pu_plus
        cp      '&'
        jp      z, pu_addr
        cp      '*'
        jp      z, pu_deref
        cp      T_INC
        jp      z, pu_preinc
        cp      T_DEC
        jp      z, pu_predec
        cp      '('
        jp      z, pu_paren
        cp      K_SIZEOF
        jp      z, pu_sizeof
        jp      parse_postfix
pu_neg:
        call    lex
        call    parse_unary
        call    lv_chk
        call    exprt_isptr
        jp      c, type_err
        ld      hl, sq_neg
        ld      b, 6
        call    e_seq
        xor     a
        ld      (exprt), a
        ret
sq_neg: db      0afh, 095h, 06fh, 09fh, 094h, 067h
pu_not:
        call    lex
        call    parse_unary
        call    lv_chk
        ld      hl, sq_not
        ld      b, 10
        call    e_seq
        xor     a
        ld      (exprt), a
        ret
sq_not: db      07ch, 0b5h, 021h, 1, 0, 028h, 3, 021h, 0, 0
pu_bnot:
        call    lex
        call    parse_unary
        call    lv_chk
        call    exprt_isptr
        jp      c, type_err
        ld      hl, sq_bnot
        ld      b, 6
        call    e_seq
        xor     a
        ld      (exprt), a
        ret
sq_bnot: db     07ch, 02fh, 067h, 07dh, 02fh, 06fh
pu_plus:
        call    lex
        call    parse_unary
        call    lv_chk
        call    exprt_isptr
        jp      c, type_err
        ret
pu_addr:
        call    lex
        call    parse_unary
        ld      a, (lv_valid)
        or      a
        jp      z, type_err             ; & of a non-lvalue
        ; an array designator's address is itself
        xor     a
        ld      (lv_valid), a
        ld      (lv_isarray), a
        ld      a, (lv_stid)
        ld      (expr_stid), a
        ld      a, (lv_type)
        call    star_type
        ld      (exprt), a
        ret
pu_deref:
        call    lex
        call    parse_unary
        call    lv_chk
        call    exprt_isptr
        jp      nc, type_err            ; * of a non-pointer
        call    ptr_base
        ld      (lv_type), a            ; pointee type
        ld      a, (expr_stid)
        ld      (lv_stid), a
        ld      hl, 1
        ld      (lv_elems), hl
        ld      a, 1
        ld      (lv_valid), a
        xor     a
        ld      (lv_isarray), a
        ret
pu_preinc:
        xor     a
        jr      pu_pre
pu_predec:
        ld      a, 1
pu_pre:
        ld      (pre_dec), a
        call    lex
        call    parse_unary
        ld      a, (lv_valid)
        or      a
        jp      z, type_err
        ld      a, (lv_isarray)
        or      a
        jp      nz, type_err
        call    e_pushhl
        call    lv_load                 ; value
        ld      a, (pre_dec)
        call    lv_step                 ; INC/DEC HL
        ld      a, 0d1h                 ; POP DE (address)
        call    e_b
        call    lv_store_de
        ld      a, (lv_type)
        ld      (exprt), a
        xor     a
        ld      (lv_valid), a
        ret
pu_paren:
        call    lex                     ; token after '('
        call    td_is_cast              ; type start?
        jr      z, pu_cast
        ; a parenthesised expression: parse_primary will
        ; find (paren_pend) set
        ld      a, 1
        ld      (paren_pend), a
        jr      parse_postfix
pu_cast:
        ld      a, 2
        ld      (ts_mode), a
        call    parse_typespec
        ld      (cast_type), a
        ld      a, (ts_arr)
        or      a
        jp      nz, type_err            ; cast to array
        ld      a, (ts_stid)
        ld      (cast_stid), a
puc_star:
        ld      a, (tok)
        cp      '*'
        jr      nz, puc_rp
        ld      a, (cast_type)
        call    star_type
        ld      (cast_type), a
        call    lex
        jr      puc_star
puc_rp:
        ld      a, (cast_type)
        cp      6
        jp      z, type_err             ; cast to struct value
        ld      a, ')'
        call    expect
        call    parse_unary
        call    lv_load
        ld      a, (exprt)
        cp      6
        jr      nz, puc_chk
        ld      a, (cast_type)
        call    is_ptr
        jp      nc, type_err            ; struct to scalar
puc_chk:
        ld      a, (cast_type)
        cp      1
        jr      nz, puc_set               ; to char: truncate
        ld      a, (exprt)
        cp      1
        jr      z, puc_set                ; already char
        ld      hl, sq_ldh0               ; LD H, 0
        ld      b, 2
        call    e_seq
puc_set:
        ld      a, (cast_type)
        ld      (exprt), a
        ld      a, (cast_stid)
        ld      (expr_stid), a
        xor     a
        ld      (lv_valid), a
        ret
sq_ldh0: db     026h, 0

; parse_postfix: a primary, then subscripts and
; postfix ++/--.
parse_postfix:
        call    parse_primary
ppf_lp:
        ld      a, (tok)
        cp      '['
        jr      z, ppf_sub
        cp      '.'
        jp      z, ppf_dot
        cp      T_ARROW
        jp      z, ppf_arrow
        cp      T_INC
        jr      z, ppf_inc
        cp      T_DEC
        jr      z, ppf_dec
        ret
ppf_sub:
        ; element type into (sub_elem)
        ld      a, (lv_isarray)
        or      a
        jr      nz, pps_arr
        call    lv_chk
        call    exprt_isptr
        jp      nc, type_err
        call    ptr_base
        ld      (sub_elem), a
        ld      a, (expr_stid)
        ld      (sub_stid), a
        jr      pps_go
pps_arr:
        ld      a, (lv_type)
        ld      (sub_elem), a
        ld      a, (lv_stid)
        ld      (sub_stid), a
pps_go:
        call    e_pushhl
        call    lex                     ; past '['
        call    parse_expr              ; index
        call    lv_chk
        ld      a, ']'
        call    expect
        ld      a, (sub_stid)
        ld      (cur_stid), a
        ld      a, (sub_elem)
        call    star_type
        call    emit_scale_hl           ; index *= elem size
pps_ns:
        ld      a, 0d1h                 ; POP DE (base)
        call    e_b
        ld      a, 019h                 ; ADD HL, DE
        call    e_b
        ld      a, (sub_elem)
        ld      (lv_type), a
        ld      a, (sub_stid)
        ld      (lv_stid), a
        ld      hl, 1
        ld      (lv_elems), hl
        ld      a, 1
        ld      (lv_valid), a
        xor     a
        ld      (lv_isarray), a
        jp      ppf_lp

ppf_inc:
        xor     a
        jr      ppf_id
ppf_dec:
        ld      a, 1
ppf_id:
        ld      (pre_dec), a
        ld      a, (lv_valid)
        or      a
        jp      z, type_err
        ld      a, (lv_isarray)
        or      a
        jp      nz, type_err
        call    lex                     ; past ++/--
        call    e_pushhl
        call    lv_load                 ; value into HL
        ld      a, 060h                 ; LD H, B opcode base:
        ; save the old value in BC: LD B,H / LD C,L
        ld      a, 044h                 ; LD B, H
        call    e_b
        ld      a, 04dh                 ; LD C, L
        call    e_b
        ld      a, (pre_dec)
        call    lv_step                 ; INC/DEC HL (new)
        ld      a, 0d1h                 ; POP DE (address)
        call    e_b
        call    lv_store_de             ; store the new value
        ld      a, 060h                 ; LD H, B
        call    e_b
        ld      a, 069h                 ; LD L, C
        call    e_b
        ld      a, (lv_type)
        ld      (exprt), a
        xor     a
        ld      (lv_valid), a
        jp      ppf_lp

; parse_primary: number, char literal, string literal,
; parenthesised expression (via (paren_pend)), variable
; designator, function call.
parse_primary:
        ld      a, (paren_pend)
        or      a
        jr      nz, pp_paren
        ld      a, (tok)
        cp      T_NUM
        jr      z, pp_num
        cp      T_CHR
        jr      z, pp_num
        cp      T_STR
        jr      z, pp_str
        cp      T_IDENT
        jr      z, pp_id
        jp      syn_err
pp_paren:
        xor     a
        ld      (paren_pend), a
        call    parse_expr
        ld      a, ')'
        jp      expect
pp_num:
        xor     a
        ld      (sz_str), a
        call    e_ldhl
        ld      hl, (tokval)
        call    e_w
        xor     a
        ld      (exprt), a              ; int (also for 'c')
        ld      (lv_valid), a
        jp         lex
pp_str:
        call    e_ldhl
        call    lit_addr_hl
        call    e_wm
        call    lit_register
        ld      a, 4                    ; char*
        ld      (exprt), a
        ld      a, (tokslen)
        ld      l, a
        ld      h, 0
        inc     hl
        ld      (sz_len), hl            ; sizeof("...") = n+1
        ld      a, 1
        ld      (sz_str), a
        xor     a
        ld      (lv_valid), a
        jp         lex
pp_id:
        ; variable designator first: a local (or global)
        ; shadows a same-named function, as in C. Checking
        ; functions first made "int f; f = 2;" inside a
        ; function that also had a function f in scope a
        ; type error, and "g(f){return f+1;}" silently use
        ; f's address. A same-named global cannot exist
        ; (reg_global rejects it), so only locals shadow.
        call    find_var2
        jr      nc, pp_var
        ; function call (user function)?
        call    find_func
        jr      nc, pp_uf
        call    ext_lookup
        jp      nc, pp_ef
        jp      pp_undef
pp_var:
        call    emit_addr               ; address into HL
        ld      a, 1
        ld      (lv_valid), a
        jp         lex
pp_uf:
        ld      (cf_fptr), hl
        ; linkage: a referenced undefined function is
        ; E2 in TOSR/SCI (OBJ mode emits its fake
        ; address as EXT/REL; pass 0 is the sizeof
        ; scan and makes no reference), and a static
        ; function is invisible to SCI fragments.
        ld      a, (find_i)
        ld      l, a
        ld      h, 0
        ld      de, fdef
        add     hl, de
        ld      a, (hl)
        bit     0, a
        jr      nz, pp_uf_def
        ld      a, (obj_mode)
        or      a
        jr      nz, pp_uf_ok
        ld      a, (pass)
        or      a
        jp      nz, pp_undef
        jr      pp_uf_ok
pp_uf_def:
        bit     1, a
        jr      z, pp_uf_ok
        call    frag_q
        jp      c, pp_undef
pp_uf_ok:
        ld      a, (find_i)
        ld      l, a
        ld      h, 0
        ld      de, fret_stid
        add     hl, de
        ld      a, (hl)
        ld      (cf_stid), a
        ld      hl, (cf_fptr)
        ld      de, 18
        add     hl, de
        ld      a, (hl)
        ld      (cf_ret), a
        inc     hl
        ld      a, (hl)
        ld      (cf_nargs), a
        xor     a
        ld      (cf_kind), a
        ld      a, 1
        ld      (cf_expr), a
        call    lex
        cp      '('
        jp      z, parse_call
        ; a function name as a value: its address, as
        ; an int (for signal handlers; calling through
        ; a pointer is an intentional empty cell)
        call    e_ldhl
        ld      hl, (cf_fptr)
        ld      de, 16
        add     hl, de
        call    ld_de_hl
        ex      de, hl
        call    e_wm
        xor     a
        ld      (exprt), a
        ld      (lv_valid), a
        ld      (sz_str), a
        ret
pp_ef:
        ld      a, 0ffh
        ld      (cf_stid), a
        ld      a, 1
        ld      (cf_kind), a
        ld      (cf_expr), a
        call    lex
        cp      '('
        jr      z, parse_call
        ld      a, (cf_libid)           ; external as value
        call    mark_used
        call    e_ldhl
        ld      a, (cf_libid)
        add     a, a
        ld      l, a
        ld      h, 0
        ld      de, libaddr
        add     hl, de
        call    ld_de_hl
        ex      de, hl
        call    e_wm
        xor     a
        ld      (exprt), a
        ld      (lv_valid), a
        ld      (sz_str), a
        ret
pp_undef:
        ld      a, E_UNDEF
        jp      err

; ext_lookup: resolve namebuf in the external function
; table. On success sets (cf_libid), (cf_nargs),
; (cf_ret) and clears carry.
ext_lookup:
        ld      hl, exttab
ex_lp:
        ld      a, (hl)
        cp      0eeh
        jr      z, ex_nf
        ld      (cf_libid), a
        inc     hl
        ld      a, (hl)
        ld      (cf_nargs), a
        inc     hl
        ld      a, (hl)
        ld      (cf_ret), a
        inc     hl
        push    hl
        call    name_eq
        jr      z, ex_yes
        pop     hl
ex_skip:
        ld      a, (hl)
        inc     hl
        or      a
        jr      nz, ex_skip
        jr      ex_lp
ex_yes:
        pop     hl
        or      a                       ; clear carry
        ret
ex_nf:
        scf
        ret

; parse_call: the current token is '('. The callee is in
; (cf_kind) 0 = user function (cf_fptr) / 1 = external
; (cf_libid); (cf_nargs) and (cf_ret) describe it. For
; printf (libid 6) (cf_nargs) is 0ffh: any count >= 1;
; for scmcall (libid 21) it is 0ffh too: any count >= 2
; (name, argc, ... -- the CC form, no count register).
; Arguments are evaluated left to right and pushed, so
; the slots land argN-first; the last argument stays in
; HL and the emitted code reverses the slots into the
; CC layout before the CALL: inline swap sequences for
; 2..4 arguments (2/4/6 bytes), and for >= 5 a PUSH HL
; plus a call to x_revargs (libid 37, A = count).
; The descriptor is copied to pc_* on entry and the old
; pc_* are saved on the stack: argument parsing recurses
; and may clobber cf_* (and pc_*) freely.
parse_call:
        ld      a, (pc_stid)
        push    af
        ld      hl, (pc_fptr)
        push    hl
        ld      hl, (pc_kind)           ; kind | libid << 8
        push    hl
        ld      hl, (pc_nargs)          ; nargs | ret << 8
        push    hl
        ld      hl, (pc_expr)           ; expr | n << 8
        push    hl
        ld      hl, (cf_fptr)
        ld      (pc_fptr), hl
        ld      a, (cf_kind)
        ld      (pc_kind), a
        ld      a, (cf_libid)
        ld      (pc_libid), a
        ld      a, (cf_nargs)
        ld      (pc_nargs), a
        ld      a, (cf_ret)
        ld      (pc_ret), a
        ld      a, (cf_expr)
        ld      (pc_expr), a
        ld      a, (cf_stid)
        ld      (pc_stid), a
        xor     a
        ld      (pc_n), a
        call    lex_tok
        cp      ')'
        jr      z, pc_fin
pc_alp:
        call    parse_expr
        call    lv_chk
        ld      a, (tok)
        cp      ','
        jr      nz, pc_last
        call    e_pushhl                ; PUSH HL (not last)
        ld      a, (pc_n)
        inc     a
        ld      (pc_n), a
        call    lex
        jr      pc_alp
pc_last:
        ; HL = argN, stack holds arg1..arg(n-1)
        ld      a, (pc_n)
        inc     a
        ld      (pc_n), a
        cp      2
        jr      c, pc_push1             ; single argument
        cp      5
        jr      nc, pc_revbig
        ; 2..4 arguments: inline swap sequence
        sub     2
        add     a, a
        ld      e, a
        ld      d, 0
        ld      hl, pc_revtab
        add     hl, de
        ld      e, (hl)
        inc     hl
        ld      b, (hl)
        ld      hl, pc_revseq
        add     hl, de
        call    e_seq
        jr      pc_fin
pc_push1:
        call    e_pushhl
        jr      pc_fin
pc_revbig:
        call    e_pushhl
        ld      a, 03eh                 ; LD A, count
        call    e_b
        ld      a, (pc_n)
        call    e_b
        ld      a, 37
        call    mark_used
        ld      a, 37
        call    emit_call_lib           ; CALL x_revargs
pc_fin:
        ld      a, ')'
        call    expect
        ld      a, (pc_kind)
        or      a
        jr      nz, pc_fin_ext          ; external callee
        ld      a, (pc_n)
        ld      hl, pc_nargs
        cp      (hl)
        jp      nz, pc_args
        ld      a, 0cdh                 ; CALL addr
        call    e_b
        ld      hl, (pc_fptr)
        ld      de, 16
        add     hl, de
        call    ld_de_hl
        ex      de, hl
        call    e_wm
        jr      pc_clean
pc_fin_ext:
        ld      a, (pc_libid)
        cp      6
        jr      z, pc_printf2           ; variadic printf
        cp      21
        jr      z, pc_printf2           ; variadic scmcall
        ld      a, (pc_n)
        ld      hl, pc_nargs
        cp      (hl)
        jr      nz, pc_args
pc_ext:
        ld      a, (pc_libid)
        call    mark_used
        ld      a, (pc_libid)
        call    emit_call_lib
        jr      pc_clean
pc_printf2:
        ld      a, (pc_n)
        or      a
        jr      z, pc_args              ; printf needs >= 1
        ld      a, (pc_libid)
        cp      21
        jr      nz, pc_ext              ; printf: any count
        ld      a, (pc_n)
        cp      2
        jr      c, pc_args              ; scmcall needs >= 2
        jr      pc_ext
pc_clean:
        ; drop the argument slots with POP DE, one per
        ; argument: the LD HL,2n / ADD HL,SP form used
        ; before destroyed the return value in HL
        ld      a, (pc_n)
        or      a
        jr      z, pc_type
        ld      b, a
pc_clp:
        push    bc
        ld      a, 0d1h                 ; POP DE (drop 1 arg)
        call    e_b
        pop     bc
        djnz    pc_clp
pc_type:
        xor     a
        ld      (sz_str), a
        ; the result type is the callee's type code; a void
        ; call sets (exprt) = 2 and value consumers reject
        ; it via chk_val.
        ld      a, (pc_ret)
        ld      (exprt), a
        ld      a, (pc_stid)
        ld      (expr_stid), a
        xor     a
        ld      (lv_valid), a
pc_out:
        pop     hl
        ld      (pc_expr), hl
        pop     hl
        ld      (pc_nargs), hl
        pop     hl
        ld      (pc_kind), hl
        pop     hl
        ld      (pc_fptr), hl
        pop     af
        ld      (pc_stid), a
        ret
pc_args:
        ld      a, E_ARGS
        jp      err
; inline argument-reversal sequences (pc_last):
; (offset, length) into pc_revseq for 2, 3, 4 args.
; HL holds argN, the stack arg1..arg(n-1) top-first.
pc_revtab:
        db      0, 2, 2, 4, 6, 6
pc_revseq:
        db      0e3h, 0e5h                      ; n=2
        db      0d1h, 0e3h, 0d5h, 0e5h          ; n=3
        db      0c1h, 0d1h, 0e3h, 0c5h, 0d5h, 0e5h ; n=4

; emit_call_lib: A = library id; emit a marked
; CALL libaddr[id].  Shared by the extern call sites
; and the runtime entry's Scheme hook.
emit_call_lib:
        push    af
        ld      a, 0cdh
        call    e_b
        pop     af
        add     a, a
        ld      l, a
        ld      h, 0
        ld      de, libaddr
        add     hl, de
        call    ld_de_hl
        ex      de, hl
        jp      e_wm
; (sq_spadj, the old ADD HL,SP / LD SP,HL pair, was
; dead data from the superseded stack cleanup -- the
; POP DE form in pc_clean replaced it. Removed in
; roadmap 123.)

; lit_addr_hl: HL = the runtime address of the literal
; at the current pool cursor.
lit_addr_hl:
        ld      hl, (litbase)
        ld      de, (litcur)
        add     hl, de
IF DEFINED SCI_BUILD
        ; roadmap 141: lit_register writes the pool at
        ; outbase_v + litbase + litcur; the address given
        ; to the code must agree (fragments compile with
        ; outbase_v = FRAGCODE). Costs one byte over the
        ; ORIGIN form in the SCI build only.
        ex      de, hl
        ld      hl, (outbase_v)
        add     hl, de
ELSE
        ld      de, ORIGIN
        add     hl, de
ENDIF
        ret

; lit_register: in the emit pass, copy strbuf (with its
; NUL) into the pool; always advance the pool cursor.
; In pass 0 (the for-increment scan) do nothing at all:
; the scan must not disturb the pool state.
lit_register:
        ld      a, (pass)
        or      a
        ret     z
        cp      2
        jr      nz, lr_adv
        ld      hl, (litbase)
        ld      de, (litcur)
        add     hl, de
        ld      de, (outbase_v)
        add     hl, de
        ex      de, hl                  ; DE = destination
        ld      hl, strbuf
        ld      a, (tokslen)
        ld      c, a
        ld      b, 0
        inc     bc                      ; include the NUL
        ldir
lr_adv:
        ld      hl, (litcur)
        ld      a, (tokslen)
        ld      e, a
        ld      d, 0
        add     hl, de
        inc     hl
        ld      (litcur), hl
        ret

; ---------------------------------------------------------------
; Data.
; ---------------------------------------------------------------
msg_srcp: db    "SRC: ", 0
msg_outp: db    "OUT: ", 0
msg_ok: db      "OK ", 0
msg_err: db     "ERR LINE ", 0
str_main: db    "main", 0

; (keyword table lives in sccovl.z80: kw_find)

; external function table: db libid, nargs, ret, "name", 0
; ret is a C type code (0 int, 2 void). libid 6 (printf)
; is variadic: nargs 0ffh, handled specially.  libid 21
; (scmcall) is variadic the same way (roadmap 61; the CC
; name/argc/... form since 2026-12-24); the
; Scheme externs' loader dependency (libid 22) is marked
; by the call code generation, not by a table entry.
exttab:
        db      6, 0ffh, 0, "printf", 0
        db      5, 1, 0, "puts", 0
        db      16, 1, 0, "putchar", 0
        db      7, 0, 0, "getchar", 0
        db      8, 0, 0, "input", 0
        db      9, 2, 2, "locate", 0
        db      10, 0, 2, "cls", 0
        db      11, 0, 0, "inkey", 0
        db      12, 0, 0, "stick", 0
        db      13, 0, 2, "vsync", 0
        db      14, 1, 0, "peek", 0
        db      15, 2, 2, "poke", 0
        db      20, 1, 0, "scmeval", 0
        db      21, 0ffh, 0, "scmcall", 0
        db      23, 0, 0, "scmerr", 0
        db      24, 2, 0, "fopen", 0
        db      25, 1, 0, "fclose", 0
        db      26, 1, 0, "fgetc", 0
        db      27, 2, 0, "fputc", 0
        db      31, 1, 0, "fflush", 0
        db      30, 3, 0, "scmbind", 0
        db      32, 1, 4, "gets", 0
        db      33, 3, 4, "fgets", 0
        db      34, 2, 0, "fputs", 0
        db      35, 2, 0, "signal", 0
        db      36, 1, 0, "raise", 0
IF DEFINED SCI_BUILD
        ; SCI table ids 38/39 are fread/fwrite and
        ; 40/41 the unified-ABI pair (the templates
        ; are mapped there by mkclibtab)
        db      38, 4, 0, "fread", 0
        db      39, 4, 0, "fwrite", 0
        db      40, 3, 0, "scmeval_sexpr", 0
        db      41, 5, 0, "scmcall_argv", 0
ELSE
        db      38, 4, 0, "fsave", 0
        db      39, 3, 0, "fload", 0
        db      42, 4, 0, "fread", 0
        db      43, 4, 0, "fwrite", 0
        db      40, 1, 0, "rd", 0
        db      41, 2, 0, "wr", 0
        db      44, 3, 0, "scmeval_sexpr", 0
        db      45, 5, 0, "scmcall_argv", 0
ENDIF
        db      0eeh

; the library tables (generated by tools/mkclibtab.py)
IF DEFINED SCI_BUILD
        include "clibtab-sci.inc"
ELSE
        include "clibtab.inc"
ENDIF


; Variables moved out of the binary (typedef work,
; 2026-12-23): write-before-read within a compile or
; set by the driver/layout before any read, so they
; live in scratch gaps instead of the image (the base
; must end below gtab).  Common gap: 0d4e0h..0d4ffh
; (above MACTAB, below DIRBUF).  Per-build gaps: SCC
; 0d9c0h.. (libaddr lives elsewhere there), SCI
; 0da28h..0da3fh (below LINEBUF) plus the
; layout words at 0dbf2h..0dbffh (above the SCI
; interactive overlay's variables, below labtab) and
; total_file/heap_blocks at 0daceh (below SWB; neither
; is session state in SCI).
name_src        equ     0d4e0h          ; 11
name_out        equ     0d4ebh          ; 11
main_rec        equ     0d4f6h
main_size       equ     0d4f8h
used_mask       equ     0d4fah          ; 6
IF DEFINED SCI_BUILD
pp_stack        equ     0da28h          ; 8
mac_argp        equ     0da30h          ; 16
litbase         equ     0dbf2h
libbase         equ     0dbf4h
bodysize        equ     0dbf6h
heap_limit      equ     0dbf8h
bitmap_size     equ     0dbfah
total_padded    equ     0dbfch
main_addr       equ     0dbfeh
total_file      equ     0daceh
heap_blocks     equ     0dad0h
ELSE
pp_stack        equ     0d9c0h          ; 8
mac_argp        equ     0d9c8h          ; 16
litbase         equ     0d9d8h
libbase         equ     0d9dah
bodysize        equ     0d9dch
heap_limit      equ     0d9deh
bitmap_size     equ     0d9e0h
total_padded    equ     0d9e2h
main_addr       equ     0d9e4h
total_file      equ     0d9e6h
heap_blocks     equ     0d9e8h
ENDIF


; Parser temporaries in scratch (typedef work): al_*/gk_*/
; cfun_*/pf_* are set before every read in a declaration
; or function parse.  SCC gap 0d9eah..0da0fh (below
; fdef), SCI gap 0daceh..0daefh (below SWB; not live
; across an overlay swap).
IF DEFINED SCI_BUILD
al_type         equ     0daceh
ELSE
al_type         equ     0d9eah
ENDIF
al_param        equ     al_type + 1
al_arr          equ     al_type + 2
al_elems        equ     al_type + 3
al_disp         equ     al_type + 5
al_ep           equ     al_type + 7
al_stid         equ     al_type + 9
gk_base         equ     al_type + 10
gk_link         equ     al_type + 11
gk_type         equ     al_type + 12
gk_arr          equ     al_type + 13
gk_elems        equ     al_type + 14
gk_fptr         equ     al_type + 16
gk_fidx         equ     al_type + 18
gk_nargs        equ     al_type + 19
gk_ptype        equ     al_type + 20
gk_kbase        equ     al_type + 21
gk_stid         equ     al_type + 22
gk_comp         equ     al_type + 23
cfun_ret        equ     al_type + 24
cfun_nargs      equ     al_type + 25
cfun_ptr        equ     al_type + 26
pf_cum          equ     al_type + 28
pf_frame        equ     al_type + 30
pf_idx          equ     al_type + 32


; Parser/struct/preprocessor temporaries in the stack
; margin scratch (typedef work): set before every read
; in a compile (paren_pend/lv_valid are cleared in
; src_rewind; litcur is preset by parse_program and the
; SCI fragment setup).  0ddc0h.. is above fret_stid in
; both builds, below the 0e000h stack top.
retlab          equ     0ddc0h + 0
loopdep         equ     0ddc0h + 2
blkdep          equ     0ddc0h + 3
cur_bdepth      equ     0ddc0h + 4
lb1             equ     0ddc0h + 5
lb2             equ     0ddc0h + 7
lb3             equ     0ddc0h + 9
lb4             equ     0ddc0h + 11
lb5             equ     0ddc0h + 13
lb6             equ     0ddc0h + 15
lv_valid        equ     0ddc0h + 17
lv_isarray      equ     0ddc0h + 18
lv_kind         equ     0ddc0h + 19
lv_type         equ     0ddc0h + 20
lv_disp         equ     0ddc0h + 21
asv_type        equ     0ddc0h + 23
asv_op          equ     0ddc0h + 24
emit_op_tok     equ     0ddc0h + 25
op_lt           equ     0ddc0h + 26
binop_rt        equ     0ddc0h + 27
ptrdiff         equ     0ddc0h + 28
pb_prec         equ     0ddc0h + 29
cond_mt         equ     0ddc0h + 30
sub_elem        equ     0ddc0h + 31
pre_dec         equ     0ddc0h + 32
cast_type       equ     0ddc0h + 33
paren_pend      equ     0ddc0h + 34
exprt           equ     0ddc0h + 35
cf_kind         equ     0ddc0h + 36
cf_fptr         equ     0ddc0h + 37
cf_libid        equ     0ddc0h + 39
cf_nargs        equ     0ddc0h + 40
cf_ret          equ     0ddc0h + 41
cf_expr         equ     0ddc0h + 42
pc_fptr         equ     0ddc0h + 43
pc_kind         equ     0ddc0h + 45
pc_libid        equ     0ddc0h + 46
pc_nargs        equ     0ddc0h + 47
pc_ret          equ     0ddc0h + 48
pc_expr         equ     0ddc0h + 49
pc_n            equ     0ddc0h + 50
rt_help         equ     0ddc0h + 51   ; enter-helper address
                                        ; (word; set by
                                        ; emit_rtentry, read by
                                        ; parse_function)
mac_flag        equ     0ddc0h + 53
mac_idx         equ     0ddc0h + 54
mac_narg        equ     0ddc0h + 55
ts_mode         equ     0ddc0h + 56
ts_union        equ     0ddc0h + 57
lv_stid         equ     0ddc0h + 58
lv_elems        equ     0ddc0h + 59
expr_stid       equ     0ddc0h + 61
asv_stid        equ     0ddc0h + 62
sub_stid        equ     0ddc0h + 63
sub_size        equ     0ddc0h + 64
binop_stid      equ     0ddc0h + 66
cond_stid       equ     0ddc0h + 67
cast_stid       equ     0ddc0h + 68
cf_stid         equ     0ddc0h + 69
pc_stid         equ     0ddc0h + 70
cur_stid        equ     0ddc0h + 71
sz_len          equ     0ddc0h + 72
st_poolp        equ     0ddc0h + 74
st_cur          equ     0ddc0h + 76
st_size         equ     0ddc0h + 78
st_flags        equ     0ddc0h + 80
st_anon         equ     0ddc0h + 81
mem_off         equ     0ddc0h + 82
mem_type        equ     0ddc0h + 84
mem_stid        equ     0ddc0h + 85
mem_elems       equ     0ddc0h + 86
mem_arr         equ     0ddc0h + 88
st_count        equ     0ddc0h + 89
ts_complete     equ     0ddc0h + 90
st_defsize      equ     0ddc0h + 91
st_defunion     equ     0ddc0h + 93
st_defstid      equ     0ddc0h + 94
st_defcur       equ     0ddc0h + 95
st_namep        equ     0ddc0h + 97
ts_comp2        equ     0ddc0h + 99
st_anon_want    equ     0ddc0h + 100
op_stid         equ     0ddc0h + 101
sz_str          equ     0ddc0h + 102
psz_pass        equ     0ddc0h + 103
mef_base        equ     0ddc0h + 104
mef_base2       equ     0ddc0h + 106
pn_ptr          equ     0ddc0h + 108
p1_depth        equ     0ddc0h + 110
litcur          equ     0ddc0h + 111
td_namebuf      equ     0ddc0h + 113   ; 16: typedef name
lx_kwcode       equ     0ddc0h + 143
lx_one          equ     0ddc0h + 142
lx_two          equ     0ddc0h + 141
lx_want         equ     0ddc0h + 140
find_i          equ     0ddc0h + 139
ov2_ptr         equ     0ddc0h + 137
ov2_size        equ     0ddc0h + 135
ov2_cap         equ     0ddc0h + 133
ov2_dest        equ     0ddc0h + 131
ov2_rec         equ     0ddc0h + 129

; Token state block (98 bytes, contiguous for
; toksave/tokrestore).  SCC keeps it in the binary:
; SCCSELF4's expression nesting drives the compiler
; stack past the stack-margin scratch (measured
; 2026-12-23, namebuf overwritten).  SCI, whose base
; has no room, keeps it in the scratch; its JIT
; compiles one function at a time from the same
; parser, so very deep nesting there is a known
; limit of the same kind.
IF DEFINED SCI_BUILD
pb_valid        equ     0ddc0h + 161
pb_ch           equ     0ddc0h + 162
lx_bol          equ     0ddc0h + 174
tok             equ     0ddc0h + 175
tokval          equ     0ddc0h + 176
tokslen         equ     0ddc0h + 178
namebuf         equ     0ddc0h + 179
strbuf          equ     0ddc0h + 195
ELSE
pb_valid:       db      0
pb_ch:          defs    12
lx_bol:         db      0
tok:            db      0
tokval:         dw      0
tokslen:        db      0
namebuf:        defs    16
strbuf:         defs    64
ENDIF

; ---- variables ----
saved_sp: dw    0
err_code: db    0
find_name: dw   0
dirblk: db      0
fs_mode: db     0
fs_nblk: db     1
src_state:
src_rec: dw     0
src_size: dw    0
src_left: dw    0
src_recno: dw   0
src_off: db     0
src_pad: db     0
curline: dw     0
inc_depth: db   0
cur_secbuf: dw  0
mcount: db      0
exp_depth: db   0
exp_sp: dw      0
exp_byte: db    0
exp_newptr: dw  0
seg_tmp: dw     0
IF DEFINED SCI_BUILD
; roadmap 141 state. These live outside the toksave
; block above (pb_valid .. strbuf, 98 bytes): they are
; session state, not token state.
tok_start: dw   0               ; current token's file offset
rng_on: db      0               ; overlay present: record ranges
int_mode: db    0               ; interactive: main is optional
ENDIF
pass: db        0
outbase_v: dw   0
rt_stub: dw     0
epc: dw         0
label_cnt: dw   0
gcount: db      0
gtotal: dw      0
fcount: db      0
lcount: db      0
obj_mode: db    0               ; SCC .OBJ output (SCI: 0)
obj_nomain: db  0               ; OBJ module without main
obj_globase: dw 0               ; OBJ globals tail offset
; ---- struct/union + preprocessor state ----
pp_depth: db    0               ; conditional nesting
pp_act: db      1               ; current group active
                                ; else nparams + 1
pp_umask: db    0               ; predefined-undef mask
                                ; 2 local (no definition)
IF DEFINED SCI_BUILD
; SCI: fret_stid lives in scratch above the JIT stubs
; (FMAX 24 entries; the binary has no room for them).
fret_stid       equ     0dd80h
ELSE
; SCC: FMAX 24 entries live in scratch above libaddr
; instead of the binary (the base image must end below
; gtab at 07880h; written per function in pass 1 before
; any read, so no initialisation is needed).
fret_stid       equ     0dda8h
ENDIF
