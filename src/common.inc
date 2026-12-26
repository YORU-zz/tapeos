; common.inc - IOCS entry numbers and call addresses,
; shared by all targets. IOCS_BASE comes from the machine inc.
; IOCS entry numbers
I_INKEY         equ     0
I_KEYIN         equ     1
I_CONOUT        equ     2
I_PRTMSG        equ     3
I_CRLF          equ     4
I_GETLIN        equ     5
I_CLRSCR        equ     6
I_LOCATE        equ     7
I_HEXOUT        equ     8
I_HEX16         equ     9
I_TINF          equ     10
I_TDAT          equ     11
I_TWINF         equ     12
I_TWDAT         equ     13
I_TCTRL         equ     14
I_DREAD         equ     15
I_DWRITE        equ     16
I_MINIT         equ     17              ; extended IOCS (ep.31),
I_MDIR          equ     18              ; X1 only: main-memory
I_MSTORE        equ     19              ; pool (see extiocs_x1.inc)
I_BEEP          equ     21              ; PSG beep (body: X1, roadmap 26)
I_RTGET         equ     22              ; RTC read (body: X1, roadmap 26)
I_BREAK         equ     23              ; break flag (body: X1, roadmap 26)
I_RREAD         equ     24
I_RWRITE        equ     25
I_RINIT         equ     26
I_MFREE         equ     27              ; extended IOCS (ep.31), X1
I_MINFO         equ     31              ; descriptor query (all
                                        ; machines, roadmap 79)
I_ARGADR        equ     32              ; argument buffer address
                                        ; (all machines, roadmap 82)
I_SHLSVC        equ     33              ; shell service table
                                        ; registration (roadmap 163):
                                        ; HL = table address,
                                        ; A = offered version,
                                        ; B = entry capacity.
I_EPADR         equ     34              ; EMM pool service table
                                        ; address (roadmap 121,
                                        ; order/40 seat): X1
                                        ; classic only; other
                                        ; builds keep the stub
                                        ; (defined failure).
I_NMADR         equ     35              ; name-reference service
I_CURGET        equ     36              ; cursor position get
                                        ; (LOCATE counterpart,
                                        ; 2026-12-25): -> H = x,
                                        ; L = y, carry clear
                                        ; table address (roadmap
                                        ; 140, order/40 seat):
                                        ; X1 classic only; other
                                        ; builds keep the stub
                                        ; (defined failure).
ARG_MAX         equ     8               ; max argv tokens (roadmap 82)
ENVST           equ     IOCS_BASE + 0b0h ; PATH/LIBPATH/cwd state
                                        ; block header (spec
                                        ; 3.7.4): work page past
                                        ; SEQBUF, survives front
                                        ; restore / program return;
                                        ; lazily initialised by the
                                        ; ENV service (magic check).
                                        ; +0 "EV", +2 version,
                                        ; +3 flags, +4/+8 cwd LE32
                                        ; per drive.  The strings
                                        ; live in ENVEXT (below),
                                        ; not in the header block:
                                        ; DIRBUF follows at once,
                                        ; so the header cannot grow.
        IF      DEFINED TARGET_PC88
; PC-8801: the nucleus body envelope reaches into the
; 0E000h page (spec 2.2), so there is no ENVEXT span;
; the strings keep the version-1 in-header cells
; (31 chars).  No PATH/LIBPATH consumer ships there.
ENV_VER         equ     1
ENV_PATH_CELL   equ     ENVST + 12
ENV_LIB_CELL    equ     ENVST + 44
ENV_CAP         equ     31              ; max chars, excl. NUL
ENV_LIB_CAP     equ     31
ENV_SELF_CAP    equ     0               ; no self cell
ENV_CLR         equ     76              ; init clear span
        ELSE
