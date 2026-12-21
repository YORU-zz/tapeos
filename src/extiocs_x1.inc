; extiocs_x1.inc - extended IOCS: FAT-style main-memory
; management (ep.31, "kakuchou IOCS no dokuji system-ka").
; Roadmap 163-S1: this file is the pool nucleus (service
; nucleus). The shell command N that used to live here moved
; to cmd_mem.inc (front); it reaches the nucleus only through
; the service table (spec 11) and the MINIT/MDIR/MSTORE/MFREE
; IOCS seats.
; X1 first; included only when EXTIOCS is defined (the X1
; classic target). See ../extended-iocs.md and the ep.31
; verification memo in ../spec-notes.md.
; ---------------------------------------------------------------
; The novel's ep.31 programme, cut to this item's scope:
; the CALL table stays compatible (existing entries 0-27
; keep their numbers and conventions), and the memory
; management that ep.31 unified with the RAMDISK is brought
; to main memory: a pool of 256-byte blocks is managed by a
; FAT chain discipline so that executable images can live
; in memory under names and be listed / loaded / freed from
; the shell - the ep.31 picture of DIR for memory.
;
; Pool layout (main memory, X1):
;   MEMBASE = 09000h, up to MEMMAXB = 64 blocks (16 KB).
;   block 0: directory block - "TMEM" magic, version 1,
;     total blocks at +6 (LE16), then 8 entries x 16 bytes
;     at +16 in the TOSD entry layout (name 10 / start
;     block / size / load address). At most 8 resident
;     images in this first version.
;   block 1: FAT block - 64 entries x LE16 at +0.
;     0000h = free; a link is 8000h | next block, where the
;     top bit is the ep.31 class mark (1 = main memory,
;     the executable class); 0ffffh = end of chain.
;     Blocks 0 and 1 are permanently 0ffffh (system blocks).
;   blocks 2..: image data, chained in allocation order.
;
; New IOCS entries (X1 only; the slots were stubs on X1):
;   17 MINIT   hl = requested blocks (1..64); hl = 0 is a
;              query -> hl = granted blocks. carry = error.
;              Configuring formats the pool (directory and
;              FAT are rebuilt; resident images are lost),
;              like the I command reformats the RAMDISK.
;              hl is the return value: a documented
;              exception to the register convention, the
;              same pattern as RINIT (26).
;   18 MDIR    -> hl = directory block address (MEMBASE).
;              carry = error if the pool is not
;              initialised. hl is the return value
;              (documented exception); bc/de preserved.
;   19 MSTORE  hl = name (10 bytes, space padded, the TOSD
;              convention), de = source, bc = length.
;              Allocates a FAT chain, copies the image in
;              and records de as its load address. A name
;              that is already in use is an error (free it
;              first) - unlike TOSD's W, MSTORE never
;              destroys the old image on a failed store.
;              carry = error (uninitialised, bad length,
;              duplicate name, directory full, pool full).
;              bc/de/hl preserved.
;   27 MFREE   hl = name. Frees the image's chain and
;              clears its entry. carry = error
;              (uninitialised / not found). bc/de/hl kept.
; Pool total / liveness (2026-12-21, TMSH TOS spec):
; the directory itself is the single source of truth -
; "TMEM" magic at MEMDIR and total blocks at MEMDIR + 6.
; The old mm_blocks cell (0E91Bh) overlapped the shared
; rd_base cell and is gone; auto-grow / compact /
; shrink live in the demand paths (poolgrow.inc), not
; in this nucleus (3 bytes of seat spare).
; Loading an image back to its recorded address and
; running it is a shell-layer function (the N R command),
; built on the directory interface above - the same split
; as TOSD, whose named-file layer is not part of IOCS.
;
; What ep.31 lists but this item deliberately does NOT do
; (see the verification memo for the full cut):
;   - the relocation loader's move into the system
;     (reloc-plan stage 3; TOSR images keep self-relocating,
;     which already defers rewriting to execution time)
;   - the RST relative-call executable format with IX/IY
;     conventions (relocatable line, later stages)
;   - the multitask experiment (ep.32 / roadmap item 5)
;   - TinyBASIC (roadmap item 6)
; The GRAM side of the novel's "all RAM under FAT" is not
; reproduced: the X1 GRAM is cell-addressed and cannot be a
; linear block store (established in the SCED work), so the
; managed space here is the main-memory pool only.
; ---------------------------------------------------------------

; (MEMBASE / MEMMAXB / MEMDIR / MEMFAT live in machine_x1.inc
; since roadmap 163-S2: the front's N command reads the pool
; directory directly, so the equates must exist in both images.)

