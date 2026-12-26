; machine_x1.inc - X1 machine constants (see tapeos.z80).
SPACE_CODE      equ     020h            ; raw VRAM code of blank
LOADADDR        equ     02000h
IOCS_BASE       equ     0e400h
SIGADDR         equ     0e100h          ; harness signature
LASTCMD         equ     0e110h          ; 32 bytes: last command line
KEYLOGN         equ     0e13fh          ; 1 byte: logged key count
KEYLOG          equ     0e140h          ; 64 bytes: accepted key codes
GTLED_SEAT      equ     0e180h          ; GTLEDIT engine default seat (roadmap 175): 0e180h..0e2ffh
GTLED_PTR       equ     0ea0ch          ; GTLEDIT engine base pointer cell (2026-12-23 kernel
                                        ; separation): 0 = none yet (GETLIN self-heals to its
                                        ; dummy header / adopts a manually loaded seat image);
                                        ; loaders publish the engine base here and every
                                        ; consumer (GETLIN, HISTMOD, SCC/SCI, shell, init,
                                        ; USE) reaches the engine through it, so the seat is
                                        ; a placement default, not an ABI. Debug-mailbox
                                        ; hole past the INIT cells (0EA08h..0EA0Bh); boot
                                        ; clears it. X1 only address; MZ/PC-8801 have their
                                        ; own cells in their machine files.
GTLED_INHIBIT   equ     GTLED_PTR + 2   ; history-inhibit cell: a program that overwrites
                                        ; the EPOOL seat (SCC/SCI) sets it so GETLIN clears
                                        ; the header history flag; the shell clears it at
                                        ; the prompt. Boot clears it.
LINEBUF         equ     0e300h          ; shell line input buffer
SUBBUF          equ     0e380h          ; scratch (tape info block)
STACKTOP        equ     0e000h
SUBCPU          equ     01900h          ; 80C49 data port
PPIB            equ     01a01h          ; 8255 port B
PPIC            equ     01a02h          ; 8255 port C (bit0 = tape out)
TAPEBUF         equ     0e380h          ; tape info block (shares SUBBUF)
KBBUF           equ     0e340h          ; 16-byte key ring buffer (M4)
KBHEAD          equ     0e350h          ; ring write index (0..15)
KBTAIL          equ     0e351h          ; ring read index (0..15)
KBPREV          equ     0e352h          ; last code seen by any poller
POLLVEC         equ     0e353h          ; polling-hook vector (roadmap 104,
                                        ; spec 2.9): 0 = inactive, else the
                                        ; KEYIN wait loop calls it per poll
GTLIN_ACT       equ     0e355h          ; 1 while GETLIN waits in KEYIN (104)
GTLIN_X         equ     0e356h          ; cursor column at that wait (104)
GTLIN_Y         equ     0e357h          ; cursor row at that wait (104)
NAMEBUF         equ     0e358h          ; FD file name (10 chars, padded)
TNAMEBUF        equ     0e368h          ; tape program name (13, padded)
DIRBUF          equ     0e500h          ; FD directory sector (256 bytes)
ARGBUF          equ     0e600h          ; command-line argument buffer (64 bytes, roadmap 82)
FNTBUF          equ     0e800h          ; Misaki font sector cache (256 bytes)
KFSIG           equ     0e6d0h          ; K writes "MSK8-OK" here on success
EMM_L           equ     00d00h          ; EMM address bits 0..7 (M5)
EMM_M           equ     00d01h          ; EMM address bits 8..15
EMM_H           equ     00d02h          ; EMM address bits 16..23
EMM_D           equ     00d03h          ; EMM data (auto-increment)
RDSIG           equ     0e6e0h          ; "RD-OK" + blocks (harness)
IDXBUF          equ     0e700h              ; FS1 free index buffer (spec 2.2)
MEMBASE         equ     09000h              ; main-memory pool base (spec 2.5)
MEMMAXB         equ     64                  ; pool blocks (16 KB)
MEMDIR          equ     MEMBASE             ; block 0: directory
MEMFAT          equ     MEMBASE + 256       ; block 1: FAT
        IF      NOT DEFINED FRONT_IMAGE
SVCTBL          equ     0e900h              ; shell service table
                                        ; (roadmap 163, spec 11):
                                        ; work-page RAM 0E900h..0E932h
                                        ; (51 bytes: 3B header +
                                        ; 16 entries x 3B, version 2).
                                        ; S1 placement (single-image
                                        ; builds and the YAHBI
                                        ; variant). The separated
                                        ; front image carries its own
                                        ; table in-image (front_x1.z80)
                                        ; and does not use this equate.
        ENDIF
; Roadmap 163-S2: cells shared by the service nucleus and
; the CLI front live in work-page RAM (the front image holds
; no state of its own, so a program that overwrites the
; front cannot lose them). They occupy 0E900h..0E91Ah
; (27 bytes) in the separated build only; the single-image
; builds keep the same cells as image labels (data_x1.inc /
; extiocs_x1.inc). The table hole 0E91Bh..0E932h stays free.
        IF      DEFINED FRONT_SEPARATE
