; ---------------------------------------------------------------
; scdrvdef.inc - shared constants for the Scheme front-end
; driver (roadmap 158, plan B / B2).
;
; The driver lets a Scheme program act as the interactive
; front end of a JIT host (SCI today, TBI next): the
; front end lives in SCMCORE context 1 (roadmap 150),
; the user module keeps context 0, and host services are
; bound into the front end by name (roadmap 149).  The
; 141 VECTAB operations are exposed as one of those
; services.
;
; Why swapping: the frontend partition is 11,760 bytes
; and there is no contiguous free main memory for it
; while the host, the module, SCMCORE and the overlay
; are resident.  The partition therefore sits on top of
; the host image's code area (0x4000..0x6DF0; the host's
; variables live above that and stay in place), and the
; host image, the partition and (for operations that
; run module code) the SCMCORE zone are swapped through
; a fixed EMM reservation (pool pages 29..38, name
; SCDRV; see emmpool.inc) whenever a VECTAB operation
; crosses between the two worlds.  This is the explicit
; bulk-switch shape of the v2 study section 13.19, with
; EMM as the leaf store.
;
; Host glue contract (what a host must provide; SCI is
; sciovl4.z80 + scdrvstub.z80, TBI will mirror it):
;   - an overlay slot at OVLBASE (0xC800) with the
;     swap-stub command protocol (SWB at 0xDAE0, the
;     variable window 0xCE60..0xCF00, VARSAVE/RNGSAVE);
;   - VECTAB at 0xD600, FRAGBUF at 0xD640, RANGETAB at
;     0xD740, DIRBUF at 0xD500, capstk at 0xD000;
;   - a base loader load_ovl + name_ovl (the overlay
;     file loader that calls the +0 init entry);
;   - a host image at 0x4000 whose bytes below 0x6DF0
;     are immutable code/literals (variables above), so
;     the overlap region can be restored from EMM
;     without saving it back;
;   - a REPL command that swaps the driver overlay in
;     (SCI: /s, selector 2 -> SCIOVL4).
; Everything else -- the step loop, the bound services,
; split loading of Scheme definition chunks, the swap
; orchestrator -- is host-independent and lives in
; scdrvcore.inc / scdrvswap.inc.
; ---------------------------------------------------------------

SCM_BASE        equ     09000h          ; SCMCORE gate base
PART_BASE       equ     04000h          ; frontend partition
PART_SIZE       equ     11760           ; cons1536/atom384/str2048
                                        ; + GC bitmap (gate v6)
HOST_OVL_SIZE   equ     PART_SIZE       ; host overlap region
SCM_ZONE        equ     09000h          ; SCMCORE image+arenas+
SCM_ZONE_SIZE   equ     03800h          ; gate stack (to 0xC800)

; EMM swap reservation: pool pages 29..38 (SCDRV).
; Byte base = 29 * 4096 = 0x1D000.  Layout inside:
;   +0x0000 host overlap image   (0x2DF0)
;   +0x2DF0 frontend partition   (0x2DF0)
;   +0x5BE0 SCMCORE zone         (0x3800)
;   +0x93E0 swap orchestrator image (512) + driver
;           variable window save (160) at +0x95E0
EMM_SWAP_HI     equ     001h            ; 0x1D000 >> 16
EMM_HOST_LO     equ     0d000h          ; 0x1D000 & 0xFFFF
EMM_PART_LO     equ     0fde0h          ; +0x2DF0
EMM_PART_HI     equ     001h
EMM_SCM_LO      equ     02be0h          ; 0x1D000+0x5BE0=0x22BE0
EMM_SCM_HI      equ     002h
EMM_STUB_LO     equ     063e0h          ; 0x1D000+0x93E0=0x263E0
EMM_STUB_HI     equ     002h
EMM_VARS_LO     equ     065e0h          ; stub image + 512
EMM_VARS_HI     equ     002h
EMM_SPARE_LO    equ     06680h          ; 0x1D000+0x9680=0x26680
EMM_SPARE_HI    equ     002h

; EMM ports (X1): address L/M/H then data, auto-inc.
EMM_PORT_L      equ     00d00h
EMM_PORT_D      equ     00d03h

; Pool state block (work page) and the reservation slot.
EP_STATE        equ     0ec40h
EP_CAP          equ     EP_STATE + 4    ; capacity, pages
EP_XTAB         equ     EP_STATE + 160  ; extent table
EP_RSV_SLOT     equ     3               ; SCDRV reservation
EP_RSV_PAGE     equ     29
EP_RSV_PAGES    equ     10

; Trampoline seat: the free work-page span between the
; debug stub stack (ends 0xEBFF) and the pool tables
; (0xEC40).  The vec-op return lands here; the
; trampoline reloads the swap orchestrator from EMM
; (the orchestrator's capstk home may have been
; borrowed by the compiler or the overlay swap stub
; while the operation ran).
TRAMP_BASE      equ     0ec00h
TR_VARS         equ     TRAMP_BASE + 45 ; result/carry/SP/ret
TR_RES          equ     TR_VARS         ; vec result (word)
TR_CARRY        equ     TR_VARS + 2     ; vec failure flag
TR_GATE_SP      equ     TR_VARS + 3     ; host-service SP
TR_RET          equ     TR_VARS + 5     ; service return addr
TR_EXEC         equ     TR_VARS + 7     ; exec-op flag
TR_OVL_OK       equ     TR_VARS + 8     ; host overlay loaded
TR_OP           equ     TR_VARS + 9     ; VECTAB op index
TR_ARG          equ     TR_VARS + 10    ; VECTAB op argument

; Gate entry offsets (SCM_BASE + n), gate v6.
G_INIT          equ     4
G_EVAL          equ     7
G_CONOUT        equ     16              ; conout vector (word)
G_ERRBYTE       equ     3
G_RES_ADDR      equ     18
G_RES_LEN       equ     20
G_CALL_TYPED    equ     38
G_CALL_TSTR     equ     41
G_BIND          equ     53
G_UNBIND        equ     56
G_CTX_SETUP     equ     59
G_CTX_SELECT    equ     62

; Overlay swap protocol addresses (roadmap 142).
SWB             equ     0dae0h          ; swap work block
RNGSAVE         equ     0da40h          ; RANGETAB save (160)
VARSAVE         equ     0db22h          ; overlay vars save (160)
OVL_VARS        equ     0ce60h          ; overlay variable window

; Driver variable window layout (0xCE60..; the swap
; orchestrator reads vec_op/vec_arg and writes the
; result through these offsets, so the order is ABI).
DV_VEC_OP       equ     0
DV_VEC_ARG      equ     1
DV_VEC_RES      equ     3
DV_VEC_CARRY    equ     5
DV_TEXT_LEN     equ     6
DV_PEND_FLAG    equ     8
DV_PEND_NAME    equ     9               ; 11 bytes, NUL-term.
DV_SAVED_IX     equ     20
DV_SAVED_IY     equ     22
DV_XDIR         equ     24
DV_FIND_REC     equ     25
DV_FIND_SIZE    equ     27
DV_DIR_NBLK     equ     29
DV_CHUNK_REC    equ     30
DV_CHUNK_LEFT   equ     32
DV_BUF_LEN      equ     34
DV_NAME_BUF     equ     36              ; 10 bytes
DV_TARGV        equ     46              ; typed argv, 4 bytes
DV_DIR_BLK      equ     50
DV_READ_SIZE    equ     51
DV_X_MEM        equ     53
DV_HOST_SAVED   equ     58
DV_IN_CHUNK     equ     59