ext_start:
; ---------------------------------------------------------------
; helpers
; ---------------------------------------------------------------

; mm_fatptr: a = block -> hl = &FAT[block].
; (MEMFAT is page-aligned by design, and a < 128 always.)
mm_fatptr:
        add     a, a
        ld      l, a
        ld      h, MEMFAT / 256
        ret

; mm_fatget: a = block -> hl = FAT value. destroys de.
mm_fatget:
        call    mm_fatptr
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ex      de, hl
        ret

; mm_fatset: a = block, de = value.
mm_fatset:
        call    mm_fatptr
        ld      (hl), e
        inc     hl
        ld      (hl), d
        ret

; mm_tmem: zero flag iff the pool directory is live
; ("TMEM" magic; the total at MEMDIR + 6 is then the
; granted block count). Destroys AF/DE/HL.
mm_tmem:
        ld      hl, (MEMDIR)
        ld      de, 'T' + 'M' * 256
        or      a
        sbc     hl, de
        ret     nz
        ld      hl, (MEMDIR + 2)
        ld      de, 'E' + 'M' * 256
        or      a
        sbc     hl, de
        ret

; mm_blkaddr: a = block -> hl = block address (shell
; service 11). (MEMBASE is page-aligned by design.)
mm_blkaddr:
        add     a, MEMBASE / 256
        ld      h, a
        ld      l, 0
        ret

; mm_probe: write a test byte at hl and read it back.
; carry set on mismatch. hl preserved.
mm_probe:
        ld      (hl), 0a5h
        ld      a, (hl)
        cp      0a5h
        ret     z                       ; carry clear from cp
        scf
        ret

; mm_find: (mm_nptr) = name -> hl = entry, carry clear;
; or carry set. 8 entries at MEMDIR + 16.
mm_find:
        ld      hl, MEMDIR + 16
        ld      b, 8
mf_lp:
        ld      a, (hl)
        or      a
        jr      z, mf_next              ; free slot
        push    hl
        push    bc
        ld      de, (mm_nptr)
        ld      b, 10
mf_cmp:
        ld      a, (de)
        cp      (hl)
        jr      nz, mf_dif
        inc     hl
        inc     de
        djnz    mf_cmp
        pop     bc
        pop     hl
        or      a
        ret                             ; found
mf_dif:
        pop     bc
        pop     hl
mf_next:
        ld      de, 16
        add     hl, de
        djnz    mf_lp
        scf
        ret

; mm_countfree: -> hl = free blocks among 2..total-1.
; (b = block cursor, c = count; mm_fatget keeps bc.)
mm_countfree:
        ld      bc, 0200h               ; b = 2, c = 0
mcf_lp:
        ld      a, (MEMDIR + 6)
        cp      b                       ; block vs total
        jr      z, mcf_done
        jr      c, mcf_done
        ld      a, b
        call    mm_fatget               ; hl = FAT value
        ld      a, h
        or      l
        jr      nz, mcf_next
        inc     c
mcf_next:
        inc     b
        jr      mcf_lp
mcf_done:
        ld      l, c
        ld      h, 0
        ret

; mm_alloc1: -> a = first free block (>= 2), carry if
; none. bc preserved (rd_mm_alloc rides head/prev there).
mm_alloc1:
        push    bc
        ld      b, 2
ma_lp:
        ld      a, (MEMDIR + 6)
        cp      b
        jr      z, ma_none
        jr      c, ma_none
        ld      a, b
        call    mm_fatget
        ld      a, h
        or      l
        jr      z, ma_found
        inc     b
        jr      ma_lp
ma_found:
        ld      de, 0ffffh              ; mark it allocated at
        ld      a, b                    ; once (MSTORE patches
        call    mm_fatset               ; in the real link, or
        ld      a, b                    ; the end mark, later)
        pop     bc
        or      a
        ret
ma_none:
        pop     bc
        scf
        ret

; mm_freechain: free the chain of the entry at (mm_ent).
mm_freechain:
        ld      hl, (mm_ent)
        ld      de, 10
        add     hl, de
        ld      a, (hl)                 ; start block
        ld      (mm_b), a
mfc_lp:
        ld      a, (mm_b)
        call    mm_fatget               ; hl = FAT value
        push    hl
        ld      de, 0
        ld      a, (mm_b)
        call    mm_fatset               ; FAT[b] = free
        pop     hl
        ld      a, h
        cp      080h
        ret     nz                      ; not a link: end mark
        ld      a, l
        ld      (mm_b), a
        jr      mfc_lp

