; ---------------------------------------------------------------
; calc_ex.inc - the EXCALC overlay contract
; (roadmap 224, extended in 225, 209, 240, 239,
; 210 and 211).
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
;   +3  command entry   A = 0: called by '/' X after
;                       a successful load (init),
;                       and again on every EMM
;                       swap-in (240); carry set
;                       = the load reports
;                       failure / the swap-in is
;                       skipped.
;                       A >= 1 (225): a feature
;                       dispatch - the body calls
;                       it only while the module
;                       whose id owns the feature
;                       is resident (the standard
;                       module, id 1: 1 = CSV
;                       export, 2 = CSV import,
;                       NAMEBUF = file name).
;   +6  module id       nonzero; 1..5 to take part
;                       in EMM swapping (240).
;                       Sits directly before
;                       the evaluator slot so the body
;                       disarms both with one store.
;   +7  evaluator entry the function hook (below).
;   +10 reference entry wired in 225. &NAME words
;                       are resolved by the body
;                       since 239 and never reach
;                       this entry; other unknown
;                       words are offered here.
;   +13 form entry      reserved. It was the entry
;                       hook for named-cell
;                       definition in 209; since
;                       239 the body handles '&'
;                       entries itself and never
;                       calls this slot. 210's side-
;                       effect special forms are
;                       served through the evaluator
;                       entry in SX mode (225) by
;                       the EXCSFX module (id 3).
;   +16 line entry      wired in 225 (213: cell-
;                       pointing input mode inside
;                       line_input; protocol below).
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
; --- appended in 225 (CSV eviction + 210/212/213 prep) ---
EX_SVC_SOR      equ     8       ; stream_open_read:
                                ; NAMEBUF = file,
                                ; carry = missing
EX_SVC_SRGETC   equ     9       ; sr_getc: a = next byte,
                                ; carry = EOF
EX_SVC_SOW      equ     10      ; stream_open_write:
                                ; NAMEBUF = file,
                                ; carry = fail
EX_SVC_SWPUTC   equ     11      ; sw_putc: write byte in a
EX_SVC_SCW      equ     12      ; stream_close_write
EX_SVC_CLASSIFY equ     13      ; classify_store:
                                ; (EX_SC_SRC)/(EX_SC_LEN)
                                ; text at (EX_F_ROW)/
                                ; (EX_F_COL), as typed
EX_SVC_FMTNUM   equ     14      ; fmt_num: (EX_FMT_SRC)
                                ; narrow value -> EX_FMTBUF
                                ; (NUL-terminated)
EX_SVC_NUMPARSE equ     15      ; num_parse_str: hl = text,
                                ; a = length -> fpacc,
                                ; carry = not a number
EX_SVC_W2N      equ     16      ; w2n: hl = wide src,
                                ; de = narrow dst
EX_SVC_SETCELL  equ     17      ; set_cell: (sc_type)/
                                ; (EX_SC_SRC)/(EX_SC_LEN)
                                ; at (EX_F_ROW)/(EX_F_COL)
EX_SVC_RECALC   equ     18      ; recalc_all
EX_SVC_PROMPT   equ     19      ; prompt_name: (ed_prompt)/
                                ; (li_pre) set -> NAMEBUF,
                                ; carry = ESC/empty
EX_SVC_SETMSG   equ     20      ; set_msg: hl = message,
                                ; a = attribute
EX_SVC_IXTEXT   equ     21      ; ix_text_ptr: hl = text
                                ; of the record at ix
EX_SVC_IXVAL    equ     22      ; ix_val_src: hl = value
                                ; source of record at ix
EX_SVC_RECPTR   equ     23      ; rec_ptr: hl = record
                                ; index -> record address
; --- appended in 209 (named cells) ---
EX_SVC_READWORD equ     24      ; read_word: next word at
                                ; (p_ptr) -> EX_TOKBUF /
                                ; EX_TOK_LEN (folded);
                                ; advances (p_ptr)
