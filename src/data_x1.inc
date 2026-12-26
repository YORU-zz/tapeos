; data_x1.inc - X1 variables and messages.
; ---------------------------------------------------------------
; Data
; ---------------------------------------------------------------
; Roadmap 194 nucleus shrink: transient scratch cells
; (sc_*/tp_*/kb_tmp/fd_*/rd_*/fw_*/fr_* below) live in
; documented work-page holes in the nucleus build only
; (0E130h LASTCMD tail hole, 0E375h TNAMEBUF tail hole,
; 0E470h IOCS-table tail hole, 0E6F5h GRAMST tail,
; 0E927h shared-cell tail hole), freeing image bytes for
; the GRAM RAMDISK segment. Every such cell is written
; before it is read within one kernel call, except
; fd_media, which boot initialises to 0 (2D). The front
; and single-image builds keep their image labels.
; NOTE: cur_y must stay at cur_x + 1 - the GTLEDIT engine
; (roadmap 175) reads cur_y through the cur_x pointer.
; In the separated build (roadmap 163-S2) cur_x/cur_y are
; work-RAM equates (machine_x1.inc); the labels live here
; only for the single-image builds.
        IF      NOT DEFINED FRONT_SEPARATE
cur_x:
        db      0
cur_y:
        db      0
        ENDIF
        IF      NOT DEFINED FRONT_SEPARATE
cur_attr:
        db      07h
        ENDIF
; Roadmap 110 nucleus shrink: dump_ptr / scm_args /
; tp_named / sv_* / ri_savdrv are front-only cells (their
; only users are cmd_core / cmd_tape / cmd_media and
; parse_tname_d); the front image carries its own copy of
; this file, so the nucleus omits them.
        IF      NOT DEFINED NUCLEUS
dump_ptr:
        dw      LOADADDR
scm_args:       dw      0               ; L command argument text (87)
        ENDIF
        IF      DEFINED NUCLEUS
sc_src equ     0e130h
        ELSE
sc_src:
        dw      0
        ENDIF
        IF      DEFINED NUCLEUS
sc_dst equ     0e132h
        ELSE
sc_dst:
        dw      0
        ENDIF
        IF      DEFINED NUCLEUS
sc_tc equ     0e134h
        ELSE
sc_tc:
        db      0
        ENDIF
        IF      DEFINED NUCLEUS
sc_ta equ     0e135h
        ELSE
sc_ta:
        db      0
        ENDIF
        IF      DEFINED NUCLEUS
tp_byte equ     0e136h
        ELSE
tp_byte:
        db      0
        ENDIF
        IF      DEFINED NUCLEUS
tp_shadow equ     0e137h
        ELSE
tp_shadow:
        db      0
        ENDIF
        IF      DEFINED NUCLEUS
tp_zcnt equ     0e138h
        ELSE
tp_zcnt:
        db      0
        ENDIF
        IF      DEFINED NUCLEUS
tp_cksum equ     0e139h
        ELSE
tp_cksum:
        dw      0
        ENDIF
        IF      NOT DEFINED NUCLEUS
tp_named:
        db      0
sv_addr:
        dw      0
sv_len:
        dw      0
sv_append:
        db      0
sv_name:
        db      "TAPEOS"
sv_ext:
        db      "Sys"
        ENDIF
        IF      DEFINED NUCLEUS
kb_tmp equ     0e13bh
        ELSE
kb_tmp:
        db      0
        ENDIF
; fd_rec/fd_buf were IOCS-table tail hole cells
; (0E46Ch/0E46Eh) until CURGET took IOCS seat 36
; there (2026-12-25); they are image labels again
; in every build (+4 bytes).
fd_rec:
        dw      0
fd_buf:
        dw      0
        IF      DEFINED NUCLEUS
fd_cmd equ     0e470h
        ELSE
fd_cmd:
        db      0
        ENDIF
        IF      DEFINED NUCLEUS
fd_sec equ     0e471h
        ELSE
fd_sec:
        db      0
        ENDIF
        IF      DEFINED NUCLEUS
fd_side equ     0e472h
        ELSE
fd_side:
        db      0
        ENDIF
        IF      DEFINED NUCLEUS
fd_trk equ     0e473h
        ELSE
fd_trk:
        db      0
        ENDIF
        IF      DEFINED NUCLEUS
fd_bcnt equ     0e474h
        ELSE
fd_bcnt:
        db      0
        ENDIF
        IF      DEFINED NUCLEUS
fd_media equ     0e475h
        ELSE
fd_media:
        db      0               ; FDC media selection as the
        ENDIF
                                ; driver last set it (roadmap
                                ; 179): 0 = 2D (the reset
                                ; state), 1 = 2HD
        IF      NOT DEFINED FRONT_SEPARATE
rd_blocks:
        dw      0                       ; configured RAMDISK blocks
        IF      DEFINED EMMPOOL