; ---------------------------------------------------------------
; MINIT (17)
; ---------------------------------------------------------------
i_minit:
        push    bc
        push    de
        ld      a, h
        or      l
        jr      z, mi_query             ; hl = 0: report only
        IF      DEFINED EXTIOCS
        ; Roadmap 178: refuse while the RAMDISK rides on this
        ; pool. Formatting (directory + FAT rebuilt) would
        ; free the RAMDISK's chain under the driver and let
        ; its blocks be re-allocated to other images -- silent
        ; corruption on the next RAMDISK access. Switch the
        ; RAMDISK back to the EMM backing first (I <blocks>),
        ; then initialise the pool.
        ld      a, (rd_back)
        or      a
        jr      nz, mi_fail
        ld      a, (rd_shadow + 4)      ; other unit too
        or      a
        jr      nz, mi_fail
        ENDIF
        ld      a, h
        or      a
        jr      nz, mi_clamp            ; requested > 255
        ld      a, l
        cp      MEMMAXB + 1
        jr      c, mi_probe             ; requested <= MEMMAXB
mi_clamp:
        ld      hl, MEMMAXB
mi_probe:
        ld      (mm_len), hl            ; scratch (MSTORE idle)
        ld      hl, MEMBASE             ; probe the pool base
        call    mm_probe                ; (the pool is one
        jr      c, mi_fail              ; contiguous RAM area)
        ; format: zero the directory + FAT blocks (512 bytes)
        ld      hl, MEMDIR
        ld      c, 2                    ; two 256-byte blocks
mi_z:
        ld      b, 0
mi_z1:
        ld      (hl), 0
        inc     hl
        djnz    mi_z1
        dec     c
        jr      nz, mi_z
        ld      hl, mm_magic
        ld      de, MEMDIR
        ld      bc, 4
        ldir                            ; de = MEMDIR + 4 now
        ld      a, 1
        ld      (de), a                 ; format version
        ld      hl, (mm_len)
        ld      (MEMDIR + 6), hl        ; total blocks
        ld      hl, 0ffffh              ; system blocks: end
        ld      (MEMFAT), hl
        ld      (MEMFAT + 2), hl
mi_query:
        call    mm_tmem
        ld      hl, 0
        jr      nz, mi_qdone            ; no pool: granted 0
        ld      hl, (MEMDIR + 6)
mi_qdone:
        or      a                       ; carry clear
        jr      mi_out
mi_fail:
        scf
mi_out:
        pop     de
        pop     bc
        ret

; ---------------------------------------------------------------
; MDIR (18)
; ---------------------------------------------------------------
i_mdir:
        call    mm_tmem
        jr      nz, md_fail
        ld      hl, MEMBASE
        or      a
        ret
md_fail:
        scf
        ret

; ---------------------------------------------------------------
; MSTORE (19)
; ---------------------------------------------------------------
i_mstore:
        push    bc
        push    de
        push    hl
        ld      (mm_nptr), hl
        ld      (mm_src), de
        ld      (mm_len), bc
        call    mm_tmem
        jr      nz, ms_fj               ; uninitialised
        ld      a, b
        or      c
        jr      z, ms_fj                ; length 0 (bc = len)
        ; blocks needed = ((len - 1) >> 8) + 1; the count
        ; doubles as the allocation countdown in ms_alloc.
        ld      hl, (mm_len)
        dec     hl
        ld      a, h
        inc     a
        jr      z, ms_fj                ; 256 blocks: too big
        ld      (mm_need), a
        ; a name already in use is an error (see header)
        call    mm_find
        jr      nc, ms_fj               ; duplicate name
        ld      hl, MEMDIR + 16         ; first free entry
        ld      b, 8
ms_ff:
        ld      a, (hl)
        or      a
        jr      z, ms_ffok
        ld      de, 16
        add     hl, de
        djnz    ms_ff
        jr      ms_fj                   ; directory full
ms_ffok:
        ld      (mm_ent), hl
ms_haveent:
        call    mm_countfree            ; hl = free blocks
        ld      a, (mm_need)
        ld      e, a
        ld      d, 0
        or      a
        sbc     hl, de                  ; free - needed
        jr      c, ms_fj                ; pool full
        jr      ms_body                 ; skip the trampoline
ms_fj:
        jp      ms_fail                 ; trampoline (jr range)
