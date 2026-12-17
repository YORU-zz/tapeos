; MACRO.M4 - M4 macro set + sample for NEWASM.
; M4 is a front end for NEWASM: NEWASM itself has
; no macro facility, so expand first, then
; assemble the result.
;   M4 MACRO.M4 > MACRO.Z80   (in TSCMSH)
;   NEWASM MACRO.Z80 MACRO
; or with the output option:
;   M4 -o MACRO.Z80 MACRO.M4
; then run the result:  R MACRO / G 8000
; Try -DDEBUG as well:  M4 -DDEBUG MACRO.M4
changecom(`;')dnl
define(`PRINT', `LD HL,$1
        CALL PRTMSG')dnl
define(`PUTCH', `LD A,$1
        CALL CONOUT')dnl
define(`CRLF', `PRINT(CRLFMSG)')dnl
define(`TIMES', `ifelse($1, 0, , `$2
        TIMES(decr($1), $2)')')dnl
define(`CHLOOP', `LD B,$1
        LD A,$2
_L$3    CALL CONOUT
        INC A
        DJNZ _L$3')dnl
        ORG 8000H
CONOUT  EQU 0E406H
PRTMSG  EQU 0E409H
START   PRINT(MSG)
        CHLOOP(5, 49, 1)
        CRLF
        LD A,65
        TIMES(3, `INC A')
        CALL CONOUT
        CRLF
ifdef(`DEBUG', `        PRINT(DBGMSG)
')dnl
        PRINT(DONEMSG)
        RET
MSG     DB "M4 MACRO DEMO",13,10,0
CRLFMSG DB 13,10,0
DBGMSG  DB "DEBUG BUILD",13,10,0
DONEMSG DB "DONE",13,10,0
        END