FRONT_CELL      equ     0e900h
cur_x           equ     FRONT_CELL + 0      ; cursor column
cur_y           equ     FRONT_CELL + 1      ; cursor row (cur_x + 1)
rd_blocks       equ     FRONT_CELL + 2      ; configured RAMDISK blocks (2B)
cur_drv         equ     FRONT_CELL + 4      ; current drive (0 = FD, 1 = RAMDISK)
dirblk          equ     FRONT_CELL + 5      ; current directory block
fs_nblk         equ     FRONT_CELL + 6      ; directory blocks on this volume
fw_addr         equ     FRONT_CELL + 7      ; FS_WRITE source (2B)
fw_len          equ     FRONT_CELL + 9      ; FS_WRITE length (2B)
fw_sec          equ     FRONT_CELL + 11     ; FS_WRITE sector count (2B)
mm_nptr         equ     FRONT_CELL + 13     ; pool scratch (2B)
mm_src          equ     FRONT_CELL + 15     ; pool scratch (2B)
mm_ent          equ     FRONT_CELL + 17     ; pool scratch (2B)
mm_b            equ     FRONT_CELL + 19     ; pool scratch (1B)
mm_rem          equ     FRONT_CELL + 20     ; pool scratch (2B)
mm_ptr          equ     FRONT_CELL + 22     ; pool scratch (2B)
mm_tgt          equ     FRONT_CELL + 24     ; pool scratch (2B)
mm_sub          equ     FRONT_CELL + 26     ; pool scratch (1B)
        IF      DEFINED EMMPOOL
rd_base         equ     FRONT_CELL + 27     ; RAMDISK base block
                                        ; in EMM (2B, roadmap
                                        ; 121): 0 = the classic
                                        ; base at EMM 0; the I
                                        ; command's name form
                                        ; sets it from the pool
        ENDIF
; Roadmap 178: RAMDISK backing switch (X1 classic only).
; rd_back is the live backing (0 = EMM, 1 = main-memory
; pool); rd_reqback is the backing the I command asks
; RINIT for -- RINIT reconciles the two, so a failed
; switch leaves the live configuration untouched.
; rd_mmstart is the pool-block head of the RAMDISK chain
; (valid while rd_back = 1; 0 = no chain). The three
; cells sit in the free table hole (0E91Dh..0E91Fh).
rd_back         equ     FRONT_CELL + 29     ; live backing (1B)
rd_mmstart      equ     FRONT_CELL + 30     ; chain head (1B)
rd_reqback      equ     FRONT_CELL + 31     ; requested backing (1B)
fw_load         equ     FRONT_CELL + 32     ; FS_WRITE/ALLOC recorded load
                                        ; address (2B, roadmap 110)
fr_ovr          equ     FRONT_CELL + 34     ; R load-address override
                                        ; (2B, roadmap 83; 0 = none)
fs_mode         equ     FRONT_CELL + 36     ; mounted volume mode
rd_gbank        equ     FRONT_CELL + 37     ; GRAM segment storage
                                        ; bank access bit (0/10h,
                                        ; roadmap 194; set by the
                                        ; I G setup from GWDRV info)
rd_gsav         equ     FRONT_CELL + 38     ; saved screen-mode byte
rd_unit         equ     0e4c0h             ; active RAMDISK unit
                                        ; (0 = RD0, 1 = RD1;
                                        ; 2026-12-17). ENVST
                                        ; header hole +16: the
                                        ; ENV lazy init clears
                                        ; only +0..15, so the
                                        ; shadow below survives
                                        ; an ENV reset. Boot
                                        ; clears both.
rd_shadow       equ     0e4c1h             ; inactive unit state
                                        ; (8B: blocks, base,
                                        ; back, mmstart,
                                        ; reqback, gbank)
                                        ; during a GRAM transfer
cur_attr        equ     0e13eh             ; console attribute
                                        ; (roadmap 194: shared
                                        ; cell in the LASTCMD tail
                                        ; hole so the front banner
                                        ; can set the blue title;
                                        ; boot initialises it to 7)
                                        ; (1B; >= 3 = FSMOD
                                        ; format, spec 3.7.3;
                                        ; shared so the front's
                                        ; F can branch on it)
        ENDIF
; Roadmap 121: EMM pool. The driver body is a boot-loaded
; resident module at EP_DRVBASE (see epadr.inc / epool.z80);
; its tables live in the free work-page span
; 0EC40h..0EF9Fh, 864 bytes (spec 2.4 documents the layout).
EP_DRVBASE      equ     0d000h          ; driver resident area
EPWORK          equ     0ec40h
EP_STATE        equ     EPWORK              ; state block (32 B)
EP_UTAB         equ     EPWORK + 32         ; users (16 x 8 B)
EP_XTAB         equ     EPWORK + 160        ; extents (32 x 12 B)
EP_NTAB         equ     EPWORK + 544        ; name ledger (16 x 20 B)
EP_MAXUSER      equ     16
EP_MAXEXT       equ     32
EP_MAXLED       equ     16
EP_UTAB_LEN     equ     128
EP_NTAB_LEN     equ     320
NM_TAB_OFF      equ     28              ; name-reference table
                                        ; offset from ep_table
                                        ; (roadmap 140): 2 + 13
                                        ; words; nm_table must
                                        ; follow ep_table in
                                        ; emmpool.inc
