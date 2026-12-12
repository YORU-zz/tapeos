; template_x1.inc - X1 IOCS jump table template
; (copied to IOCS_BASE at startup).
; ---------------------------------------------------------------
; IOCS jump table template (copied to IOCS_BASE at startup)
; ---------------------------------------------------------------
iocs_template:
        jp      i_inkey                 ;  0 INKEY
        jp      i_keyin                 ;  1 KEYIN
        jp      i_conout                ;  2 CONOUT
        jp      i_prtmsg                ;  3 PRTMSG
        jp      i_crlf                  ;  4 CRLF
        jp      i_getlin                ;  5 GETLIN
        jp      i_clrscr                ;  6 CLRSCR
        jp      i_locate                ;  7 LOCATE
        jp      i_hexout                ;  8 HEXOUT
        jp      i_hex16                 ;  9 HEX16
        jp      i_tinf                  ; 10 TINF   (tape)
        jp      i_tdat                  ; 11 TDAT   (tape)
        jp      i_twinf                 ; 12 TWINF  (tape)
        jp      i_twdat                 ; 13 TWDAT  (tape)
        jp      i_tctrl                 ; 14 TCTRL  (tape)
        jp      i_dread                 ; 15 DREAD  (disk) (M4)
        jp      i_dwrite                ; 16 DWRITE (disk) (M4)
        IF      DEFINED EXTIOCS
        jp      i_minit                 ; 17 MINIT  (memory) (ep.31)
        jp      i_mdir                  ; 18 MDIR   (memory) (ep.31)
        jp      i_mstore                ; 19 MSTORE (memory) (ep.31)
        ELSE
        jp      i_stub                  ; 17 PRTOUT (printer)
        jp      i_stub                  ; 18 SIN    (serial)
        jp      i_stub                  ; 19 SOUT   (serial)
        ENDIF
        jp      i_delay                 ; 20 DELAY
        jp      i_beep                  ; 21 BEEP   (PSG) (roadmap 26)
        jp      i_rtget                 ; 22 RTGET  (RTC) (roadmap 26)
        jp      i_break                 ; 23 BREAK        (roadmap 26)
        jp      i_rread                 ; 24 RREAD  (RAMDISK) (M5)
        jp      i_rwrite                ; 25 RWRITE (RAMDISK) (M5)
        jp      i_rinit                 ; 26 RINIT  (RAMDISK) (M5)
        IF      DEFINED EXTIOCS
        jp      i_mfree                 ; 27 MFREE  (memory) (ep.31)
        ELSE
        jp      i_stub                  ; 27 (reserved)
        ENDIF
        jp      i_sin                   ; 28 SIN    (serial) (roadmap 26)
        jp      i_sout                  ; 29 SOUT   (serial) (roadmap 26)
        jp      i_spoll                 ; 30 SPOLL  (serial) (roadmap 26)
        jp      i_minfo                 ; 31 MINFO  (descriptor) (roadmap 79)
        jp      i_argadr                ; 32 ARGADR (argument buffer) (roadmap 82)
        jp      i_shlsvc                ; 33 SHLSVC (shell service table
                                        ;    registration) (roadmap 163)
        IF      DEFINED EMMPOOL
        jp      i_epadr                 ; 34 EPADR  (EMM pool)
                                        ;    (roadmap 121)
        ELSE
        jp      i_stub                  ; 34 (reserved, roadmap 163)
        ENDIF
        IF      DEFINED EMMPOOL
        jp      i_nmadr                 ; 35 NMADR (name
                                        ;    reference, roadmap 140)
        ELSE
        jp      i_stub                  ; 35 (reserved, roadmap 163)
        ENDIF

