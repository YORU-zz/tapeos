; template_x1.inc - X1 IOCS jump table template
; (entry addresses; boot_x1.inc generates the JP table
; at IOCS_BASE from these).
; ---------------------------------------------------------------
; IOCS jump table template (copied to IOCS_BASE at startup)
; ---------------------------------------------------------------
iocs_template:
        IF      DEFINED KPROF
        dw      kp_t0
        dw      kp_t1
        dw      kp_t2
        dw      kp_t3
        dw      kp_t4
        dw      kp_t5
        dw      kp_t6
        dw      kp_t7
        dw      kp_t8
        dw      kp_t9
        dw      kp_t10
        dw      kp_t11
        dw      kp_t12
        dw      kp_t13
        dw      kp_t14
        dw      kp_t15
        dw      kp_t16
        dw      kp_t17
        dw      kp_t18
        dw      kp_t19
        dw      kp_t20
        dw      kp_t21
        dw      kp_t22
        dw      kp_t23
        dw      kp_t24
        dw      kp_t25
        dw      kp_t26
        dw      kp_t27
        dw      kp_t28
        dw      kp_t29
        dw      kp_t30
        dw      kp_t31
        dw      kp_t32
        dw      kp_t33
        dw      kp_t34
        dw      kp_t35
        dw      kp_t36
        ELSE
        dw      i_inkey                 ;  0 INKEY
        dw      i_keyin                 ;  1 KEYIN
        dw      i_conout                ;  2 CONOUT
        dw      i_prtmsg                ;  3 PRTMSG
        dw      i_crlf                  ;  4 CRLF
        dw      i_getlin                ;  5 GETLIN
        dw      i_clrscr                ;  6 CLRSCR
        dw      i_locate                ;  7 LOCATE
        dw      i_hexout                ;  8 HEXOUT
        dw      i_hex16                 ;  9 HEX16
        dw      i_tinf                  ; 10 TINF   (tape)
        dw      i_tdat                  ; 11 TDAT   (tape)
        dw      i_twinf                 ; 12 TWINF  (tape)
        dw      i_twdat                 ; 13 TWDAT  (tape)
        dw      i_tctrl                 ; 14 TCTRL  (tape)
        dw      i_dread                 ; 15 DREAD  (disk) (M4)
        dw      i_dwrite                ; 16 DWRITE (disk) (M4)
        IF      DEFINED EXTIOCS
        dw      i_minit                 ; 17 MINIT  (memory) (ep.31)
        dw      i_mdir                  ; 18 MDIR   (memory) (ep.31)
        dw      i_mstore                ; 19 MSTORE (memory) (ep.31)
        ELSE
        dw      i_stub                  ; 17 PRTOUT (printer)
        dw      i_stub                  ; 18 SIN    (serial)
        dw      i_stub                  ; 19 SOUT   (serial)
        ENDIF
        dw      i_delay                 ; 20 DELAY
        dw      i_beep                  ; 21 BEEP   (PSG) (roadmap 26)
        dw      i_rtget                 ; 22 RTGET  (RTC) (roadmap 26)
        dw      i_break                 ; 23 BREAK        (roadmap 26)
        dw      i_rread                 ; 24 RREAD  (RAMDISK) (M5)
        dw      i_rwrite                ; 25 RWRITE (RAMDISK) (M5)
        dw      i_rinit                 ; 26 RINIT  (RAMDISK) (M5)
        IF      DEFINED EXTIOCS
        dw      i_mfree                 ; 27 MFREE  (memory) (ep.31)
        ELSE
        dw      i_stub                  ; 27 (reserved)
        ENDIF
        dw      i_sin                   ; 28 SIN    (serial) (roadmap 26)
        dw      i_sout                  ; 29 SOUT   (serial) (roadmap 26)
        dw      i_spoll                 ; 30 SPOLL  (serial) (roadmap 26)
        dw      i_minfo                 ; 31 MINFO  (descriptor) (roadmap 79)
        dw      i_argadr                ; 32 ARGADR (argument buffer) (roadmap 82)
        dw      i_shlsvc                ; 33 SHLSVC (shell service table
                                        ;    registration) (roadmap 163)
        IF      DEFINED EMMPOOL
        dw      i_epadr                 ; 34 EPADR  (EMM pool)
                                        ;    (roadmap 121)
        ELSE
        dw      i_stub                  ; 34 (reserved, roadmap 163)
        ENDIF
        IF      DEFINED EMMPOOL
        dw      i_nmadr                 ; 35 NMADR (name
                                        ;    reference, roadmap 140)
        ELSE
        dw      i_stub                  ; 35 (reserved, roadmap 163)
        ENDIF
        dw      i_curget                ; 36 CURGET (cursor get,
                                        ; LOCATE counterpart)

        ENDIF
