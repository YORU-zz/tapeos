; ---------------------------------------------------------------
; calc_ex.inc - the EXCALC overlay contract (roadmap 224).
;
; An EXCALC module is a file loaded by CALC's '/' X
; command into the overlay window in the string pool.
; This file is the contract between the CALC body and
; module authors: window, header, service table and
; hook protocols. It is included by module sources;
; the values are fixed by calc.z80 and must not drift.
;
; Absence rule: CALC is complete without a module.
; Every hook below has a defined fallback (the hook
; declines and the body takes its historical path),
; and a failed load changes nothing.
; ---------------------------------------------------------------

; --- the window -------------------------------------------------
; STRPOOL (0c800h) head layout: clipboard 128 bytes,
; then the window, then cell strings. The window is
; below 0d000h on purpose (the EMM pool driver lives
; at 0d000h). It survives edits, /C clears, sheet
; loads and defrags; it is dropped when CALC exits.
EX_OVLBASE      equ     0c880h
EX_OVLSZ        equ     1536

; --- module header (at EX_OVLBASE) ------------------------------
; +0 'E', +1 'X', +2 format version (1). Then
; three-byte JP slots; a slot the module does not
; implement holds 0c9h (RET) first, which declines /
; no-ops every hook.
;   +3  command entry   called once by '/' X after a
;                       successful load; carry set =
;                       the load reports failure.
;   +6  module id       nonzero. Sits directly before
;                       the evaluator slot so the body
;                       disarms both with one store.
;   +7  evaluator entry the function hook (below).
;   +10 reference entry RESERVED (209: &NAME and the
;                       relative-reference functions;
;                       the body-side call sites are
;                       specified but not installed -
;                       they are the first purchase of
;                       the budget roadmap 225 recovers).
;   +13 form entry      RESERVED (210: side-effect
;                       special forms; served through
;                       the evaluator entry in SX mode
;                       when the SX call site lands).
;   +16 line entry      RESERVED (213: cell-pointing
;                       input mode inside line_input).
; Code and data follow at +19. A module file longer
; than EX_OVLSZ is rejected whole by the loader.
EX_H_CMD        equ     EX_OVLBASE + 3
EX_H_ID         equ     EX_OVLBASE + 6
EX_H_FN         equ     EX_OVLBASE + 7
EX_H_REF        equ     EX_OVLBASE + 10
EX_H_FORM       equ     EX_OVLBASE + 13
EX_H_LINE       equ     EX_OVLBASE + 16
EX_H_CODE       equ     EX_OVLBASE + 19

; --- service table (at 04006h, append-only) ---------------------
; The body head follows the 163 front layout: 04000h
; jp boot entry, 04003h jp restore entry (the nucleus
; re-enters the front area there after a program
; returns), then this table. The body publishes entry
; points as data words at 04006h. Indices never change
; meaning; later roadmaps may append entries. Modules
; call through the table (never at absolute body
; addresses: code addresses move between builds, the
; table does not).
EX_SVC          equ     04006h
EX_SVC_FIND     equ     0       ; (f_row),(f_col) -> ix = record,
                                ; carry = no such cell
EX_SVC_EVAL     equ     1       ; (ev_row),(ev_col) -> fpacc,
                                ; carry = error / not a value
EX_SVC_CTXS     equ     2       ; agg_ctx_save: park the aggregate
                                ; context (incl. rg_*) on the
                                ; static save stack
EX_SVC_CTXR     equ     3       ; agg_ctx_restore
EX_SVC_RANGE    equ     4       ; try_parse_range: parse a range at
                                ; (p_ptr) into rg_*; carry = not a
                                ; range; advances (p_ptr) on success
EX_SVC_N2W      equ     5       ; n2w: hl = narrow src (record
                                ; R_VAL), de = wide dst
EX_SVC_WCOPY    equ     6       ; w_copy: hl = src, de = dst (8)
EX_SVC_WSUB     equ     7       ; w_sub: fpacc -= fpop (wide)

; --- the evaluator (function) hook protocol ---------------------
; Called when the body's own function lookup fails,
; in two modes (B register):
;   B = 0, infix: tokbuf/tok_len hold the word and
;       (p_ptr) points at the '('. The handler takes
;       over completely: it consumes "(...)" itself,
;       leaves the value in fpacc and returns carry
;       clear; or returns carry set to decline (the
;       cell becomes #ERR, exactly as pre-224).
;   B = 1, S-expression: the word heads a form and
;       its arguments follow in the text, space
;       separated, up to ')'. Same value/carry deal.
;       (The body-side SX call site is specified but
;       not installed in 224; see the header notes.)
; A handler that parses a range or evaluates cells
; must bracket its work with CTXS/CTXR (its range
; parse overwrites rg_*) and, if it evaluated cells,
; restore the parse text before returning: recursive
; evaluation replaces FORMBUF, so re-copy the current
; cell text from (EX_CUR_TPTR)/(EX_CUR_TLEN) into
; FORMBUF, NUL-terminate it, and set EX_P_PTR back to
; FORMBUF + the offset saved before the evaluation -
; the same discipline the body's own aggregates keep
; (223, text_ctx_restore in the body).
; A handler must not hold extra words on the CPU
; stack across a range fold (223, section 3.1 of the
; chain-fix report); park state in static memory.
EX_FN_INFIX     equ     0
EX_FN_SX        equ     1

; --- shared data (fixed addresses, from calc.z80) ---------------
EX_P_PTR        equ     074ffh  ; parse pointer (into FORMBUF)
EX_TOKBUF       equ     075cah  ; current word, NUL-terminated
EX_TOK_LEN      equ     075f2h
EX_F_ROW        equ     0745ch  ; find_cell input
EX_F_COL        equ     0745dh
EX_FPACC        equ     0748fh  ; wide accumulator (8 bytes:
EX_FPOP         equ     07497h  ; [0] sign 0/1, [1] exponent,
EX_FPTMP        equ     0749fh  ; [2..7] mantissa)
EX_EV_ROW       equ     0759fh  ; eval_cell_at input
EX_EV_COL       equ     075a0h
EX_RG_R1        equ     075bbh  ; try_parse_range output
EX_RG_C1        equ     075bch
EX_RG_R2        equ     075bdh
EX_RG_C2        equ     075beh
EX_IN_BUTTON    equ     07616h  ; nonzero inside a button fire
EX_FORMBUF      equ     07300h  ; parse text buffer (page-aligned)
EX_CUR_TPTR     equ     076b9h  ; current cell's text (in the pool)
EX_CUR_TLEN     equ     076bbh  ; its length

; --- cell records ------------------------------------------------
EX_R_ROW        equ     0
EX_R_COL        equ     1
EX_R_TYPE       equ     2
EX_R_VAL        equ     4       ; narrow value (7 bytes)
EX_T_NUM        equ     1
EX_T_FORM       equ     3
