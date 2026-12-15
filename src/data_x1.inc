; data_x1.inc - X1 variables and messages.
; ---------------------------------------------------------------
; Data
; ---------------------------------------------------------------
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
cur_attr:
        db      07h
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
sc_src:
        dw      0
sc_dst:
        dw      0
sc_tc:
        db      0
sc_ta:
        db      0
tp_byte:
        db      0
tp_shadow:
        db      0
tp_zcnt:
        db      0
tp_cksum:
        dw      0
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
kb_tmp:
        db      0
fd_rec:
        dw      0
fd_buf:
        dw      0
fd_cmd:
        db      0
fd_sec:
        db      0
fd_side:
        db      0
fd_trk:
        db      0
fd_bcnt:
        db      0
fd_media:
        db      0               ; FDC media selection as the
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
        ENDIF
        ENDIF
rd_req:
        dw      0
rd_blk:
        dw      0
rd_buf:
        dw      0
rd_cnt:
        db      0
rd_dir:
        db      0                       ; RREAD 0 / RWRITE 1
        IF      NOT DEFINED FRONT_SEPARATE
cur_drv:
        db      0                       ; 0 = FD, 1 = RAMDISK (M5)
        ENDIF
fs_cap:
        dw      MAXREC
        IF      NOT DEFINED FRONT_SEPARATE
dirblk:         db      0
        ENDIF
fs_drv:         db      0
        IF      NOT DEFINED FRONT_SEPARATE
fs_mode:        db      0
        ENDIF
fsm_cur:        dw      0               ; mounted FSMOD registry
                                        ; row (spec 3.7.3; valid
                                        ; while fs_mode >= 3)
fsm_pend:       dw      0               ; FSMOD row of a pending
                                        ; compat ALLOC, 0 = none
fsm_gate:       db      0               ; fsm_probe gate in flight
        IF      NOT DEFINED FRONT_SEPARATE
fs_nblk:        db      1
        ENDIF
fs_expblk:      db      8
fs_dstart:      dw      0
fs_idxrec:      dw      0
fw_eblk:        db      0
        IF      NOT DEFINED NUCLEUS
ri_savdrv:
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
fw_start:
        dw      0
fw_entry:
        dw      0
fw_rec:
        dw      0
fw_ptr:
        dw      0
fw_cnt:
        dw      0
fw_newfree:
        dw      0
fr_start:
        dw      0
fr_size:
        dw      0
fr_ptr:
        dw      0
fr_rec:
        dw      0
fr_rem:
        db      0
fr_full:
        db      0
        IF      NOT DEFINED FRONT_SEPARATE
fr_ovr:                         ; roadmap 83: R override (0 = none)
        dw      0
        ENDIF
; The kf_* kanji work area and font data used to live here;
; they moved into the KANJI TOSD program (roadmap 26 -
; the shell's K command was demoted to a disk program).

sig_text:
        db      "TAPEOS-M2-SHELL"

msg_title:
        db      "T A P E O S", 13, 10, 0
msg_sub:
        db      "X1 SINGLETASK OS - MONITOR SHELL", 13, 10
        db      "IOCS TABLE AT 0E400H", 13, 10, 0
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
        db      "H D E M G T S A F W R U I C X V N Z L", 13, 10
        ELSE
        db      "H D E M G T S A F W R U I C X V N L", 13, 10
        ENDIF
        db      "; SEPARATES COMMANDS ON ONE LINE", 13, 10
        db      "FULL HELP IS THE 'HELP' PROGRAM ON DISK", 13, 10
        db      "KANJI IS THE 'KANJI' PROGRAM ON DISK", 0
msg_tload:
        db      " LOADED", 13, 10, 0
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
msg_fdtag:
        db      "FD:", 13, 10, 0
msg_go4000:
        db      "4000 IS THE SHELL - R <PROG> FIRST", 13, 10, 0
msg_rdtag:
        db      "RAMDISK:", 13, 10, 0
msg_rdmax:
        db      "MAX ", 0
msg_rdnone:
        db      "RAMDISK NOT INITIALIZED", 13, 10, 0
msg_rdpre:
        db      "RAMDISK ", 0
msg_rdsuf:
        db      " BLOCKS (X256 BYTES)", 13, 10, 0
        IF      DEFINED EXTIOCS
msg_rdbem:
        db      "BACKING: EMM", 13, 10, 0
msg_rdbmm:
        db      "BACKING: MEM", 13, 10, 0
        ENDIF
rd_sigtext:
        db      "RD-OK"
        ENDIF