; ENVEXT: the first 256 bytes of the work page
; (X1 0E000h, MZ 0C000h): PATH 80B, LIBPATH 48B,
; self-path 128B (2026-12-24).  Elsewhere that span is
; only a ceiling - STACKTOP / HIMEM / OUTMAX sit at its
; base and the stack and heaps grow down from there,
; SIGADDR / LASTCMD start at +256 - so it was the one
; unallocated 256-byte span common to X1 and MZ-80B.
; PATH cell 80 bytes, LIBPATH cell 48 bytes: device
; descriptors (FD0:/BIN form) at ~9-12 chars an entry
; plus ';' fit about seven PATH entries, against three
; at the old 31-char cap.  Consumers reach the strings only
; through the ENV service pointer, so the move is
; invisible to them; a version-1 state block found at
; lazy init is re-defaulted (the kernel is only ever
; replaced across a reboot, which re-defaults anyway).
; Repartitioned 2026-12-24 (OVLA migration): the
; self-path cell (ENV A=7/8/9, spec 3.7.4) takes
; the second half, PATH/LIBPATH shrink.  Breaking:
; PATH cap 127 -> 79, LIBPATH cap 127 -> 47 (the
; defaults are 17/39 chars); a longer value set
; through ENV is truncated, as before at the cap.
ENVEXT          equ     IOCS_BASE - 0400h
ENV_VER         equ     4
ENV_PATH_CELL   equ     ENVEXT
ENV_LIB_CELL    equ     ENVEXT + 80
ENV_SELF_CELL   equ     ENVEXT + 128
ENV_CAP         equ     79              ; PATH max chars
ENV_LIB_CAP     equ     47              ; LIBPATH max
ENV_SELF_CAP    equ     127             ; self-path max
ENV_CLR         equ     16              ; header+cwd clear span
                                        ; (3 drives: +4/+8/+12)
        ENDIF
SEQBUF          equ     IOCS_BASE + 080h ; TMSH ';' sequential
                                        ; execution: pending rest
                                        ; of line (48 bytes, work
                                        ; page past the IOCS table;
                                        ; empty = none). Lives in
                                        ; work-page RAM so it
                                        ; survives front restore
                                        ; after a program return.
        IF      NOT DEFINED TARGET_PC88
HAS_LASTPROG    equ     1               ; consecutive G 4000
                                        ; reload (2026-12-19)
LASTPROG        equ     ENVST + 25      ; last loaded 04000h
                                        ; program record (flat R
                                        ; by the front, PATHRUN
                                        ; search by PATHRUN), in the
                                        ; ENVST tail hole (X1:
                                        ; past the RD1 shadow at
                                        ; +16..24, before the FSM
                                        ; scratch at the last 4B;
                                        ; MZ: plain tail hole).
                                        ; +0 "LP", +2 drive,
                                        ; +3 token (10B, padded).
                                        ; PC-8801 has no hole
                                        ; (ENV v1 strings fill
                                        ; the header), so the
                                        ; reload is absent there
                                        ; and G 4000 keeps the
                                        ; entry guidance.
        ENDIF
        IF      DEFINED TARGET_X1
I_SIN           equ     28              ; serial in  (X1 only, roadmap 26)
I_SOUT          equ     29              ; serial out (X1 only, roadmap 26)
I_SPOLL         equ     30              ; serial poll (X1 only, roadmap 26)
        ENDIF

