10 REM SCM - TINY SCHEME GATE SAMPLE (SEVAL/SCALL + SEVAL$/SCALL$)
20 REM INTEGER FORM: DEFINE AND CALL
30 D=SEVAL("(define (fact n) (if (= n 0) 1 (* n (fact (- n 1)))))")
40 PRINT "FACT(6)=":PRINT SCALL("fact",6):PRINT "ERR=":PRINT SCMERR
50 REM UNIFIED ABI (B21): ANY DATUM AS S-EXPRESSION STRING
55 Q$=CHR$(34)
60 PRINT SEVAL$("(list 1 "+Q$+"a"+Q$+" 'sym #t #f '() (cons 1 2))")
70 PRINT "ERR=";SCMERR
80 D=SEVAL("(define (mix a b c) (cons c (cons b (cons a '()))))")
90 PRINT SCALL$("mix","42",Q$+"hi"+Q$,"(1 2)")
100 PRINT "ERR=";SCMERR
110 END