ms_body:
        ; allocate + copy, block by block
        ld      hl, (mm_src)
        ld      (mm_ptr), hl
        ld      hl, (mm_len)
        ld      (mm_rem), hl
        ld      a, 0ffh
        ld      (mm_prev), a
ms_alloc:
        call    mm_alloc1               ; a = block, already
        jr      c, ms_fail              ; marked end-of-chain
        ld      b, a                    ; b = current block
        ld      a, (mm_prev)
        inc     a                       ; prev == 0ffh (none)?
        jr      z, ms_first
        dec     a                       ; a = previous block
        ld      e, b
        ld      d, 080h                 ; class mark | next
        call    mm_fatset               ; FAT[prev] = link(b)
        jr      ms_copy
ms_first:
        ld      a, b
        ld      (mm_first), a
ms_copy:
        ld      a, b
        add     a, MEMBASE / 256        ; block address
        ld      d, a                    ; de = destination
        ld      e, 0
        push    bc                      ; keep b across ldir
        ; n = min(256, remaining)
        ld      bc, (mm_rem)
        ld      a, b
        or      a
        jr      z, ms_cp
        ld      bc, 256
ms_cp:
        push    bc                      ; keep the chunk size
        ld      hl, (mm_ptr)
        ldir                            ; bc bytes: hl/de advance
        ld      (mm_ptr), hl
        pop     bc                      ; chunk size
        ld      hl, (mm_rem)
        or      a
        sbc     hl, bc
        ld      (mm_rem), hl
        pop     bc                      ; b = block again
        ld      a, b
        ld      (mm_prev), a
        ld      a, (mm_need)            ; blocks still to go
        dec     a
        ld      (mm_need), a
        jr      nz, ms_alloc
        ; no terminate step: mm_alloc1 births every block
        ; with the end mark; links replaced all but the last.
        ; fill in the directory entry
        ld      hl, (mm_nptr)
        ld      de, (mm_ent)
        ld      bc, 10
        ldir                            ; de = entry + 10 now
        ex      de, hl
        ld      a, (mm_first)
        ld      (hl), a
        inc     hl
        xor     a
        ld      (hl), a                 ; start block (LE16)
        inc     hl
        ld      de, (mm_len)
        ld      (hl), e
        inc     hl
        ld      (hl), d                 ; size
        inc     hl
        ld      de, (mm_src)
        ld      (hl), e
        inc     hl
        ld      (hl), d                 ; load address = source
ms_ok:                                  ; shared with MFREE:
        or      a                       ; both pushed bc/de/hl
        jr      ms_out
ms_fail:
        scf
ms_out:
        pop     hl
        pop     de
        pop     bc
        ret

; ---------------------------------------------------------------
; MFREE (27)
; ---------------------------------------------------------------
i_mfree:
        push    bc
        push    de
        push    hl
        ld      (mm_nptr), hl
        call    mm_tmem
        jr      nz, mfr_fail
        call    mm_find
        jr      c, mfr_fail
        ld      (mm_ent), hl
        call    mm_freechain
        ld      hl, (mm_ent)
        ld      (hl), 0                 ; name byte 0 = free
        jr      ms_ok                   ; shared epilogues
mfr_fail:
        jr      ms_fail


; ---------------------------------------------------------------
; data
; ---------------------------------------------------------------
mm_magic:
        db      "TMEM"
; Roadmap 163-S2: the mm_* scratch cells shared with the
; front (cmd_mem.inc) are work-RAM equates (machine_x1.inc)
; in the separated build; the labels live here only for the
; single-image builds. mm_magic/mm_len/mm_need/
; mm_prev/mm_first stay image labels (nucleus-private).
        IF      NOT DEFINED FRONT_SEPARATE
mm_nptr:
        dw      0
mm_src:
        dw      0
        ENDIF
        IF      DEFINED NUCLEUS
mm_len equ     0e476h
        ELSE
mm_len:
        dw      0
        ENDIF
        IF      NOT DEFINED FRONT_SEPARATE
mm_ent:
        dw      0
mm_ptr:
        dw      0
mm_rem:
        dw      0
mm_tgt:
        dw      0
mm_b:
        db      0
mm_sub:
        db      0
        ENDIF
        IF      DEFINED NUCLEUS
mm_need equ     0e92fh
        ELSE
mm_need:
        db      0
        ENDIF
        IF      DEFINED NUCLEUS
mm_prev equ     0e930h
        ELSE
mm_prev:
        db      0
        ENDIF
        IF      DEFINED NUCLEUS
mm_first equ     0e931h
        ELSE
mm_first:
        db      0
        ENDIF
