; dbgdef.inc - shared definitions for the resident debug
; stub core (dbgstub.inc, in the nucleus) and its loaded
; interactive part (dbgovl.z80, the TOSD file DBGOVL).
; Split out in roadmap 109 (debug stub separation): the
; capture core stays resident, the prompt / command layer
; is loaded from disk when X is entered.
;
; Stub RAM (X1; all inside the free 0E900h-0FFFFh area):
;   0EA00h MB_FLAG   0 idle / 1 command pending / 2 reply
;   0EA01h MB_STATE  0 shell / 1 stub prompt / 2 target runs
;   0EA02h MB_OLEN   valid bytes in MB_OUT
;   0EA04h "DBST"    signature, written at boot
;   0EA10h MB_LINE   remote command line (48 bytes)
;   0EA40h MB_OUT    captured output (256 bytes)
;   0EB40h-0EBFFh    stub stack (top 0EC00h)
;   0EC10h save area captured registers (26 bytes)
;   0EC30h work variables (16 bytes, to 0EC3Fh; 0EC40h
;          onward is the EMM pool management table)
;   0EFA0h DBG_SEAT  the loaded interactive part (DBGOVL),
;          0EFA0h-0FFFFh. The span above the EMM pool
;          tables (0EC40h-0EF9Fh, spec 2.2) is otherwise
;          unallocated. It sits with the mailbox / save
;          area in the high work page, so a target running
;          in the program area (0x4000-) does not overwrite
;          it in normal use; a runaway that writes the high
;          work page defeats the mailbox and the save area
;          as well, which is beyond any resident stub. The
;          core still verifies the overlay magic after
;          every capture and reloads DBGOVL from disk if
;          the seat was clobbered.

DBG_MB_FLAG:    equ     0EA00h
DBG_MB_STATE:   equ     0EA01h
DBG_MB_OLEN:    equ     0EA02h
DBG_MB_LINE:    equ     0EA10h
DBG_MB_OUT:     equ     0EA40h
DBG_STACK:      equ     0EC00h
DBG_SV:         equ     0EC10h          ; +0 IY +2 IX +4 HL +6 DE
                                        ; +8 BC +10 AF +12 PC +14 SP
                                        ; +16 AF' +18 BC' +20 DE'
                                        ; +22 HL' +24 I +25 IFF flags
DBG_SPRAW:      equ     0EC30h          ; target SP at capture entry
DBG_KEY:        equ     0EC32h          ; key from interrupt txn
DBG_PREV:       equ     0EC33h          ; line-input edge filter
DBG_RUNF:       equ     0EC34h          ; 1 while a target runs
DBG_SRC:        equ     0EC35h          ; 0 local / 1 mailbox command
DBG_RSN:        equ     0EC36h          ; stop reason: B / I / R
DBG_DPTR:       equ     0EC38h          ; default dump address
DBG_BPA:        equ     0EC3Ah          ; breakpoint address
DBG_BPB:        equ     0EC3Ch          ; byte hidden by the patch
DBG_BPS:        equ     0EC3Dh          ; 1 while a breakpoint is armed
DBG_CAPF:       equ     0EC3Eh          ; 1 while output is captured
DBG_VEC:        equ     0EC3Fh          ; scratch: vector byte to send
DBG_SEAT:       equ     0EFA0h          ; DBGOVL load seat
DBG_SEAT_CAP:   equ     10000h - DBG_SEAT
DBG_NENT:       equ     12              ; core service table entries:
                                        ; 0 kb_pop, 1 kb_raw,
                                        ; 2 upcase, 3 skip_sp,
                                        ; 4 parse_hex, 5 dbg_setvec,
                                        ; 6 dbg_disarm, 7 dbg_drain,
                                        ; 8 db_restore, 9 front_evict
                                        ; (or a dummy RET in the
                                        ; single-image build),
                                        ; 10 shell return
                                        ; (kern_return / shell_loop),
                                        ; 11 dbg_retcatch