EX_SVC_TOKREF   equ     25      ; tok_to_ref: EX_TOKBUF as
                                ; a plain reference ->
                                ; (EX_T_ROW)/(EX_T_COL)
                                ; 0-based, carry = not one
EX_SVC_SXOPERAND equ    26      ; sx_operand: one S-expr
                                ; operand at (p_ptr) ->
                                ; fpacc; parse errors set
                                ; (EX_P_ERR)
EX_SVC_U16FP    equ     27      ; u16_to_fpacc: hl -> fpacc.
                                ; WARNING: rewrites
                                ; (EX_P_PTR) and EX_TOKBUF+8
                                ; while parsing its own
                                ; decimal string - park
                                ; (p_ptr) around it
EX_SVC_FPINT    equ     28      ; fpacc_to_int: fpacc ->
                                ; a = integer 0..99, carry
                                ; set when negative,
                                ; fractional or larger
; --- appended in 211 (layout UI, EXCLAY) ---
EX_SVC_LINEIN   equ     29      ; line_input: (EX_ED_PROMPT)
                                ; and (EX_LI_PRE) set ->
                                ; EX_LINEBUF/(EX_ED_LEN),
                                ; carry set on ESC
EX_SVC_ROW24    equ     30      ; row24_msg: hl = message,
                                ; shown on row 24 at once
                                ; (the '/' M prompt shape)
; --- appended in 213 (Ctrl+Y cell pointing) ---
EX_SVC_DRAWALL  equ     31      ; draw_all: redraw the grid
                                ; and status rows
EX_SVC_ADJVIEW  equ     32      ; adjust_view: keep the
                                ; cursor inside the window

; Register convention for service calls: hl/de
; carry arguments as documented per service; bc
; is clobbered; ix must reach ix_text_ptr /
; ix_val_src intact (the record pointer), so
; module glue must not jump through ix - and ix
; is not preserved across a call except as a
; documented return (find_cell: the record, with
; EX_FC_I holding its index).
;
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
;       (The body-side SX call site was installed
;       in 225, in sx_word after the body's own
;       special forms and aggregates decline.)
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
EX_GRAPH_REQ    equ     07617h  ; graph request flag (240:
                                ; the GRAPH form lives in
                                ; the standard module)
EX_FORMBUF      equ     07300h  ; parse text buffer (page-aligned)
EX_CUR_TPTR     equ     076b9h  ; current cell's text (in the pool)
EX_CUR_TLEN     equ     076bbh  ; its length

