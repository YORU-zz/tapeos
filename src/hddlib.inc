; hddlib.inc - HDD driver (HDDRV) client library for
; TOSD programs (interface-spec section 2.17). HDDRV
; is the module-side block-device driver for the SASI
; hard disk (the novel's X1turbo SASI-IF, ep.128; the
; I/O page 0x0E register map is a reproduction-side
; choice, like the RS-232C board). The nucleus is not
; touched (kernel +/-0 bytes): the driver body lives
; in the MM pool under the name "HDDRV" (RMM shape,
; spec 2.9), installed by running HDDRV once after
; N I. The file layer (drive 3 = HD0:, 2026-12-23)
; does not ride this resident: the pool body does
; not survive 0x9000-seat loads and the NMADR name
; service is evicted by FSMOD module loads, so file
; consumers embed the SASI body (src/hdbody.inc).
; This library remains the driver-layer boundary
; (32-bit functions 3-6 are resident-only).
;
; The including program defines, before the include:
;   IOCS_BASE   IOCS table address (0xE400 / 0xC400)
; and includes src/nmlib.inc before this file.
;
; Resident body layout (name "HDDRV", MM pool):
;   +0..2   magic "HDD", +3 version (1)
;   +4..5   cached capacity low 16 bits, in
;           256-byte blocks (0 = not probed yet);
;           +22..23 hold the high 16 bits (v2)
;   +6      present flag (1 = device answered)
;   +7      last SASI status byte
;   +8..17  CDB scratch (10 bytes; the capacity
;           reply reuses +8..15)
;   +18..19 data buffer pointer (scratch)
;   +20     data length code (scratch)
;   +21     data direction (scratch)
;   +22..23 capacity high 16 bits (v2)
;   +24     interface entry
;
; Interface entry (called at base + 24):
;   A = function
;   0 info   -> HL = capacity in blocks (<= 65535),
;               carry clear; carry set when no
;               device answers
;   1 read   DE = block, HL = buffer (256 bytes)
;   2 write  DE = block, HL = buffer (256 bytes)
;   3 probe  TEST UNIT READY; carry set when no
;               device answers
;   4 info32 -> HL = capacity low, DE = high
;               (500MB class: 21-bit SASI LBA)
;   5 read32 DE = block low, BC = block high,
;               HL = buffer
;   6 write32 same as read32
;   Read/write preserve BC/DE/HL (the DREAD/RREAD
;   contract). Errors: carry set, A = code:
;   1 no device, 2 block out of range, 3 timeout,
;   4 CHECK CONDITION (status byte at body +7),
;   5 unknown function. Success: A = 0 (info
;   excepted: HL = capacity, A = 0).
;
; Library routines (errors carry set + A = code,
; 1 = no HDDRV resident or no device):
;   hdd_base   -> HL = HDDRV body base
;   hdd_info   -> HL = capacity in blocks
;   hdd_read   DE = block, HL = buffer
;   hdd_write  DE = block, HL = buffer
;   hdd_probe  -> carry set when no device
;   hdd_info32 -> HL = capacity low, DE = high
;   hdd_read32 DE = block low, BC = high, HL = buf
;   hdd_write32 same as hdd_read32

HDD_IFACE_OFF   equ     24

hdd_name:
        db      "HDDRV     "            ; 10 bytes

; hdd_base: -> HL = base, or carry + A = 1.
hdd_base:
        ld      hl, hdd_name
        xor     a                       ; kind 0: MM pool
        call    nm_find
        jr      c, hdb_none
        or      a
        ret
hdb_none:
        ld      a, 1
        scf
        ret

; hdd_call: A = function; DE/HL as defined.
; Preserves BC/DE/HL for read/write (the resident
; entry does); info returns HL = capacity.
hdd_call:
        ld      (hdd_fn), a
        push    bc
        push    de
        push    hl
        call    hdd_base
        jr      c, hdc_none
        ld      de, HDD_IFACE_OFF
        add     hl, de
        ld      (hdd_ent), hl
        pop     hl
        pop     de
        pop     bc
        ld      a, (hdd_fn)
        push    hl
        ld      hl, (hdd_ent)
        ex      (sp), hl
        ret                             ; tail-jump
hdc_none:
        pop     hl
        pop     de
        pop     bc
        ld      a, 1
        scf
        ret

hdd_info:
        xor     a
        jr      hdd_call
hdd_read:
        ld      a, 1
        jr      hdd_call
hdd_write:
        ld      a, 2
        jr      hdd_call
hdd_probe:
        ld      a, 3
        jr      hdd_call
hdd_info32:
        ld      a, 4
        jr      hdd_call
hdd_read32:
        ld      a, 5
        jr      hdd_call
hdd_write32:
        ld      a, 6
        jr      hdd_call

hdd_fn:         db      0
hdd_ent:        dw      0
