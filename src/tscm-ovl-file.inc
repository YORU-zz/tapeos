; tscm-ovl-file.inc - file primitives module.
; ===============================================================
; file primitives
; ===============================================================
; (load "NAME"): evaluate the file's forms in the global
; env, print nothing, return #t.  Missing file: E_TAPE.
p_load:
        call    pa_arg1
        ld      (op_a), hl
        call    pa_end
        ld      hl, tscm_loadbuf
        ld      (tscm_fdest), hl
        ld      hl, 512
        ld      (tscm_fcap), hl
        ld      hl, (op_a)
        call    file_find
        jr      c, pl_foreign
        call    file_read_data
        jr      nc, pl_eval
pl_foreign:
        ld      hl, (op_a)
        ld      de, 512
        call    foreign_loadbuf
        jp      c, throw_tape
pl_eval:
        ld      hl, (rd_ptr)
        ld      (tscm_rd_save), hl
        ld      hl, (rd_end)
        ld      (tscm_rd_save + 2), hl
        ld      hl, tscm_loadbuf
        ld      de, (tscm_filelen)
        call    run_source
        ld      hl, (tscm_rd_save)
        ld      (rd_ptr), hl
        ld      hl, (tscm_rd_save + 2)
        ld      (rd_end), hl
        jp      ret_true

; (file-exists? "NAME") -> #t / #f
p_fileexists:
        call    pa_arg1
        push    hl
        call    pa_end
        pop     hl
        ld      (op_a), hl
        call    file_find
        jp      nc, ret_true
        ld      hl, (op_a)
        call    name_to_cfio
        jp      c, ret_false
        call    foreign_exists
        jp      c, ret_false
        jp      ret_true

; (file-read "NAME") -> string of the file's bytes
; (at most 4096; larger files are E_TAPE).
p_fileread:
        call    pa_arg1
        ld      (op_a), hl
        call    pa_end
        ld      hl, tscm_loadbuf
        ld      (tscm_fdest), hl
        ld      hl, 512
        ld      (tscm_fcap), hl
        ld      hl, (op_a)
        call    file_find
        jr      c, pfr_foreign
        call    file_read_data
        jr      nc, pfr_make
pfr_foreign:
        ld      hl, (op_a)
        ld      de, 512
        call    foreign_loadbuf
        jp      c, throw_tape
pfr_make:
        ld      hl, tscm_loadbuf
        ld      de, (tscm_filelen)
        jp      make_string

; (file-write "NAME" "text") -> #t.  FS1 media natively;
; a foreign-format FD medium (CP/M / FAT / Hu-BASIC) goes
; through CFIO (116), decided by read-only detection
; before anything is written, so the legacy-TOSD refusal
; and the CP/M confirmation gate both keep their shape.
p_filewrite:
        call    st_nowriter             ; writer owns index
        call    pa_arg1
        ld      (op_a), hl
        ld      hl, (pa_rest)
        call    pa_arg1
        ld      (op_b), hl
        call    pa_end
        ld      hl, (op_b)
        call    need_str
        push    hl
        call    str_obj_addr
        ld      (tscm_wsrc2), hl
        pop     hl
        call    str_obj_len
        ld      (tscm_wlen), hl
        call    foreign_kind            ; a = kind or 0
        cp      3
        jr      z, pfw_foreign
        cp      5
        jr      z, pfw_foreign
        cp      6
        jr      z, pfw_foreign
        ld      hl, (op_a)
        call    name_from_string
        jp      c, throw_tape
        ld      hl, (tscm_wsrc2)
        ld      de, (tscm_wlen)
        call    file_write_data
        jp      c, throw_tape
        jp      ret_true
pfw_foreign:
        ld      hl, (op_a)
        call    name_to_cfio
        jp      c, throw_tape
        ld      hl, (tscm_wlen)
        ld      (cfio_len), hl
        ld      de, 513
        or      a
        sbc     hl, de
        jp      nc, throw_tape          ; over staging cap
        ld      hl, (tscm_wsrc2)
        ld      de, CFIO_STAGE
        ld      bc, (cfio_len)
        call    emm_write
        call    foreign_write
        jp      c, throw_tape
        jp      ret_true