; --- the reference hook protocol (225) ---------------------------
; Called when a word in factor/operand position is
; not a plain cell reference (pf_word / so_word,
; after tok_to_ref declines) and is not a &NAME
; named reference (the body resolves those itself
; since 239): tokbuf/tok_len hold the word (letters
; folded to uppercase; '&' and '$' are word
; characters) and (p_ptr) is past it. The handler
; leaves the value in fpacc and returns carry
; clear, or returns carry set to decline (the cell
; becomes #ERR, exactly as before 225). The same
; text-restore discipline as the evaluator hook
; applies if it evaluates cells.
;
; --- named cells are the body's (239) ----------------------------
; '&NAME expr' entry definition, &NAME resolution
; and the (COL ref) / (ROW ref) / (CELL col row)
; S-expression forms are body functions since 239
; (they shipped as the EXCNAM module, id 2, in 209
; and were moved into the body because a basic
; feature must not depend on the resident module;
; EXCNAM is abolished, and an old EXCNAM file
; loaded with '/' X is simply never called for
; these). Modules must not claim '&' words or the
; CELL/COL/ROW head words. The form entry slot
; (+13) is reserved and uncalled.
;
; --- the name table (209) ----------------------------------------
; The name table lives in the body, in the tail of
; the cell pool (MAXREC dropped 1152 -> 1128 to
; reserve it). pools_clear empties it: '/' C and
; sheet load clear all names. It is not persisted
; in CALC1 (212 CALC2 will read it here).
;   EX_NAMECNT  count byte (0..EX_NAME_MAX)
;   EX_NAMETAB  entries of 11 bytes: name[8]
;               NUL-padded uppercase, row (0-based),
;               col (0-based), reserved (0)
EX_NAMECNT      equ     0c680h
EX_NAMETAB      equ     0c681h
EX_NAME_MAX     equ     32

; --- the line hook protocol (225, for 213) -----------------------
; Called from line_input for control keys other
; than ESC / RETURN / Tab / BS: A = key code. The
; handler may rewrite EX_LINEBUF and (EX_ED_LEN)
; (at most EX_MAXTEXT bytes) and returns carry
; clear when it handled the key; the body redraws
; the edit line either way. Carry set declines and
; the key is ignored, exactly as before 225.
;
; Ctrl+Y cell pointing (213) does not ride this
; hook: the line hook is not EMM-swapped, and the
; pointing loop needs the module resident for its
; whole run, so the body dispatches it as EXCLAY
; command-entry feature 5 through the auto-load
; stub instead (only while a cell entry is being
; edited; file-name prompts ignore Ctrl+Y). The
; feature moves the body cursor as a pointing
; cursor (EX_SVC_ADJVIEW / EX_SVC_DRAWALL redraw),
; RETURN appends the pointed reference to
; EX_LINEBUF, ESC cancels untouched, and the
; cursor returns to the edited cell either way.
; Result code in A: 0 inserted, 1 no room to
; append, 2 cancelled; module unavailable is the
; stub's explicit NO EXCLAY and editing continues.
;
; --- evicted features and auto-load (225) ------------------------
; A feature evicted from the body (CSV export /
; import, and the GRAPH button form in 240) keeps
; its historical entry points as
; body stubs. A stub dispatches through the
; command entry (A = feature code) only while the
; owning module id is resident. With no module
; resident the stub first tries to load the file
; EXCALC from the current drive; with a foreign
; module resident, or no EXCALC file, it fails
; explicitly (NO EXCALC / ERROR) and never
; silently replaces the resident module - '/' X
; is the deliberate swap.

; --- EMM module swap (240) ---------------------------------------
; When an EMM pool (121) is present, the body keeps
; every '/'-X-loaded module image (id 1..5) in one
; pool extent and swaps images through the window
; on demand, so several modules serve one sheet:
; a hook the resident module declines is retried
; against each registered module, and the entry
; module's image is restored before the hook
; returns (a handler evaluating cells re-enters
; hooks from inside module code). Consequences
; for module authors:
;   - A declining handler must leave tokbuf and
;     (p_ptr) untouched, so the retry sees the
;     same word and parse position.
;   - Module state in the window does not survive
;     a swap: the image swapped back in is the
;     pristine load image, and the init entry
;     (A = 0) runs on every swap-in. Keep state in
;     the body (like the name table) or rebuild it
;     in init.
;   - The CSV stubs swap the standard module in
;     when it is registered; it then stays resident
;     (later hooks swap other modules back as
;     needed). The line hook is not swapped yet.
; Without EMM none of this engages and the
; single-resident-module rules above are exact.

; --- side-effect button forms (210) ------------------------------
; The EXCSFX module (id 3, src/exsfx.z80) serves the
; button-context side-effect forms through the
; evaluator entry in SX mode: (GOTO ref),
; (SET ref value), (SETF ref text...),
; (STORE "name" range), (MERGE "name" [anchor]),
; (INSROW n), (DELROW n). Like the body's own
; SEQ/LOADCSV/LOADIF and the standard module's
; GRAPH, they are valid only while EX_IN_BUTTON is
; nonzero; in a formula cell the handler declines
; untouched and the cell is #ERR, exactly as with
; no module resident. There is no auto-load for
; these forms: load EXCSFX once with '/' X (with
; an EMM pool it then swaps in on demand, 240;
; without one it must be the resident module when
; the button fires). STORE writes a plain CALC1
; subset file (absolute coordinates kept), so '/'
; L can read it; MERGE reads such a file back
; without clearing, offset by the anchor (default
; A1 = no offset). INSROW/DELROW move cells and
; name-table coordinates but never rewrite
; references inside formula texts.

; --- cell records ------------------------------------------------
EX_R_ROW        equ     0
EX_R_COL        equ     1
EX_R_TYPE       equ     2
EX_R_STATE      equ     3
EX_R_VAL        equ     4       ; narrow value (7 bytes)
EX_R_TXTLEN     equ     13
EX_R_FMT        equ     15      ; (211) format byte (below)
EX_T_NUM        equ     1
EX_T_FORM       equ     3
EX_S_ERR        equ     3

; --- shared data appended in 225 ---------------------------------
EX_LINEBUF      equ     07200h  ; line_input text (160)
EX_CELLBUF      equ     07380h  ; scratch / CSV field (128)
EX_FMTBUF       equ     07400h  ; fmt_num output (48)
EX_NAMEBUF      equ     07430h  ; TOSD file name (10 used)
EX_POOL_NEXT    equ     0744ch  ; u16 record count bound
EX_FC_I         equ     07465h  ; find_cell found index
EX_N_CELLS      equ     07450h  ; u16 live cell count
EX_SC_SRC       equ     0746ch  ; classify/set_cell text
EX_SC_LEN       equ     0746eh
EX_ED_LEN       equ     07636h  ; line_input length
EX_CSV_F_ROW    equ     07665h  ; CSV import anchor/filter
EX_CSV_F_COL    equ     07666h
EX_CSV_FILTER   equ     07667h
EX_CSV_FVAL     equ     07668h  ; narrow filter value (7)
EX_CSV_TMP      equ     0766fh
EX_MAXROW       equ     99
EX_MAXCOL       equ     26
EX_MAXTEXT      equ     120

; --- shared data appended in 209 ---------------------------------
EX_P_ERR        equ     07599h  ; parse error flag
EX_CB_OP        equ     0759ah  ; infix pending operator
EX_T_ROW        equ     0759bh  ; tok_to_ref output
EX_T_COL        equ     0759ch
EX_SX_N         equ     075f4h  ; S-expr operand count

; --- shared data appended in 210 ---------------------------------
; The side-effect button forms (EXCSFX module, id 3:
; GOTO / SET / SETF / STORE / MERGE / INSROW /
; DELROW) need the cursor/view state and the dirty
; flag. Addresses are the body's fixed variable
; layout (calc.z80 equ block); no body code changed.
EX_CUR_ROW      equ     07444h  ; cursor row (0-based)
EX_CUR_COL      equ     07445h  ; cursor col (0-based)
EX_TOP_ROW      equ     07446h  ; first visible row
EX_LEFT_COL     equ     07447h  ; first visible col
EX_DIRTY        equ     07448h  ; unsaved-changes flag
EX_CFG_VISC     equ     07694h  ; visible columns (pitch)
EX_SC_TYPE      equ     0746bh  ; set_cell input type
EX_FMT_SRC      equ     07503h  ; fmt_num input: pointer
                                ; to a narrow value
                                ; (ix_val_src sets it;
                                ; 210 sets it directly)

; --- layout (211) ------------------------------------------------
; Per-column widths and per-cell formats are body
; drawing state; the setting UI is the EXCLAY
; module (id 4, src/exclay.z80). The body stubs
; for '/' W and '/' F dispatch feature codes 1/2
; on the command entry with the CSV auto-load
; pattern (resident or EMM-registered dispatch,
; EXCLAY file auto-load when nothing is resident,
; explicit NO EXCLAY otherwise). The module
; returns a result code in A: 0 = OK message,
; 1 = ERROR message, 2 = silent cancel.
;
; Column widths: EX_COLWID holds 26 pitch bytes
; (field width + 1 gap, 4..20), reset to the
; config pitch by pools_clear ('/' C and sheet
; load) and at start-up. The visible column count
; (EX_CFG_VISC) is recomputed by the body from
; the widths at (EX_LEFT_COL): columns fitting
; the grid width (EX_SCRW-3 chars: 37 in
; 40-column mode, 77 in 80-column mode, roadmap
; 232), at least one. EX_SCRW is the body's
; DISP_INFO probe result (40 or 80), refreshed at
; every draw_all / emit_row; EX_SCRH (B23) is the
; same probe's row count (25/16/12). Modules that
; draw through the body services (draw_all,
; row24_msg) need no geometry logic of their own,
; and no module writes text VRAM directly.
;
; Cell format: record offset EX_R_FMT, zero at
; allocation and preserved across re-entry of
; the same cell (set_cell). Bits: 0-1 alignment
; (0 auto = number/error right, label/button
; left; 1 left, 2 centre, 3 right), 2-4
; foreground colour (0 = the type default,
; 1..7 = attribute colour; the cursor colour
; still wins for the colour), 5 reverse (B38:
; rendered as attribute bit 3, so the foreground
; colour becomes the cell background - the X1
; text attribute has no background field; the
; cursor cell reverses in cursor red), 6-7
; reserved (write 0). Layout is
; carried by CALC2 sheet files (212, body code);
; a sheet drawn with no module resident keeps
; its layout - only changing it needs EXCLAY.
EX_COLWID       equ     0c640h  ; 26 pitch bytes
EX_ED_PROMPT    equ     07637h  ; line_input prompt ptr
EX_LI_PRE       equ     07642h  ; line_input prefill ptr
EX_CFG_PITCH    equ     07692h  ; config pitch (default)
EX_SCRW         equ     0c65dh  ; (232) text columns 40/80
EX_SCRH         equ     0c65eh  ; (B23) text rows 25/16/12;
                                ; grid rows = EX_SCRH-3,
                                ; message row = EX_SCRH-1

; --- LOADCSV / LOADIF (211) --------------------------------------
; The LOADCSV / LOADIF button forms moved from
; the body into the standard module (id 1) in
; 211, funding the layout drawing (SEQ followed
; in 212). They are served through the evaluator
; entry in SX mode, button context only, exactly
; like GRAPH: with no standard module resident
; or registered they decline and the button
; reports ERROR (the CSV auto-load does not
; engage for a form - but a SEQ that runs a CSV
; file command first, or any earlier '/' X load
; or EMM registration, makes them work).

; --- SEQ + paste transform (212) ---------------------------------
; SEQ moved from the body into the standard module
; (id 1) in 212, joining GRAPH / LOADCSV / LOADIF:
; evaluator entry, SX mode, button context only,
; decline untouched otherwise. A SEQ button with
; no standard module resident or EMM-registered
; reports ERROR, exactly like GRAPH (the file
; command auto-load does not engage for a form).
;
; The paste reference-shifting transform ('/' P of
; a formula cell, roadmap 208) moved from the body
; into EXCLAY (id 4) as command-entry feature 3,
; funding the CALC2 sheet format in the body (the
; save format is essential-grade and stays body
; code; editing aids are the eviction grade). The
; body stub dispatches like '/' W and '/' F
; (resident / EMM swap / EXCLAY auto-load), but on
; unavailability the paste degrades to verbatim
; instead of failing: the formula still pastes,
; only the reference shifting is lost. Feature 3
; reads the clipboard (EX_CLIPBUF: +0 type, +1
; source row, +2 source col, +3 text length, +4
; text) and the cursor (EX_CUR_ROW / EX_CUR_COL),
; writes the shifted text to EX_LINEBUF and its
; length to EX_PX_LEN, and returns A = 0, or
; A = 1 when the result would exceed EX_MAXTEXT
; (the body then reports ERROR and pastes
; nothing, as the body transform did).
EX_CLIPBUF      equ     0c800h  ; clipboard block (128)
EX_PX_LEN       equ     076fbh  ; paste transform output len
;
; The move-after-entry setting prompt ('/' M)
; also moved into EXCLAY in 212 as feature 4:
; one key picks N/U/D/L/R (anything else keeps
; the setting), stored as the letter in
; EX_MV_MODE. The body applies the setting after
; each entry, module or not. Result code 2
; (silent) either way.
EX_MV_MODE      equ     07460h  ; move-after-entry letter
