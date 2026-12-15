; fsmdef.inc - FSMOD frame constants (spec 3.7.3), shared
; by the nucleus trampoline (shellsvc.inc), the veneer
; overlay (fsmven.z80) and the test module/program.
; Format IDs: 1 = FS1 ver.1; 2 = CP/M, 3 = DOS-FAT16,
; 4 = S-OS, 5 = minix-fs;
; 7Fh = test format (FSMTST, test veneer builds only).
FSM_ABI         equ     1               ; module header ABI
FSM_CAP_HIER    equ     001h            ; hierarchy directories
FSM_CAP_FMT     equ     002h            ; utility overlay row
                                        ; (enum; format/rename/
                                        ; rebuild fallback)
FSM_CAP_FOREIGN equ     004h            ; probe w/o TOSD desc
FSM_CAP_COMPAT  equ     008h            ; compat entries 10-12
FSM_CAP_LINK    equ     010h            ; hard links
FSM_CAP_MTIME   equ     020h            ; mtime stamps
; Overlay-row caps are a dispatch-class encoding
; (the veneer's fsm_clstab), not capability bits:
FSM_CAP_WRT     equ     040h            ; alloc overlay row
                                        ; (also the single
                                        ; write-row fallback
                                        ; for every write
                                        ; class)
FSM_CAP_CMT     equ     050h            ; commit overlay row
FSM_CAP_DEL     equ     044h            ; delete/rmdir row
FSM_CAP_MKL     equ     041h            ; mkdir/link row
; Module entry indices (JP table at seat + 8).
FSM_E_PROBE     equ     0
FSM_E_FIND      equ     1
FSM_E_ALLOC     equ     2
FSM_E_COMMIT    equ     3
FSM_E_DELETE    equ     4
FSM_E_MKDIR     equ     5
FSM_E_RMDIR     equ     6
FSM_E_PATH      equ     7
FSM_E_LINK      equ     8
FSM_E_FORMAT    equ     9
FSM_E_CPFIND    equ     10
FSM_E_CPWRITE   equ     11
FSM_E_CPLOAD    equ     12
FSM_E_ENUM      equ     13
FSM_E_RENAME    equ     14
FSM_E_REBUILD   equ     15
; Veneer overlay entries (index in C at the trampoline).
FSM_V_DISPATCH  equ     0
FSM_V_PROBE     equ     1
FSM_V_CPFIND    equ     2
FSM_V_CPLOAD    equ     3
FSM_V_CPFW      equ     4
FSM_V_CPCOMMIT  equ     5
FSM_V_DEFAULT   equ     6
; Core table offsets (nucleus -> veneer, copied at entry):
; routine addresses first, then cell addresses. The
; veneer cannot know nucleus label addresses (the nucleus
; relocates and single-image builds differ), so every
; nucleus routine/cell it touches goes through this table,
; the DBGOVL pattern (dbgstub.inc).
FSM_T_BEGIN2    equ     0               ; fs_begin2 routine
FSM_T_MAGIC4    equ     2               ; magic4 routine
FSM_T_ENSURE    equ     4               ; fsm_ensure_raw routine
FSM_T_FSMODE    equ     6
FSM_T_FSDRV     equ     8
FSM_T_FSNBLK    equ     10
FSM_T_FSDSTART  equ     12
FSM_T_FSCAP     equ     14
FSM_T_CUR       equ     16
FSM_T_PEND      equ     18
FSM_T_GATE      equ     20
FSM_T_DIRBLK    equ     22
FSM_T_FWOP      equ     24
FSM_T_FWLOAD    equ     26
FSM_T_FWLEN     equ     28
FSM_T_FWSEC     equ     30
FSM_T_FWADDR    equ     32
FSM_T_FWSTART   equ     34
FSM_T_FROVR     equ     36
FSM_T_FRSTART   equ     38
FSM_T_SIZE      equ     40
FSM_CAP_FMTO    equ     080h            ; format overlay row
FSM_CAP_RBO     equ     082h            ; rename/rebuild row
