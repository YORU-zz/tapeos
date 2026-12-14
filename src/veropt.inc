; veropt.inc - version option for filter programs.
; Filters print no banner on a normal run (user rule,
; 2026-12-14): the banner is shown only when the first
; argument is -V or --version.  The including program
; defines msg_banner and C_PRTMSG and includes
; arglib.inc before this file.
;
; ver_check: carry set (and banner printed) when the
; version option was given; the caller then returns to
; the shell without touching CFIO or any input.
ver_check:
        call    get_argc
        or      a
        ret     z                       ; no args: carry clear
        xor     a
        call    arg_nth                 ; hl = argv[0]
        ret     c
        ld      de, msg_ver_short
        call    vc_eq
        jr      z, vc_print
        xor     a
        call    arg_nth
        ld      de, msg_ver_long
        call    vc_eq
        jr      nz, vc_no
vc_print:
        ld      hl, msg_banner
        call    C_PRTMSG
        scf
        ret
vc_no:
        or      a                       ; carry clear
        ret
; vc_eq: HL vs DE strings -> Z if equal
vc_eq:
        ld      a, (de)
        cp      (hl)
        ret     nz
        or      a
        ret     z
        inc     hl
        inc     de
        jr      vc_eq
msg_ver_short:  db      "-V", 0
msg_ver_long:   db      "--version", 0