; absolute addresses of the table entries (call targets)
C_INKEY         equ     IOCS_BASE + 3 * I_INKEY
C_KEYIN         equ     IOCS_BASE + 3 * I_KEYIN
C_CONOUT        equ     IOCS_BASE + 3 * I_CONOUT
C_PRTMSG        equ     IOCS_BASE + 3 * I_PRTMSG
C_CRLF          equ     IOCS_BASE + 3 * I_CRLF
C_GETLIN        equ     IOCS_BASE + 3 * I_GETLIN
C_CLRSCR        equ     IOCS_BASE + 3 * I_CLRSCR
C_LOCATE        equ     IOCS_BASE + 3 * I_LOCATE
C_HEXOUT        equ     IOCS_BASE + 3 * I_HEXOUT
C_HEX16         equ     IOCS_BASE + 3 * I_HEX16
C_TINF          equ     IOCS_BASE + 3 * I_TINF
C_TDAT          equ     IOCS_BASE + 3 * I_TDAT
C_TWINF         equ     IOCS_BASE + 3 * I_TWINF
C_TWDAT         equ     IOCS_BASE + 3 * I_TWDAT
C_TCTRL         equ     IOCS_BASE + 3 * I_TCTRL
C_DREAD         equ     IOCS_BASE + 3 * I_DREAD
C_DWRITE        equ     IOCS_BASE + 3 * I_DWRITE
C_MINIT         equ     IOCS_BASE + 3 * I_MINIT
C_MDIR          equ     IOCS_BASE + 3 * I_MDIR
C_MSTORE        equ     IOCS_BASE + 3 * I_MSTORE
C_RREAD         equ     IOCS_BASE + 3 * I_RREAD
C_RWRITE        equ     IOCS_BASE + 3 * I_RWRITE
C_RINIT         equ     IOCS_BASE + 3 * I_RINIT
C_MFREE         equ     IOCS_BASE + 3 * I_MFREE
C_MINFO         equ     IOCS_BASE + 3 * I_MINFO
C_ARGADR        equ     IOCS_BASE + 3 * I_ARGADR
C_SHLSVC        equ     IOCS_BASE + 3 * I_SHLSVC
C_EPADR         equ     IOCS_BASE + 3 * I_EPADR
C_NMADR         equ     IOCS_BASE + 3 * I_NMADR
C_CURGET        equ     IOCS_BASE + 3 * I_CURGET
C_BEEP          equ     IOCS_BASE + 3 * I_BEEP
C_RTGET         equ     IOCS_BASE + 3 * I_RTGET
C_BREAK         equ     IOCS_BASE + 3 * I_BREAK
        IF      DEFINED TARGET_X1
C_SIN           equ     IOCS_BASE + 3 * I_SIN
C_SOUT          equ     IOCS_BASE + 3 * I_SOUT
C_SPOLL         equ     IOCS_BASE + 3 * I_SPOLL
        ENDIF

; ---------------------------------------------------------------
; Shell service table (roadmap 163, spec section 11).
; The front registers its table with C_SHLSVC at startup;
; the core fills the entries. The table header is 3 bytes
; ("SS", version), then one JP entry per service (3 bytes
; each). The front calls an entry exactly like an IOCS
; call: CALL SVC_xxx. SVCTBL is the table address, fixed
; per machine in machine_*.inc (X1: work-page RAM 0E900h,
; MZ: work-page RAM 0CC00h, PC-8801: image storage).
; ---------------------------------------------------------------
SVC_VERSION     equ     7               ; table version 7 (entry 31
                                        ; ENV: PATH/LIBPATH/cwd,
                                        ; spec 3.7.4; v6 = FS2 utility
                                        ; entries 28-30 enum/rename/
                                        ; rebuild; v5 = entries 19-27
                                        ; FS2 services, FS1 ver.1;
                                        ; v4 = entries 17-18 FS
                                        ; alloc/commit, roadmap 110;
                                        ; v3 = entry 16 scheduler, 161)
