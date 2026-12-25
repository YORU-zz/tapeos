dnl veropt.m4 - m4 source-linker form of veropt.inc.
dnl USE_VER_CHECK pulls get_argc/arg_nth from arglib.m4
dnl (include that file first).  The includer defines
dnl msg_banner and C_PRTMSG, as with veropt.inc.
define([[USE_VER_CHECK]], [[define([[USE_VER_CHECK]], [[]])dnl
USE_GET_ARGC()dnl
USE_ARG_NTH()dnl
ver_check:
        call    get_argc
        or      a
        ret     z
        xor     a
        call    arg_nth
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
        or      a
        ret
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
]])dnl