; (delete-file "NAME") -> #t / #f (absent).  FS1 only for
; the space reclaim; the entry is cleared either way on
; writable media.  On an FS1 ver.1 volume (descriptor
; generation 3 + flag bit1, fs_is_ver1) the root entry is
; deleted through the FSMOD DELETE service (RST 08H 56h,
; FSMPB name / directory 0 = root), which also reclaims
; the extent; names up to 16 characters work there.  A
; directory name fails in the service and returns #f.
p_deletefile:
        call    st_nowriter             ; writer owns index/PB
        call    pa_arg1
        ld      (op_a), hl
        call    pa_end
        call    file_begin
        jp      c, ret_false
        ld      hl, (op_a)
        call    fs_is_ver1
        jr      c, pdf_v1
        call    name_from_string
        jp      c, ret_false
        call    find_entry
        jp      c, ret_false
        ld      (tscm_wentry), hl
        ld      a, (fs_mode)
        cp      2
        jp      z, throw_tape           ; read-only medium
        cp      1
        jr      nz, pdf_clr
        ld      hl, (tscm_wentry)
        ld      de, 10
        add     hl, de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      (tscm_wstart), de
        inc     hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      a, d
        or      e
        jr      z, pdf_clr
        dec     de
        ld      a, d
        inc     a
        ld      e, a
        ld      d, 0
        push    de                      ; sectors (dir_save_n
                                        ; destroys de)
        ; clear the entry first (DIRBUF/dirblk are valid
        ; from find_entry), then free the extent
        call    pdf_clrsave
        ld      hl, (tscm_wstart)
        pop     de
        call    fs_free_extent
        jp      ret_true
pdf_clr:
        call    pdf_clrsave
        jp      ret_true
pdf_clrsave:
        ld      hl, (tscm_wentry)
        ld      (hl), 0
        call    dir_save_n
        jp      c, throw_tape
        ret