SVC_NENT        equ     32              ; entries in version 7
SVC_EXEC_ADDR   equ     SVCTBL + 3 + 3 * 0
SVC_FS_LOAD     equ     SVCTBL + 3 + 3 * 1
SVC_FS_BEGIN    equ     SVCTBL + 3 + 3 * 2
SVC_FS_DIR      equ     SVCTBL + 3 + 3 * 3
SVC_FS_WRITE    equ     SVCTBL + 3 + 3 * 4
SVC_FS_INIT     equ     SVCTBL + 3 + 3 * 5
SVC_FS_BEGINFD  equ     SVCTBL + 3 + 3 * 6
SVC_FS_FIND     equ     SVCTBL + 3 + 3 * 7
SVC_FS_PTRS     equ     SVCTBL + 3 + 3 * 8
SVC_MM_FREE     equ     SVCTBL + 3 + 3 * 9
SVC_MM_FIND     equ     SVCTBL + 3 + 3 * 10
SVC_MM_BLK      equ     SVCTBL + 3 + 3 * 11
SVC_MM_FAT      equ     SVCTBL + 3 + 3 * 12
SVC_DBG         equ     SVCTBL + 3 + 3 * 13 ; debug stub entry (S2)
SVC_TP_SKIP     equ     SVCTBL + 3 + 3 * 14 ; tape skip (S2)
SVC_TP_LOAD     equ     SVCTBL + 3 + 3 * 15 ; tape-data load into the front (S2)
SVC_SCHED       equ     SVCTBL + 3 + 3 * 16 ; cooperative scheduler (roadmap 161)
SVC_FS_ALLOC    equ     SVCTBL + 3 + 3 * 17 ; streaming allocation (roadmap 110)
SVC_FS_COMMIT   equ     SVCTBL + 3 + 3 * 18 ; streaming commit (roadmap 110)
SVC_FS2_FIND    equ     SVCTBL + 3 + 3 * 19 ; FS1 ver.1 find (spec 3.7.2)
SVC_FS2_ALLOC   equ     SVCTBL + 3 + 3 * 20 ; FS1 ver.1 alloc
SVC_FS2_COMMIT  equ     SVCTBL + 3 + 3 * 21 ; FS1 ver.1 commit
SVC_FS2_DELETE  equ     SVCTBL + 3 + 3 * 22 ; FS1 ver.1 delete
SVC_FS2_MKDIR   equ     SVCTBL + 3 + 3 * 23 ; FS1 ver.1 mkdir
SVC_FS2_RMDIR   equ     SVCTBL + 3 + 3 * 24 ; FS1 ver.1 rmdir
SVC_FS2_PATH    equ     SVCTBL + 3 + 3 * 25 ; FS1 ver.1 path resolve
SVC_FS2_LINK    equ     SVCTBL + 3 + 3 * 26 ; FS1 ver.1 hard link
SVC_FS2_FORMAT  equ     SVCTBL + 3 + 3 * 27 ; FS1 ver.1 format (explicit)
SVC_FS2_ENUM    equ     SVCTBL + 3 + 3 * 28 ; FS2 enumerate directory
SVC_FS2_RENAME  equ     SVCTBL + 3 + 3 * 29 ; FS2 rename / move file
SVC_FS2_REBUILD equ     SVCTBL + 3 + 3 * 30 ; FS2 rebuild free index
SVC_ENV         equ     SVCTBL + 3 + 3 * 31 ; PATH/LIBPATH/cwd/self
                                        ; (spec 3.7.4): A = function
                                        ; 0/1 get/set PATH, 2/3
                                        ; get/set LIBPATH, 4/5
                                        ; get/set cwd (B = drive),
                                        ; 6 reset defaults,
                                        ; 7/8/9 get/set/clear
                                        ; self-path (2026-12-24)


; ---------------------------------------------------------------
; System-call layer (roadmap 247, spec 12): RST 08H followed
; by an inline DB number. 0x00-0x23 are the IOCS seats 0-35
; themselves (dispatched through the IOCS_BASE table, so a
; replaced JP operand - a hook - is honoured); 0x40-0x5E are
; shell services 0-30 (the SVC_* order above, reached
; without SHLSVC registration except on the MZ-80K, whose
; ROM dispatcher goes through the registered SVCTBL);
; 0xF0 SYSCAP / 0xF1 SYSVER are the layer's own queries.
; Every other number is unimplemented: carry set, A kept.
; Arguments, results, register preservation and carry
; meanings are exactly the target seat/service contract.
; ---------------------------------------------------------------
SYS_SYSCAP      equ     0f0h            ; A = number to ask about
                                        ; -> A = 0 absent /
                                        ; 1 present / 2 unknown
                                        ; in v1, carry clear