rd_base:
        dw      0                       ; RAMDISK base block in
                                        ; EMM (roadmap 121)
        ENDIF
; Roadmap 178: backing switch cells (single-image builds
; only; the separated build uses the FRONT_CELL equates
; in machine_x1.inc). Initial values are the EMM default.
; X1 classic only (EXTIOCS): the other machines have no
; main-memory pool, so the cells do not exist there.
        IF      DEFINED EXTIOCS
rd_back:
        db      0                       ; live backing: 0 = EMM,
                                        ; 1 = main-memory pool
rd_mmstart:
        db      0                       ; chain head (0 = none)
rd_reqback:
        db      0                       ; requested backing
rd_gbank:
        db      0                       ; GRAM segment bank bit
rd_gsav:
        db      0                       ; saved screen-mode byte
        ENDIF
        ENDIF
        IF      DEFINED NUCLEUS
rd_req equ     0e927h
        ELSE
rd_req:
        dw      0
        ENDIF
        IF      DEFINED NUCLEUS
rd_blk equ     0e929h
        ELSE
rd_blk:
        dw      0
        ENDIF
        IF      DEFINED NUCLEUS
rd_buf equ     0e92bh
        ELSE
rd_buf:
        dw      0
        ENDIF
        IF      DEFINED NUCLEUS
rd_cnt equ     0e92dh
        ELSE
rd_cnt:
        db      0
        ENDIF
        IF      DEFINED NUCLEUS
rd_dir equ     0e92eh
        ELSE
rd_dir:
        db      0                       ; RREAD 0 / RWRITE 1
        ENDIF
        IF      NOT DEFINED FRONT_SEPARATE
cur_drv:
        db      0                       ; 0 = FD, 1 = RAMDISK (M5)
        ENDIF
fs_cap:
        dw      MAXREC
        IF      NOT DEFINED FRONT_SEPARATE
dirblk:         db      0
        ENDIF
        IF      DEFINED NUCLEUS
fs_drv          equ     0e932h         ; 232 shrink hole cell
                                        ; (shared-cell tail;
                                        ; fs_begin writes it
                                        ; before any read)
        ELSE
fs_drv:         db      0
        ENDIF
        IF      NOT DEFINED FRONT_SEPARATE
fs_mode:        db      0
        ENDIF
        IF      DEFINED NUCLEUS
fsm_cur         equ     0e2e9h         ; mounted FSMOD registry
                                        ; row (2B, spec 3.7.3;
                                        ; valid while fs_mode
                                        ; >= 3; 232 hole cell)
fsm_pend        equ     0e2ebh         ; FSMOD row of a pending
                                        ; compat ALLOC (2B),
                                        ; 0 = none
fsm_gate        equ     0e2edh         ; fsm_probe gate in flight
        ELSE
fsm_cur:        dw      0
fsm_pend:       dw      0
fsm_gate:       db      0
        ENDIF
        IF      NOT DEFINED FRONT_SEPARATE
fs_nblk:        db      1
        ENDIF
        IF      DEFINED NUCLEUS
fs_expblk       equ     0e37fh         ; TNAMEBUF/fw tail hole;
                                        ; fs_setup writes it
                                        ; before any read
        ELSE
fs_expblk:      db      8
        ENDIF
        IF      DEFINED NUCLEUS
fs_dstart       equ     0e2eeh         ; 232 shrink hole cells
fs_idxrec       equ     0e2f0h         ; (GTLEDIT seat tail)
fw_eblk         equ     0e6ffh         ; GRAMST/fr tail hole;
                                        ; written before read
        ELSE
fs_dstart:      dw      0
fs_idxrec:      dw      0
fw_eblk:        db      0
        ENDIF
        IF      NOT DEFINED NUCLEUS
ri_savdrv:
        db      0
ri_savdrv2:
        db      0
ri_unit:
        db      1                       ; I/U target drive
ri_form:
        db      0                       ; 1 = extent-backed
ri_bigsz:
        dw      0
ri_bigfreed:
        db      0
        ENDIF
dir_magic:
        db      "TOSD"
idx_magic:      db      "TOSF"
        IF      NOT DEFINED FRONT_SEPARATE
fw_addr:
        dw      0
fw_len:
        dw      0
fw_sec:
        dw      0
fw_load:
        dw      0
        ENDIF
        IF      DEFINED NUCLEUS
fw_start equ     0e375h
        ELSE
fw_start:
        dw      0
        ENDIF
        IF      DEFINED NUCLEUS
fw_entry equ     0e377h
        ELSE
fw_entry:
        dw      0
        ENDIF
        IF      DEFINED NUCLEUS
fw_rec equ     0e379h
        ELSE
fw_rec:
        dw      0
        ENDIF
        IF      DEFINED NUCLEUS
fw_ptr equ     0e37bh
        ELSE
fw_ptr:
        dw      0
        ENDIF
        IF      DEFINED NUCLEUS