; pdf_v1: hl = name STR on a ver.1 volume -> #t / #f via
; FSMOD DELETE in the root directory.  The name is
; uppercased and space-padded to the 16-byte PB field;
; length outside 1..16 is absent (#f), a non-string
; throws as in name_from_string.
pdf_v1:
        call    need_str
        call    str_obj_len
        ld      a, h
        or      a
        jp      nz, ret_false
        ld      a, l
        dec     a
        cp      16
        jp      nc, ret_false           ; length not 1..16
        inc     a
        push    af                      ; length
        call    fsm_pb0
        ld      hl, FSMPB + 2
        ld      b, 16
        ld      a, 32
pdf_pad:
        ld      (hl), a
        inc     hl
        djnz    pdf_pad
        pop     af
        ld      b, a
        ld      hl, (op_a)
        call    str_obj_addr
        ld      de, FSMPB + 2
pdf_cp:
        ld      a, (hl)
        call    upcase
        ld      (de), a
        inc     hl
        inc     de
        djnz    pdf_cp
        call    svc_wrap
        db      056h                    ; FSMOD DELETE
        jp      c, ret_false
        jp      ret_true

; fsm_pb0: FSMPB zeroed (flags / directory 0 = root /
; reserved fields) with the current drive at +0.  The
; whole block is cleared, so callers must hold no
; ALLOC..COMMIT reservation in it (st_nowriter).
fsm_pb0:
        ld      hl, FSMPB
        ld      b, 64
        xor     a
fsm_z:
        ld      (hl), a
        inc     hl
        djnz    fsm_z
        ld      a, (CUR_DRV)
        ld      (FSMPB), a
        ret


; (dir-list) -> list of (name sectors loadpage), one per
; directory entry on the current drive, in reverse
; directory order (consed while scanning); #f when the
; medium has no readable TOSD/FS1 directory.  sectors is
; the file length in 256-byte records (ceil), loadpage
; the load address high byte (0 = data file); both fit a
; fixnum where raw byte counts / addresses would not.
; Roadmap 69: the file manager's directory model; the
; native layer owns the entry format, Scheme owns the UI.
; GC is collected once up front, then held off while the
; list is built (the partial list is not a root); on an
; E_HEAP throw it stays off -- callers re-enable with
; (gc-mode #t).
;
; FS1 ver.1: the root directory is enumerated through
; the FSMOD ENUM service (RST 08H 5Ch) in batches of 16
; raw 32-byte entries staged in tscm_loadbuf, following
; the next-index output until it reads FFFFh.  Names are
; the 16-byte field with trailing spaces trimmed;
; sectors saturates at 16383 (the fixnum ceiling, a file
; past 4MB).  Directory entries are excluded -- the
; (name sectors loadpage) shape has no directory marker,
; and FILER cannot enter one; subdirectories are simply
; not listed (documented limitation).  fs_mode is set to
; 3 (the resident layer's module-format mode) for the
; scan's own dispatch; every other primitive re-runs
; file_begin before reading fs_mode.  ENUM needs FSMPB,
; so an open stream writer (which owns the PB between
; ALLOC and COMMIT) makes the ver.1 form throw E_TAPE,
; like delete-file.  An ENUM failure before any entry
; returns #f; mid-scan it returns the entries gathered
; so far, mirroring a directory-block read failure.
p_dirlist:
        ld      a, h
        or      l
        jp      nz, throw_arity
        call    file_begin
        jp      c, ret_false
        call    fs_is_ver1              ; DIRBUF = descriptor
        jr      nc, pdl_gc
        call    st_nowriter             ; PB owns ALLOC state;
                                        ; throw before GC off
        ld      a, 3
        ld      (fs_mode), a
pdl_gc:
        ld      a, (gc_on)
        ld      (dl_gcon), a
        or      a
        jr      z, pdl_go
        call    gc_collect
        xor     a
        ld      (gc_on), a
pdl_go:
        ld      hl, 0
        ld      (dl_list), hl
        ld      a, (fs_mode)
        cp      3
        jp      z, pdl_v1
        xor     a
        ld      (dirblk), a
pdl_blk:
        call    dir_load_n
        jp      c, pdl_done
        call    fe_ptrs
        ld      (dl_ptr), hl
        ld      a, b
        ld      (dl_cnt), a
pdl_lp:
        ld      a, (dl_cnt)
        or      a
        jp      z, pdl_next
        dec     a
        ld      (dl_cnt), a
        ld      hl, (dl_ptr)
        ld      a, (hl)
        or      a
        jr      z, pdl_adv
        ld      a, 10
        ld      (dl_nlen), a
pdl_trim:
        ld      a, (dl_nlen)
        or      a
        jr      z, pdl_fields
        dec     a
        ld      e, a
        ld      d, 0
        ld      hl, (dl_ptr)
        add     hl, de
        ld      a, (hl)
        or      a
        jr      z, pdl_cut
        cp      32
        jr      nz, pdl_fields
pdl_cut:
        ld      hl, dl_nlen
        dec     (hl)
        jr      pdl_trim
pdl_fields:
        ld      a, (fs_mode)
        cp      3
        jr      z, pdl_cons             ; ver.1 fields are
                                        ; extracted in pdl_vlp
        ld      hl, (dl_ptr)
        ld      de, 12
        add     hl, de
        ld      e, (hl)                 ; size low
        inc     hl
        ld      d, (hl)                 ; size high
        inc     hl
        inc     hl
        ld      a, (hl)                 ; load high byte
        ld      (dl_page), a
        ld      l, d
        ld      h, 0
        ld      a, e
        or      a
        jr      z, pdl_sec
        inc     hl                      ; ceil(size / 256)
pdl_sec:
        ld      (dl_sec), hl
pdl_cons:
        ; page (0..255) and sectors (0..16383, clamped on
        ; ver.1) are in fixnum range: encode directly.
        ld      a, (dl_page)
        ld      l, a
        ld      h, 0
        add     hl, hl
        inc     hl
        ld      de, 0
        call    mk_cons
        push    hl
        ld      hl, (dl_sec)
        add     hl, hl
        inc     hl
        pop     de
        call    mk_cons
        push    hl
        ld      hl, (dl_ptr)
        ld      a, (dl_nlen)
        ld      e, a
        ld      d, 0
        call    make_string
        pop     de
        call    mk_cons
        ld      de, (dl_list)
        call    mk_cons
        ld      (dl_list), hl
pdl_adv:
        ld      a, (fs_mode)
        cp      3
        jp      z, pdl_vadv
        ld      hl, (dl_ptr)
        ld      de, 16
        add     hl, de
        ld      (dl_ptr), hl
        jp      pdl_lp
pdl_next:
        ld      hl, dirblk
        inc     (hl)
        ld      a, (fs_nblk)
        cp      (hl)
        jr      c, pdl_done
        jr      z, pdl_done
        jp      pdl_blk
pdl_done:
        ld      a, (dl_gcon)
        ld      (gc_on), a
        ld      hl, (dl_list)
        ret

; pdl_vfail: ENUM failed; #f when nothing was gathered
; yet, else the partial list (pdl_done).
pdl_vfail:
        ld      hl, (dl_list)
        ld      a, h
        or      l
        jr      nz, pdl_done
        ld      hl, 2                   ; #f
        ld      (dl_list), hl
        jr      pdl_done

; pdl_v1: FS1 ver.1 root enumeration via ENUM batches.
; dl_idx (the tscm_wentry cell, dead during dir-list)
; holds the next start index between batches.
pdl_v1:
        ld      hl, 0
        ld      (dl_idx), hl
pdl_vb:
        call    fsm_pb0                 ; drive, root dir
        ld      hl, tscm_loadbuf
        ld      (FSMPB + 36), hl        ; entry buffer
        ld      (dl_ptr), hl
        ld      a, 16
        ld      (FSMPB + 26), a         ; capacity, entries
        ld      hl, (dl_idx)
        ld      (FSMPB + 22), hl        ; start index
        call    svc_wrap
        db      05ch                    ; FSMOD ENUM
        jr      c, pdl_vfail
        ld      hl, (FSMPB + 22)
        ld      (dl_idx), hl            ; next / FFFFh = end
        ld      a, (FSMPB + 26)
        ld      (dl_cnt), a             ; entries returned
        or      a
        jr      z, pdl_done             ; 0 = end of directory
pdl_vlp:
        ld      a, (dl_cnt)
        or      a
        jr      z, pdl_vnext
        dec     a
        ld      (dl_cnt), a
        ld      hl, (dl_ptr)
        ld      de, 16
        add     hl, de
        bit     0, (hl)                 ; attribute: directory
        jr      nz, pdl_vadv            ; excluded (see head)
        inc     hl
        inc     hl
        inc     hl                      ; +19 load high byte
        ld      a, (hl)
        ld      (dl_page), a
        ld      de, 5
        add     hl, de                  ; +24 size LE32
        ld      a, (hl)                 ; size byte 0
        inc     hl
        ld      e, (hl)                 ; size byte 1
        inc     hl
        ld      d, (hl)                 ; size byte 2
        inc     hl
        ld      b, (hl)                 ; size byte 3
        ex      de, hl                  ; hl = size >> 8
        or      a
        jr      z, pdl_vclamp
        inc     hl                      ; ceil(size / 256)
pdl_vclamp:
        ld      a, h
        and     0c0h                    ; sectors >= 16384,
        or      b                       ; or size byte 3 set
        jr      z, pdl_vstore
        ld      hl, 03fffh              ; fixnum ceiling
pdl_vstore:
        ld      (dl_sec), hl
        ld      a, 16
        ld      (dl_nlen), a
        jp      pdl_trim
pdl_vnext:
        ld      hl, (dl_idx)
        inc     hl                      ; FFFFh wraps to 0
        ld      a, h
        or      l
        jp      nz, pdl_vb
        jp      pdl_done
pdl_vadv:
        ld      hl, (dl_ptr)
        ld      de, 32
        add     hl, de
        ld      (dl_ptr), hl
        jr      pdl_vlp