SYS_SYSVER      equ     0f1h            ; -> A = layer version (1)
SYS_FS_LOAD     equ     040h + 1
SYS_FS_BEGIN    equ     040h + 2
SYS_FS_DIR      equ     040h + 3
SYS_FS_WRITE    equ     040h + 4
SYS_FS_INIT     equ     040h + 5
SYS_FS_BEGINFD  equ     040h + 6
SYS_FS_FIND     equ     040h + 7
SYS_FS_PTRS     equ     040h + 8
SYS_FS_ALLOC    equ     040h + 17
SYS_FS_COMMIT   equ     040h + 18
SYS_FS2_FIND    equ     053h            ; FS1 ver.1 services (3.7.2)
SYS_FS2_ALLOC   equ     054h
SYS_FS2_COMMIT  equ     055h
SYS_FS2_DELETE  equ     056h
SYS_FS2_MKDIR   equ     057h
SYS_FS2_RMDIR   equ     058h
SYS_FS2_PATH    equ     059h
SYS_FS2_LINK    equ     05ah
SYS_FS2_FORMAT  equ     05bh
SYS_FS2_ENUM    equ     05ch            ; utility overlay entries
SYS_FS2_RENAME  equ     05dh
SYS_FS2_REBUILD equ     05eh
SYS_ENV         equ     05fh            ; PATH/LIBPATH/cwd (3.7.4)

; ---------------------------------------------------------------
; Display / graphic layers (roadmap 248, spec 13): the
; second wave of the system-call layer. The display layer
; (0x60-0x6F) owns display control - plane visibility,
; dimensions, palette; the graphic layer (0x70-0x7F) owns
; drawing primitives into the graphics plane. Numbers not
; listed here are reserved for their layer (palette/mode
; control in 0x64-0x6F, line/blit/glyph in 0x72-0x7F, the
; graphic-driver roadmap 42 / font roadmap 136 territory)
; and answer SYSCAP 2 until implemented. SYSVER is 2 from
; this wave; a v1 kernel answers SYSCAP 2 for all of these.
; ---------------------------------------------------------------
SYS_DISP_GRAM   equ     060h            ; A = 0 hide / 1 show
                                        ; graphics plane;
                                        ; carry = no plane /
                                        ; bad argument.
                                        ; BC/DE/HL preserved
SYS_DISP_MODE   equ     062h            ; A = 40 / 80 text
                                        ; columns = 320x200 /
                                        ; 640x200 screen (the
                                        ; planes share one
                                        ; hardware width on
                                        ; the X1; roadmap 232,
                                        ; spec 13.5); clears the
                                        ; screen, cursor home.
                                        ; -> A = 0, carry clear;
                                        ; bad argument / machine
                                        ; without the mode:
                                        ; carry set, A kept.
                                        ; BC/DE/HL preserved
SYS_DISP_INFO   equ     061h            ; -> B = text cols,
                                        ; C = text rows,
                                        ; D = gram width / 8
                                        ; (X1: = B, 40/80),
                                        ; E = gram height / 8,
                                        ; A = flags (bit0 gram,
                                        ; bit1 palette ports),
                                        ; carry clear, HL kept
SYS_GRAM_EVICT  equ     063h            ; evacuate the dd-mmap
                                        ; GR0: store so the
                                        ; graphics plane can be
                                        ; acquired for display
                                        ; (inventory B3, spec
                                        ; 3.7.8/13.4): no-op
                                        ; success unless GRAMST
                                        ; owner is 'D'; then the
                                        ; store files move to
                                        ; EM0:/MM0: and the
                                        ; plane is released.
                                        ; -> A = 0, carry clear;
                                        ; refused (pin/resident/
                                        ; zombie/ref, RD on
                                        ; GRAM, no destination,
                                        ; overlay absent):
                                        ; carry set, A = 'D'.
                                        ; BC/DE/HL/IX preserved
; PM layer (2026-12-24): process-manager exec, the
; system form of the TISH/TMAKE seat swap-out.
; 0xA0-0xAF is the PM layer; unlisted numbers are
; reserved for it (spawn/wait/kill territory) and
; answer SYSCAP 2 until implemented.  SYSVER is 12
; from this layer.  The body is the .PMOVL overlay
; (src/pmovl.z80); X1 classic only, other machines
; answer the defined failure (carry set, A kept -
; PM_EXEC failure A codes are in pmovl.z80).
; ---------------------------------------------------------------
SYS_PM_EXEC     equ     0a0h            ; HL = parameter
                                        ; block (seat range,
                                        ; child, argtext,
                                        ; flags, tramp_save);
                                        ; returns A = exit
                                        ; code, carry clear;
                                        ; failure before
                                        ; launch: carry set,
                                        ; A = 0 absent /
                                        ; 1 no backing /
                                        ; 2 bad block /
                                        ; 3 nested w/o save