RHIOBUF         equ     0e933h              ; RHIO frame buffer
                                        ; (128 bytes, 0E933h..0E9B2h):
                                        ; the ep56 remote debugger's
                                        ; frame buffer (roadmap 26).
                                        ; Was the shell's resident
                                        ; Scheme seat (128 zero bytes
                                        ; in serial_x1.inc), removed
                                        ; in roadmap 163-S1; the
                                        ; buffer followed the service
                                        ; table (S1: 0E92Ah, 42-byte
                                        ; table). S2 moves it past
                                        ; the 51-byte version-2 table
                                        ; (0E900h..0E932h) so the
                                        ; single-image variant's RAM
                                        ; table never overlaps it.
                                        ; X1 only.
FSMPB           equ     0e9c0h          ; FSMOD parameter block
                                        ; (64 bytes, 0E9C0h..0E9FFh,
                                        ; spec 3.7.3): the FS2
                                        ; services' argument/result
                                        ; block, in work-page RAM so
                                        ; the ALLOC/COMMIT pending
                                        ; state survives module
                                        ; eviction. X1 only.
FS2PB           equ     FSMPB           ; old name (spec 3.7.2)
FSMSCR          equ     RHIOBUF         ; FSMOD module scratch
                                        ; (141 bytes, 0E933h..0E9BFh:
                                        ; RHIOBUF plus the hole up
                                        ; to FSMPB; a module call
                                        ; destroys the RHIO frame
                                        ; buffer, and in single-image
                                        ; builds the service-table
                                        ; tail that overlaps it
                                        ; (entries 17+; the RST form
                                        ; is unaffected))
FS2_SEAT        equ     EP_DRVBASE      ; FSMOD main-module seat (the
                                        ; driver resident area, shared
                                        ; with EPOOL by eviction)
FSMVEN_SEAT     equ     0efa0h          ; FSMVEN veneer overlay seat
                                        ; (the DBGOVL seat, shared
                                        ; by eviction, spec 3.7.3)
RDMAX           equ     256             ; classic RAMDISK area blocks
                                        ; (64 KB, EMM pages 0-15
                                        ; RDSK reservation). Since
                                        ; the 2026-12-17 limit lift
                                        ; this is no longer the
                                        ; RAMDISK size cap on an
                                        ; EMM pool extent (spec
                                        ; 2.4); it still bounds the
                                        ; classic base-0 area and
                                        ; the GRAM composite.
        IF      NOT DEFINED KCFG_RAMDISK_NOVEL64
KCFG_RAMDISK_NOVEL64 equ 0              ; KernelConfig RAMDISK key
                                        ; (kcgen.py): 1 = exhibit-A
                                        ; build, the in-fiction
                                        ; 64 KB cap applies even
                                        ; on a pool extent; 0 =
                                        ; exhibit B/C, cap lifted
                                        ; (build.sh passes --equ)
        ENDIF
FDCR            equ     00ff8h          ; FDC command/status register
FDTR            equ     00ff9h          ; FDC track register
FDSR            equ     00ffah          ; FDC sector register
FDDR            equ     00ffbh          ; FDC data register
FDNO            equ     00ffch          ; drive / side / motor select
DIRREC          equ     32              ; directory record number
DATAREC0        equ     48              ; first file-data record
MAXREC          equ     1280            ; 2D: 80 units x 16 records (320 KB)
MAXREC2HD       equ     2464            ; 2HD: 77 cyl x 32 records reachable
                                        ; (roadmap 180; spec 3.7.1)
SCRW            equ     40
SCRH            equ     25
scr_h           equ     0e47eh          ; current text rows
scr_w           equ     0e47fh          ; current text columns
                                        ; (40 or 80, roadmap 232,
                                        ; spec 13.5): console-layer
                                        ; state in the IOCS-table
                                        ; tail hole (SEQBUF at
                                        ; 0E480h); boot sets 40x25,
                                        ; SYS_DISP_MODE switches
                                        ; the columns and the
                                        ; font/TDISP driver the
                                        ; rows (25/16/12 by cell
                                        ; height 8/12/16, spec
                                        ; 13.6; 2026-12-26).  The
                                        ; pair is adjacent so
                                        ; DISP_INFO reads both
                                        ; with one pointer walk;
                                        ; pt_ch moved to the
                                        ; GRF_POINT scratch cell
                                        ; 0E478h (shellsvc.inc)