fw_cnt equ     0e37dh
        ELSE
fw_cnt:
        dw      0
        ENDIF
        IF      DEFINED NUCLEUS
fw_newfree equ     0e13ch
        ELSE
fw_newfree:
        dw      0
        ENDIF
        IF      DEFINED NUCLEUS
fr_start equ     0e6f5h
        ELSE
fr_start:
        dw      0
        ENDIF
        IF      DEFINED NUCLEUS
fr_size equ     0e6f7h
        ELSE
fr_size:
        dw      0
        ENDIF
        IF      DEFINED NUCLEUS
fr_ptr equ     0e6f9h
        ELSE
fr_ptr:
        dw      0
        ENDIF
        IF      DEFINED NUCLEUS
fr_rec equ     0e6fbh
        ELSE
fr_rec:
        dw      0
        ENDIF
        IF      DEFINED NUCLEUS
fr_rem equ     0e6fdh
        ELSE
fr_rem:
        db      0
        ENDIF
        IF      DEFINED NUCLEUS
fr_full equ     0e6feh
        ELSE
fr_full:
        db      0
        ENDIF
        IF      NOT DEFINED FRONT_SEPARATE
fr_ovr:                         ; roadmap 83: R override (0 = none)
        dw      0
        ENDIF
; The kf_* kanji work area and font data used to live here;
; they moved into the KANJI TOSD program (roadmap 26 -
; the shell's K command was demoted to a disk program).

sig_text:
        db      "TAPEOS-M2-SHELL"

        IF      NOT DEFINED NUCLEUS
msg_title:
        db      "T A P E O S", 13, 10, 0
msg_sub:
        db      "X1 SINGLETASK OS - MONITOR SHELL", 13, 10
        db      "IOCS TABLE AT 0E400H", 13, 10, 0
        ENDIF
; Roadmap 163-S2: the messages below are front-only (the
; nucleus never prints them). They live in the front image
; (and in the single-image builds) but are omitted from the
; nucleus image, so the nucleus fits below 04000h (the
; front's load address): the nucleus image must end before
; the front loads over 04000h. Guarded by NUCLEUS, defined
; only by the nucleus master (tapeos.z80).
        IF      NOT DEFINED NUCLEUS
msg_prompt:
        db      13, 10, "> ", 0
msg_err:
        db      "?", 0
msg_ver:
        db      "TAPEOS M5 - OUROBO/ROS REPRO PROJECT", 0
msg_help:
        IF      DEFINED EMMPOOL
        db      "H D G T S A F W R U I Q C B M X V N Z L", 13, 10
        db      "PIN [NAME] / UNPIN NAME: MM0: SWAP LOCK", 13, 10
        ELSE
        db      "H D G T S A F W R U I Q C B X V N L", 13, 10
        ENDIF
        db      "; SEPARATES COMMANDS ON ONE LINE", 13, 10
        db      "FULL HELP IS THE 'HELP' PROGRAM ON DISK", 13, 10
        db      "KANJI IS THE 'KANJI' PROGRAM ON DISK", 0
msg_tload:
        db      " LOADED", 0
msg_tsave:
        db      "SAVED TO TAPE", 13, 10, 0
msg_fdsave:
        db      " SAVED", 13, 10, 0
msg_nofile:
        db      "NO FILES", 13, 10, 0
msg_demo:
        db      "DEMO IS ON DISK: R DEMO1, THEN G", 13, 10, 0
msg_drv0:
        db      "DRIVE 0: FD", 13, 10, 0
msg_drv1:
        db      "DRIVE 1: RAMDISK", 13, 10, 0
msg_drv2:
        db      "DRIVE 2: RAMDISK RD1", 13, 10, 0
msg_fdtag:
        db      "FD:", 13, 10, 0
msg_go4000:
        db      "4000 IS THE SHELL", 13, 10
        db      "R SHOWS THE ENTRY", 13, 10, 0
msg_rdtag:
        db      "RAMDISK:", 13, 10, 0
msg_rdmax:
        db      "MAX ", 0
msg_rdnone:
        db      "RAMDISK RD0 NOT INITIALIZED", 13, 10, 0
msg_rdnone2:
        db      "RAMDISK RD1 NOT INITIALIZED", 13, 10, 0
msg_rdpre:
        db      "RAMDISK RD0 ", 0
msg_rdpre2:
        db      "RAMDISK RD1 ", 0
msg_rdsuf:
        db      " BLOCKS (X256 BYTES)", 13, 10, 0
        IF      DEFINED EXTIOCS
msg_rdbem:
        db      "BACKING: EMM", 13, 10, 0
msg_rdbmm:
        db      "BACKING: MEM", 13, 10, 0
msg_rdbgr:
        db      "BACKING: GRAM+MEM", 13, 10, 0
        ENDIF
rd_sigtext:
        db      "RD-OK"
        ENDIF