SYS_PM_INFO     equ     0a1h            ; -> A = swap depth
                                        ; 0..2, carry clear;
                                        ; absent: carry set,
                                        ; A = 0

SYS_GRF_CLEAR   equ     070h            ; clear graphics plane;
                                        ; carry = no plane.
                                        ; BC/DE/HL destroyed
SYS_TDISP       equ     064h            ; text-display driver
                                        ; (B20, spec 13.6):
                                        ; A = function, HL =
                                        ; param block.  Body
                                        ; is the .GFXDRV pool
                                        ; module (9000h);
                                        ; absent = carry, A=2
SYS_GRF_DRAW    equ     072h            ; graphic extension
                                        ; (B20, spec 13.6):
                                        ; A = function, HL =
                                        ; param block (.GFXDRV)
SYS_FONT        equ     092h            ; font driver (B20,
                                        ; spec 14.5): A =
                                        ; function, HL =
                                        ; param block (.GFXDRV)
SYS_GRF_POINT   equ     071h            ; HL = x, DE = y,
                                        ; A = colour (bit0 B,
                                        ; bit1 R, bit2 G;
                                        ; mono: 0 clear, else
                                        ; set); carry = no
                                        ; plane / out of range.
                                        ; BC/DE/HL destroyed

; ---------------------------------------------------------------
; PSG / PCG layers (roadmap 250, spec 14): the third wave
; of the system-call layer. The PSG layer (0x80-0x8F) owns
; sound-chip register access, tone start and mute; the PCG
; layer (0x90-0x9F) owns programmable-character pattern
; definition and its geometry query. Numbers not listed
; here are reserved for their layer (envelope/noise helpers
; in 0x83-0x8F, multi-plane / readback definition in
; 0x92-0x9F) and answer SYSCAP 2 until implemented.
; SYSVER is 3 from this wave; a v2 kernel answers SYSCAP 2
; for all of these. A machine without the hardware answers
; the defined failure (carry set, A kept); SYSCAP still
; reports the number present, as with 248's plane-less
; MZ-80K form.
; ---------------------------------------------------------------
SYS_PSG_REG     equ     080h            ; A = register 0-13,
                                        ; E = value; write one
                                        ; PSG register.
                                        ; carry = no PSG /
                                        ; bad register.
                                        ; A/BC/DE/HL preserved
SYS_PSG_TONE    equ     081h            ; A = channel 0-2,
                                        ; HL = tone period
                                        ; (12 bit), E = volume
                                        ; 0-15 (+16 = envelope).
                                        ; Sets period, volume
                                        ; and mixer tone enable
                                        ; (noise off, other
                                        ; channels kept).
                                        ; carry = no PSG /
                                        ; bad argument.
                                        ; A/BC/DE/HL preserved
SYS_PSG_MUTE    equ     082h            ; all channel volumes
                                        ; to 0. -> A = 0.
                                        ; carry = no PSG.
                                        ; BC/DE/HL preserved
SYS_PCG_DEF     equ     090h            ; A = character code,
                                        ; HL = 8 pattern bytes
                                        ; (row 0 first, bit7 =
                                        ; leftmost). Mono
                                        ; pattern; colour
                                        ; planes all receive
                                        ; it. X1: turbo
                                        ; window or classic
                                        ; raster writer
                                        ; (spec 14.2); carry
                                        ; = no path / sync
                                        ; or verify failure.
                                        ; A/BC/DE/HL preserved
SYS_PCG_INFO    equ     091h            ; -> A = flags (bit0
                                        ; PCG present, bit1
                                        ; PCG_DEF available),
                                        ; B = max code,
                                        ; C = pattern height,
                                        ; D = colour planes,
                                        ; E = 0, carry clear.
                                        ; HL preserved
