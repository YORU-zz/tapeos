; capdef.inc - capability query definitions (roadmap 94,
; interface-spec sections 9 and 10.1). Header only: IDs
; and value codes shared by the two capability drivers.
; It carries no table and no code, so including it does
; not couple the drivers to each other.
;
; The split (user decision 2026-12-02): the capability
; SUMMARY and the capability DETAIL table are separate
; drivers. CAPSUM (src/capsum.inc) answers the summary
; IDs below and is what the machine-information API
; (roadmap 65, not yet implemented) will return; CAPDET
; (src/capdet.inc) answers the detail IDs and belongs to
; the graphics driver (roadmap 42, not yet implemented).
; A build for hardware without a display can ship CAPSUM
; alone and leave CAPDET (and the graphics driver) out.
; Neither driver references the other; a caller that
; wants both loads both.
;
; Query convention (both drivers, load 0x4000):
;   +0  jp main    print the table (82 argument form:
;                  one hex-digit argument queries one ID
;                  and prints YES / NO / UNKNOWN)
;   +3  jp query   in: A = capability ID
;                  out: A = CAP_NO / CAP_YES / CAP_UNK,
;                  carry set when the ID is out of range
;                  (A = CAP_UNK then); BC/DE/HL preserved
;   +6  db "CAPS" / "CAPD", version, machine, count,
;       then count value bytes in ID order
;
; Values are three-valued (spec section 10): unknown is
; never rounded down to no. Optional hardware whose
; presence is not probed (analog palette, family
; variants) answers CAP_UNK.  EMM and CTC are actively
; probed on X1 builds (B19); other builds answer
; CAP_UNK for them rather than guessing.
;
; Machine codes are the formal TOS numbering table
; (B19, 2026-12-26): 0 unknown, 1 X1, 2 PC-8801,
; 3 MZ-80B, 4 MZ-80K, 5 MZ-2000, 6 MZ-700.  Codes
; are never reused; variants (X1turbo etc.) are
; reported through capability IDs, not new codes,
; until a build target of their own exists.

CAP_NO          equ     0
CAP_YES         equ     1
CAP_UNK         equ     2

; summary IDs (CAPSUM)
CAP_TEXT        equ     0       ; text display
CAP_COLOR       equ     1       ; text colour (8 colours)
CAP_GRAPHICS    equ     2       ; graphics plane
CAP_PCG         equ     3       ; programmable characters
CAP_PSG         equ     4       ; PSG sound
CAP_BEEP        equ     5       ; beeper (IOCS BEEP)
CAP_FD          equ     6       ; floppy disk
CAP_TAPE        equ     7       ; cassette tape
CAP_EMM         equ     8       ; EMM board (active probe)
CAP_CTC         equ     9       ; CTC timer (active probe)
CAP_SUM_N       equ     10

; detail IDs (CAPDET, graphics-driver territory)
CAPD_GRAM       equ     0       ; graphics RAM plane
CAPD_PALETTE    equ     1       ; digital palette
CAPD_ANALOG     equ     2       ; analog palette
CAPD_LINE200    equ     3       ; 200-line graphics
CAPD_LINE400    equ     4       ; 400-line graphics
CAPD_KANJI      equ     5       ; kanji glyphs drawn in GRAM
CAPD_PCGREDEF   equ     6       ; PCG redefinition
CAPD_TEXT80     equ     7       ; 80-column text
CAP_DET_N       equ     8

; formal machine codes (B19)
CAP_M_UNKNOWN   equ     0
CAP_M_X1        equ     1
CAP_M_PC88      equ     2
CAP_M_MZ80B     equ     3
CAP_M_MZ80K     equ     4
CAP_M_MZ2000    equ     5
CAP_M_MZ700     equ     6
