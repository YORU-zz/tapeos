; tscm-ovl-rdrprt.inc - reader/printer overlay module
; (.TSCMOVL module 14, 2026-12-25 tscore overlay
; implementation, stage 4 common subset).
; The bodies are extracted verbatim from src/tscore.inc
; by tools/mktscm into build/tscm-rdrprt-evicted.inc;
; entry labels keep their core names and the resident
; packaging stubs dispatch here through ovl_call, which
; restores the caller's module on return (so a print
; that reaches num_print, or a read that allocates and
; fires GC, returns into this module intact).  All
; work areas (rd_ptr / rd_end / tokbuf / prt_mode /
; tmp_*) are resident core globals, never seat BSS:
; the seat image is reloaded on every module switch.
        include "../build/tscm-rdrprt-evicted.inc"
