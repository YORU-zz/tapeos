; tishhook.inc - TISH redirection hook block ABI.
; The capture/feed hooks cannot live in the TISH seat
; (0xc600-0xdf7f): a pipe stage child, PATHRUN, the
; EPOOL/FSMOD module seat (0xd000) and the CFIO buffers
; (0xc600) all overwrite that range while the hooks are
; installed, which crashed root.d88 pipes (official
; guinea-pig report 2026-12-26: dir -v sg0: | more
; STOP B).  The hook block therefore lives in the low
; free zone at 0x0700, copied from the template
; embedded in TISH at setup_redir time; the seat itself
; is stashed/restored around the child as for a plain
; external launch, and the hook state below survives in
; the block.  Empty cells, stated: a child that writes
; 0x0700-0x0bff (CP/M TPA, an MM0: low-zone allocation,
; heapdemo) destroys the hooks, the same class as the
; 0xeb40 trampoline; a nested TISH pipe/redirection
; while an outer hook is active is refused definedly
; (setup_redir sees HK_ACTIVE) instead of clobbering
; the outer state.  MORE/LESS read HK_SVKEYIN through
; this ABI for their page keys when stdin is the pipe
; feed (the /dev/tty role).
HOOKBASE        equ     00700h
HK_MAGIC        equ     HOOKBASE + 0    ; "TSHK"
HK_VER          equ     HOOKBASE + 4    ; ABI version 1
HK_ACTIVE       equ     HOOKBASE + 5    ; 1 while installed
HK_SVCONOUT     equ     HOOKBASE + 6    ; saved IOCS entries
HK_SVKEYIN      equ     HOOKBASE + 8
HK_SVGETLIN     equ     HOOKBASE + 10
HK_CAPLEN       equ     HOOKBASE + 12   ; captured bytes
HK_CAPPOS       equ     HOOKBASE + 14   ; capbuf fill
HK_SPOOLON      equ     HOOKBASE + 15
HK_SPOOLERR     equ     HOOKBASE + 16
HK_SPOOLDRV     equ     HOOKBASE + 17
HK_SPOOLBASE    equ     HOOKBASE + 18
HK_SPOOLREC     equ     HOOKBASE + 20
HK_SPOOLCAP     equ     HOOKBASE + 22
HK_INPTR        equ     HOOKBASE + 24
HK_INEND        equ     HOOKBASE + 26
HK_INLEFT       equ     HOOKBASE + 28
HK_INREC        equ     HOOKBASE + 30
HK_INDRV        equ     HOOKBASE + 32
HK_IRLEN        equ     HOOKBASE + 33
HK_FSSVC        equ     HOOKBASE + 34   ; protected FS call:
HK_FSA          equ     HOOKBASE + 35   ;   service, A in,
HK_FSHL         equ     HOOKBASE + 36   ;   HL/DE/A/carry out
HK_FSDE         equ     HOOKBASE + 38
HK_FSOUTA       equ     HOOKBASE + 40
HK_FSCARRY      equ     HOOKBASE + 41
HK_PROTRET      equ     HOOKBASE + 42   ; prot_call return
HK_CAPCONOUT    equ     HOOKBASE + 48   ; jump table
HK_FEEDKEYIN    equ     HOOKBASE + 51
HK_FEEDGETLIN   equ     HOOKBASE + 54
HK_ECHOGETLIN   equ     HOOKBASE + 57
HK_FSCALL       equ     HOOKBASE + 60
HK_SPOOLFLUSH   equ     HOOKBASE + 63
HK_SECREAD      equ     HOOKBASE + 66   ; a=drv hl=dst de=rec
HK_SECWRITE     equ     HOOKBASE + 69
HK_CAPBUF       equ     HOOKBASE + 496  ; capture sector
HK_INBUF        equ     HOOKBASE + 752  ; feed sector
HK_SCRATCH      equ     HOOKBASE + 1008 ; trampoline save
HK_SIZE         equ     1264
