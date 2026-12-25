dnl nmlib.m4 - m4 source-linker form of nmlib.inc.
dnl Expand only the entries a program uses, e.g.
dnl   include([[src/m4lib/nmlib.m4]])dnl
dnl   USE_NM_FIND()dnl
dnl USE_NM_ENSURE / USE_NM_ALLOC additionally pull the
dnl pool auto-grow body (poolgrow.inc, ~700 bytes);
dnl the other entries do not, which is the point: a
dnl find-only program no longer carries the grow code.
dnl The includer defines IOCS_BASE before expanding.
dnl Routine bodies are verbatim from nmlib.inc; keep
dnl the two in step until every consumer migrates.
define([[USE_NM_COMMON]], [[define([[USE_NM_COMMON]], [[]])dnl
        IF      NOT DEFINED C_NMADR
C_NMADR         equ     IOCS_BASE + 3 * 35
        ENDIF

NM_FIND         equ     0
NM_ENSURE       equ     1
NM_ALLOC        equ     2
NM_FREE         equ     3
NM_QUERY        equ     4
NM_RESOLVE      equ     5
NM_RELEASE      equ     6
NM_KIND_DD      equ     2
]])dnl
define([[USE_NM_FIND]], [[define([[USE_NM_FIND]], [[]])dnl
USE_NM_COMMON()dnl
USE_NM_CALL()dnl
nm_find:
        ld      b, NM_FIND
        jp      nm_call
]])dnl
define([[USE_NM_ENSURE]], [[define([[USE_NM_ENSURE]], [[]])dnl
USE_NM_COMMON()dnl
USE_NM_GROW()dnl
nm_ensure:
        ld      b, NM_ENSURE
        jp      nm_call_grow
]])dnl
define([[USE_NM_ALLOC]], [[define([[USE_NM_ALLOC]], [[]])dnl
USE_NM_COMMON()dnl
USE_NM_GROW()dnl
nm_alloc:
        ld      b, NM_ALLOC
        jp      nm_call_grow
]])dnl
define([[USE_NM_FREE]], [[define([[USE_NM_FREE]], [[]])dnl
USE_NM_COMMON()dnl
USE_NM_CALL()dnl
nm_free:
        ld      b, NM_FREE
        jp      nm_call
]])dnl
define([[USE_NM_RESOLVE]], [[define([[USE_NM_RESOLVE]], [[]])dnl
USE_NM_COMMON()dnl
USE_NM_CALL()dnl
nm_resolve:
        ld      b, NM_RESOLVE
        jp      nm_call
]])dnl
define([[USE_NM_RELEASE]], [[define([[USE_NM_RELEASE]], [[]])dnl
USE_NM_COMMON()dnl
USE_NM_CALL()dnl
nm_release:
        ld      b, NM_RELEASE
        jp      nm_call
]])dnl
define([[USE_NM_QUERY]], [[define([[USE_NM_QUERY]], [[]])dnl
USE_NM_COMMON()dnl
USE_NM_CALL()dnl
nm_query:
        ld      b, NM_QUERY
        jp      nm_call
]])dnl
define([[USE_NM_GROW]], [[define([[USE_NM_GROW]], [[]])dnl
USE_NM_CALL()dnl
nm_call_grow:
        IF      IOCS_BASE = 0e400h
        ld      (nm_g_name), hl
        ld      (nm_g_kind), a
        ld      (nm_g_size), de
        ld      a, b
        ld      (nm_g_entry), a
        ld      a, (nm_g_kind)
        or      a
        jr      nz, nm_g_plain          ; kind 1/2: no grow
        call    nm_g_docall
        ret     nc                      ; created / existed
        cp      8
        jr      z, nm_g_grow
        cp      3
        jr      nz, nm_g_fail           ; other error stands
nm_g_grow:
        ld      (nm_g_err), a
        ld      de, (nm_g_size)
        ld      a, d
        or      a
        jr      nz, nm_g_orig           ; > 255 blocks
        ld      a, e
        call    pg_ensure
        jr      c, nm_g_orig            ; cannot grow
        call    nm_g_docall             ; retry once
        ret
nm_g_orig:
        ld      a, (nm_g_err)
nm_g_fail:
        scf
        ret
nm_g_plain:
        ld      hl, (nm_g_name)
        ld      de, (nm_g_size)
        ld      a, (nm_g_entry)
        ld      b, a
        ld      a, (nm_g_kind)
        jp      nm_call
nm_g_docall:
        ld      hl, (nm_g_name)
        ld      de, (nm_g_size)
        ld      a, (nm_g_entry)
        ld      b, a
        ld      a, (nm_g_kind)
        jp      nm_call
nm_g_name:  dw  0
nm_g_size:  dw  0
nm_g_kind:  db  0
nm_g_entry: db  0
nm_g_err:   db  0
        IF      NOT DEFINED MEMDIR
MEMBASE         equ     09000h
MEMDIR          equ     MEMBASE
MEMFAT          equ     MEMBASE + 256
        ENDIF
        IF      NOT DEFINED C_MINIT
C_MINIT         equ     IOCS_BASE + 3 * 17
        ENDIF
        include "src/poolgrow.inc"
        ELSE
        jp      nm_call
        ENDIF
]])dnl
define([[USE_NM_CALL]], [[define([[USE_NM_CALL]], [[]])dnl
nm_call:
        push    hl
        push    de
        push    af
        push    bc
        call    C_NMADR                 ; hl = table
        jr      c, nmc_absent
        pop     bc                      ; b = entry index
        ld      a, b
        add     a, a
        ld      e, a
        ld      d, 0
        add     hl, de
        inc     hl
        inc     hl                      ; skip version/count
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ex      de, hl                  ; hl = entry address
        pop     af                      ; a = kind
        pop     de                      ; de = size
        ex      (sp), hl                ; hl = name,
                                        ; (sp) = entry
        ret                             ; jump to the entry;
                                        ; its RET returns to
                                        ; the original caller
nmc_absent:
        pop     bc
        pop     af
        pop     de
        pop     hl
        ld      a, 1                    ; no name service
        scf
        ret
]])dnl
