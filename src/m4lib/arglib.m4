dnl arglib.m4 - m4 source-linker form of arglib.inc.
dnl Expand only the routines a program uses:
dnl   include([[src/m4lib/arglib.m4]])dnl
dnl   USE_GET_ARGC()dnl
dnl   USE_ARG_NTH()dnl
dnl Each USE_ macro emits its routine once (it redefines
dnl itself empty) and pulls its dependencies first.
dnl The includer defines IOCS_BASE before expanding, as
dnl with arglib.inc.  See docs/m4-source-linker.md.
define([[USE_ARG_COMMON]], [[define([[USE_ARG_COMMON]], [[]])dnl
        IF      NOT DEFINED C_ARGADR
C_ARGADR        equ     IOCS_BASE + 3 * 32
        ENDIF
]])dnl
define([[USE_GET_ARGC]], [[define([[USE_GET_ARGC]], [[]])dnl
USE_ARG_COMMON()dnl
get_argc:
        call    C_ARGADR
        ld      a, (hl)
        ld      l, a
        ld      h, 0
        ret
]])dnl
define([[USE_GET_ARGV]], [[define([[USE_GET_ARGV]], [[]])dnl
USE_ARG_COMMON()dnl
get_argv:
        call    C_ARGADR
        inc     hl
        ret
]])dnl
define([[USE_ARG_NTH]], [[define([[USE_ARG_NTH]], [[]])dnl
USE_ARG_COMMON()dnl
arg_nth:
        push    bc
        ld      b, a
        call    C_ARGADR
        ld      a, (hl)
        cp      b
        jr      c, an_oob
        jr      z, an_oob
        ld      a, b
        add     a, a
        ld      c, a
        ld      b, 0
        inc     hl
        add     hl, bc
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ex      de, hl
        pop     bc
        and     a
        ret
an_oob:
        pop     bc
        ld      hl, 0
        scf
        ret
]])dnl
