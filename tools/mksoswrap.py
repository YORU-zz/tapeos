#!/usr/bin/env python3
"""Generate SOSWRAP: SOSCRN (52) + SOSFIL (53) co-resident
with the roadmap-51 loader, from the two module sources.

Both modules are org 0x4000 standalone programs, so they
cannot simply be loaded side by side.  This generator
extracts each module's implementation body (installer /
plug-in through the state block, demo sample excluded),
prefixes every label/equ with scr_/fil_ to avoid collisions,
and wraps them with the 51 loader:

  SOSWRAP [GUEST]   (default guest: SOSGST)
    install screen/keyboard table (SOSCRN body, saving the
    overwritten nucleus band), plug the file entries in
    (SOSFIL body, 0x4003 form), load GUEST by name through
    the S-OS calls themselves (#FILE/#ROPEN/#RDD), call its
    #EXADR, and on RET restore the nucleus band and return
    to the shell.  #HOT/#COLD point at the same return path
    (valid on the loader's stack frame).

The S-OS body itself is not included; only our own wrapper
modules are combined.  Status block at 0xE680: "SOS51",0,
flags LOAD/EXEC/GUEST... guest flags start at +8.
"""
import re
import sys

def extract(path, start_label):
    lines = open(path).read().splitlines()
    # equ definitions from the header (before org)
    equs = []
    for ln in lines:
        m = re.match(r'^([A-Za-z_][A-Za-z0-9_]*)\s+equ\s+(.*)$', ln)
        if m:
            equs.append((m.group(1), m.group(2).split(';')[0].strip()))
        if ln.strip().startswith('org'):
            break
    # body: start_label .. status_magic (exclusive), plus
    # the state block after the sample
    body, state, mode = [], [], None
    for ln in lines:
        if ln.startswith(start_label + ':'):
            mode = 'body'
        elif ln.startswith('sos_sample:') or ln.startswith('status_magic:'):
            mode = None
        elif mode is None and ln.startswith('; Wrapper state'):
            mode = 'state'
        if mode == 'body':
            body.append(ln)
        elif mode == 'state':
            state.append(ln)
    return equs, body + state

def prefix(equs, body, pfx):
    names = [n for n, _ in equs]
    for ln in body:
        m = re.match(r'^([A-Za-z_][A-Za-z0-9_]*):', ln)
        if m:
            names.append(m.group(1))
    names += ['msg_done', 'test_mode']  # header-section labels
    names = sorted(set(names), key=len, reverse=True)
    out = []
    for n, v in equs:
        for m in names:
            v = re.sub(r'\b' + re.escape(m) + r'\b', pfx + m, v)
        out.append(f"{pfx}{n} equ {v}")
    for ln in body:
        if '"' not in ln:  # never rewrite string literals
            for n in names:
                ln = re.sub(r'\b' + re.escape(n) + r'\b', pfx + n, ln)
        out.append(ln)
    return out

scr_eq, scr_body = extract(sys.argv[1], 'sos_install')
fil_eq, fil_body = extract(sys.argv[2], 'sos_plug')

loader = r'''
; ---------------------------------------------------------------
; Roadmap 51 loader (generated wrapper head)
; ---------------------------------------------------------------
wrap_main:
        ; status block: "SOS51",0, flags zeroed
        ld      hl, 0e680h
        ld      de, 0e681h
        ld      bc, 15
        ld      (hl), 0
        ldir
        ld      hl, wrap_magic
        ld      de, 0e680h
        ld      bc, 5
        ldir
        ; guest name: argv[0] or default SOSGST
        call    get_argc
        or      a
        jr      z, wm_default
        xor     a
        call    arg_nth
        jr      c, wm_default
        ld      de, guest_name
        ld      b, 16
wm_copy:
        ld      a, (hl)
        ld      (de), a
        or      a
        jr      z, wm_have
        inc     hl
        inc     de
        djnz    wm_copy
        xor     a
        ld      (de), a
        jr      wm_have
wm_default:
        ld      hl, def_guest
        ld      de, guest_name
        ld      bc, 7
        ldir
wm_have:
        call    scr_sos_install
        call    fil_sos_plug
        ; #HOT/#COLD -> loader return path
        ld      hl, wrap_return
        ld      (01ffbh), hl
        ld      (01ffeh), hl
        ; load guest through the S-OS calls
        ld      a, 01h
        ld      de, guest_name
        call    01fa3h                  ; #FILE
        call    02009h                  ; #ROPEN
        jr      c, wm_fail
        call    01fa6h                  ; #RDD
        jr      c, wm_fail
        ld      a, 1
        ld      (0e686h), a             ; LOAD flag
        ld      hl, (01f6eh)            ; #EXADR
        call    wrap_call_hl
        ld      a, 1
        ld      (0e687h), a             ; EXEC/return flag
        jr      wrap_return
wm_fail:
        call    02033h                  ; #ERROR (A = code)
wrap_return:
        call    scr_sos_restore
        ld      hl, msg_wrap_done
        call    scr_C_PRTMSG
        call    scr_C_CRLF
        ret
wrap_call_hl:
        jp      (hl)
wrap_magic:
        db      "SOS51"
def_guest:
        db      "SOSGST", 0
msg_wrap_done:
        db      "SOSWRAP DONE", 0
guest_name:
        ds      17
scr_msg_done:
        db      "SOSCRN DONE", 0
fil_msg_done:
        db      "SOSFIL DONE", 0
'''

out = [
    '; soswrap.z80 - GENERATED by tools/mksoswrap.py from',
    '; src/soscrn.z80 + src/sosfil.z80.  Do not edit.',
    '; TapeOS S-OS wrapper, full layer (roadmap 51).',
    '; Purpose: the protagonist\'s modification for playing',
    '; S-OS games as a break from development.  The S-OS',
    '; body itself is not included.',
    'IOCS_BASE equ 0e400h',
    '        org     04000h',
    '        jp      wrap_main',
    '        include "src/arglib.inc"',
    loader,
    '; ===== SOSCRN body (roadmap 52) =====',
] + prefix(scr_eq, scr_body, 'scr_') + [
    '; ===== SOSFIL body (roadmap 53) =====',
] + prefix(fil_eq, fil_body, 'fil_') + ['']

open(sys.argv[3], 'w').write('\n'.join(out))
print(f"soswrap: generated {sys.argv[3]}")
