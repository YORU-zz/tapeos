; tscm-ovl-stream.inc - stream primitives module.
; ===============================================================
; stream primitives (line-wise file processing)
; ===============================================================
; (stream-open "NAME") / (stream-open "NAME" "r") opens
; for reading; (stream-open "NAME" "w") for writing.
; Returns a stream descriptor (fixnum 0..3); at most 4
; streams, at most 1 writer.  (stream-readline sd) -> the
; next line as a string without its LF (a trailing CR is
; dropped), #f at end of file; lines longer than 255
; bytes come back in 255-byte chunks.  (stream-writeline
; sd "text") appends the text plus an LF and returns #t.
; (stream-close sd) -> #t.
;
; Reading walks the native entry's extent sector by
; sector (FS1 and legacy TOSD, current drive at open);
; the whole file never has to fit in memory, which is
; the point next to file-read's 384-byte cap.  Writing
; reserves an extent through the kernel streaming pair
; FS_ALLOC / FS_COMMIT (roadmap 110, reached by the
; RST 08H syscall numbers 51H / 52H of roadmap 247)
; with no-reuse, so the old file stays readable until
; close commits the new one; the exact length is
; committed at close and the unused tail returns to
; the free index.  While a writer is open, file-write /
; delete-file / a second writer are refused (the kernel
; reservation owns the free index until COMMIT);
; reading streams and file-read stay usable, which is
; the filter shape: open in, open out, copy line by
; line, close both.  Foreign-format media are refused
; for writing (CFIO has no streaming entry); reading a
; foreign file through a stream is not supported.
; Sector and line buffers are the transient halves of
; tscm_loadbuf, refilled inside each call, so other
; primitives may use the buffer between stream calls;
; the price is one sector re-read per readline call.
; A writer left open at exit is committed by tscm_exit.
; Slot layout (8 bytes): mode (0 free / 1 read /
; 2 write), drive, start record, size (read) or
; reserved sectors (write), position.
K_NAMEBUF       equ     0e358h          ; kernel name cell
K_FW_LEN        equ     0e909h          ; FRONT_CELL + 9
K_FW_SEC        equ     0e90bh          ; FRONT_CELL + 11
K_FW_LOAD       equ     0e920h          ; FRONT_CELL + 32

; st_freeslot: (st_ptr) = free slot, (st_sd) = its
; index; throws E_TAPE when the table is full.
st_freeslot:
        ld      hl, st_table
        ld      b, 4
        xor     a
        ld      (st_sd), a
sfs_lp:
        ld      a, (hl)
        or      a
        jr      z, sfs_ok
        ld      de, 8
        add     hl, de
        ld      a, (st_sd)
        inc     a
        ld      (st_sd), a
        djnz    sfs_lp
        jp      throw_tape
sfs_ok:
        ld      (st_ptr), hl
        ret

; st_get: hl = sd value -> hl = slot, (st_ptr) = slot.
; Throws E_TAPE for a bad or closed descriptor.
st_get:
        call    need_fix
        ld      a, h
        or      a
        jp      nz, throw_tape
        ld      a, l
        cp      4
        jp      nc, throw_tape
        add     a, a
        add     a, a
        add     a, a
        ld      e, a
        ld      d, 0
        ld      hl, st_table
        add     hl, de
        ld      (st_ptr), hl
        ld      a, (hl)
        or      a
        jp      z, throw_tape
        ret

; st_nowriter: throw E_TAPE if a writer is open.
; Preserves hl/de/bc (callers hold the argument list).
st_nowriter:
        push    hl
        push    de
        push    bc
        ld      hl, st_table
        ld      b, 4
stnw_lp:
        ld      a, (hl)
        cp      2
        jp      z, throw_tape
        ld      de, 8
        add     hl, de
        djnz    stnw_lp
        pop     bc
        pop     de
        pop     hl
        ret

; st_secrec: de = record of the sector holding the
; current position of (st_ptr).
st_secrec:
        ld      hl, (st_ptr)
        inc     hl
        inc     hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)                 ; de = start
        inc     hl
        inc     hl
        inc     hl
        inc     hl                      ; hl = &pos+1
        ld      a, (hl)
        ld      l, a
        ld      h, 0
        add     hl, de
        ex      de, hl
        ret

; st_rdsec / st_wrsec: read / write the current sector
; of (st_ptr) through tscm_loadbuf.  Carry = failure.
st_rdsec:
        xor     a
        jr      st_io
st_wrsec:
        ld      a, 1
st_io:
        ld      (st_tmp), a
        call    st_secrec               ; de = record
        push    de
        ld      hl, (st_ptr)
        inc     hl
        ld      a, (hl)                 ; drive
        pop     de
        ld      hl, tscm_loadbuf
        or      a
        jr      nz, st_io_r
        ld      a, (st_tmp)
        or      a
        jp      z, C_DREAD
        jp      C_DWRITE
st_io_r:
        ld      a, (st_tmp)
        or      a
        jp      z, C_RREAD
        jp      C_RWRITE

; st_pos: hl = position of (st_ptr); st_size: hl = the
; size / reserved field.  st_setpos: hl -> position.
st_pos:
        ld      hl, (st_ptr)
        ld      de, 6
        add     hl, de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ex      de, hl
        ret
st_size:
        ld      hl, (st_ptr)
        ld      de, 4
        add     hl, de
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ex      de, hl
        ret
st_setpos:
        ex      de, hl
        ld      hl, (st_ptr)
        push    de
        ld      de, 6
        add     hl, de
        pop     de
        ld      (hl), e
        inc     hl
        ld      (hl), d
        ret

; (stream-open "NAME" ["r"|"w"]) -> sd
p_streamopen:
        call    pa_arg1
        ld      (op_a), hl
        ld      hl, (pa_rest)
        ld      a, h
        or      l
        jr      z, pso_read
        call    pa_arg1
        ld      (op_b), hl
        call    pa_end
        ld      hl, (op_b)
        call    need_str
        call    str_obj_addr
        ld      a, (hl)
        cp      'w'
        jr      z, pso_write
        cp      'r'
        jp      nz, throw_type
pso_read:
        call    st_freeslot
        call    fp_resolve              ; B14 path form
        jp      c, throw_tape
        ld      hl, (tscm_fstart)
        ld      (st_tmp2), hl           ; start
        ld      hl, (tscm_filelen)
        ld      (st_tmp3), hl           ; size
        ld      hl, (st_ptr)
        ld      (hl), 1
        inc     hl
        ld      a, (fs_drv)
        ld      (hl), a
        inc     hl
        ld      de, (st_tmp2)
        ld      (hl), e
        inc     hl
        ld      (hl), d
        inc     hl
        ld      de, (st_tmp3)
        ld      (hl), e
        inc     hl
        ld      (hl), d
        inc     hl
        xor     a
        ld      (hl), a
        inc     hl
        ld      (hl), a
        jp      pso_ret
pso_write:
        call    st_nowriter
        call    st_freeslot
        call    foreign_kind            ; a = kind or 0
        cp      3
        jp      z, throw_tape
        cp      5
        jp      z, throw_tape
        cp      6
        jp      z, throw_tape
        xor     a
        ld      (st_fs2), a
        call    fp_alloc                ; B14 FS2 form
        jp      nc, pso_fs2
        ld      a, (fp_flag)
        or      a
        jp      nz, throw_tape          ; FS2 form failed
        ld      hl, (op_a)
        call    name_from_string
        jp      c, throw_tape
        ld      hl, NAMEBUF
        ld      de, K_NAMEBUF
        ld      bc, 10
        ldir
        ld      hl, 0
        ld      (K_FW_SEC), hl          ; reserve the max
        ld      (K_FW_LOAD), hl
        ld      a, 1                    ; no-reuse
        call    svc_wrap
        db      051h                    ; FS_ALLOC
        jp      c, throw_tape
        ; hl = start record, de = sectors reserved
        ld      (st_tmp2), hl
        ld      (st_tmp3), de
        ld      a, d
        or      e
        jr      nz, pso_wok
        ; nothing reserved: commit empty, then fail
        ld      hl, 0
        ld      (K_FW_LEN), hl
        call    svc_wrap
        db      052h                    ; FS_COMMIT
        jp      throw_tape
pso_fs2:
        ld      a, 1
        ld      (st_fs2), a
        ld      hl, (fp_start)
        ld      (st_tmp2), hl
        ld      hl, (fp_units)
        ld      (st_tmp3), hl
        ld      a, h
        or      l
        jr      nz, pso_wok
        ; nothing reserved: commit empty, then fail
        call    st_commit_fs2_empty
        jp      throw_tape
pso_wok:
        ld      hl, (st_ptr)
        ld      (hl), 2
        inc     hl
        ld      a, (CUR_DRV)
        ld      (hl), a
        inc     hl
        ld      de, (st_tmp2)
        ld      (hl), e
        inc     hl
        ld      (hl), d
        inc     hl
        ld      de, (st_tmp3)
        ld      (hl), e
        inc     hl
        ld      (hl), d
        inc     hl
        xor     a
        ld      (hl), a
        inc     hl
        ld      (hl), a
pso_ret:
        ld      a, (st_sd)
        ld      l, a
        ld      h, 0
        jp      fix_from_int

; (stream-readline sd) -> string or #f
p_streamreadline:
        call    pa_arg1
        push    hl
        call    pa_end
        pop     hl
        call    st_get
        ld      a, (hl)
        cp      1
        jp      nz, throw_tape
        call    st_pos
        push    hl
        call    st_size
        pop     de                      ; de = pos, hl = size
        or      a
        sbc     hl, de
        jp      c, ret_false
        jp      z, ret_false
        xor     a
        ld      (st_len), a
        ld      (st_term), a
        call    st_rdsec
        jp      c, throw_tape
        call    st_pos
        ld      a, l
        ld      (st_off), a             ; offset in sector
psr_lp:
        call    st_pos
        push    hl
        call    st_size
        pop     de
        or      a
        sbc     hl, de
        jr      c, psr_done
        jr      z, psr_done
        ld      a, (st_len)
        cp      255
        jr      z, psr_done
        ld      a, (st_off)
        or      a
        jr      nz, psr_have
        ; crossed into a fresh sector (not the first:
        ; st_off starts at the position offset, and a
        ; zero offset here after consuming means refill;
        ; the first iteration with offset 0 re-reads the
        ; same sector, which is harmless)
        call    st_rdsec
        jp      c, throw_tape
psr_have:
        ld      a, (st_off)
        ld      e, a
        ld      d, 0
        ld      hl, tscm_loadbuf
        add     hl, de
        ld      a, (hl)
        ld      (st_tmp), a
        ld      hl, st_off
        inc     (hl)
        call    st_pos
        inc     hl
        call    st_setpos
        ld      a, (st_tmp)
        cp      10
        jr      z, psr_lf
        ld      a, (st_len)
        ld      e, a
        ld      d, 0
        ld      hl, tscm_loadbuf + 256
        add     hl, de
        ld      a, (st_tmp)
        ld      (hl), a
        ld      hl, st_len
        inc     (hl)
        jr      psr_lp
psr_lf:
        ld      a, 1
        ld      (st_term), a
psr_done:
        ; drop a trailing CR when the line ended at LF
        ld      a, (st_term)
        or      a
        jr      z, psr_make
        ld      a, (st_len)
        or      a
        jr      z, psr_make
        dec     a
        ld      e, a
        ld      d, 0
        ld      hl, tscm_loadbuf + 256
        add     hl, de
        ld      a, (hl)
        cp      13
        jr      nz, psr_make
        ld      hl, st_len
        dec     (hl)
psr_make:
        ld      hl, tscm_loadbuf + 256
        ld      a, (st_len)
        ld      e, a
        ld      d, 0
        jp      make_string

; (stream-writeline sd "text") -> #t
p_streamwriteline:
        call    pa_arg1
        ld      (op_a), hl
        ld      hl, (pa_rest)
        call    pa_arg1
        ld      (op_b), hl
        call    pa_end
        ld      hl, (op_a)
        call    st_get
        ld      a, (hl)
        cp      2
        jp      nz, throw_tape
        ld      hl, (op_b)
        call    need_str
        push    hl
        call    str_obj_addr
        ld      (st_src), hl
        pop     hl
        call    str_obj_len
        ld      (st_wlen), hl
        ; capacity: pos + len + 1 <= min(reserved*256,
        ; 65535), checked before anything is written
        call    st_pos
        ld      de, (st_wlen)
        add     hl, de
        jp      c, throw_tape
        inc     hl
        jp      c, throw_tape
        ld      (st_tmp2), hl           ; new position
        call    st_size                 ; reserved sectors
        ld      a, h
        or      a
        jr      nz, psw_capok            ; >= 256 sectors
        ld      d, l
        ld      e, 0                    ; de = reserved*256
        ld      hl, (st_tmp2)
        or      a
        sbc     hl, de
        jp      c, psw_capok
        jp      nz, throw_tape
psw_capok:
        ; preserve a partial sector already on disk
        call    st_pos
        ld      a, l
        ld      (st_off), a
        or      a
        jr      z, psw_go
        call    st_rdsec
        jp      c, throw_tape
psw_go:
        ld      hl, (st_wlen)
        ld      (st_rem), hl
psw_lp:
        ld      hl, (st_rem)
        ld      a, h
        or      l
        jr      z, psw_lf
        dec     hl
        ld      (st_rem), hl
        ld      hl, (st_src)
        ld      a, (hl)
        inc     hl
        ld      (st_src), hl
        call    st_putc
        jr      psw_lp
psw_lf:
        ld      a, 10
        call    st_putc
        ; flush a trailing partial sector (the next call
        ; re-reads it before appending)
        ld      a, (st_off)
        or      a
        jp      z, ret_true
        call    st_wrsec
        jp      c, throw_tape
        jp      ret_true

; st_putc: append byte a at the writer position,
; flushing full sectors.  (st_off) tracks the offset
; in tscm_loadbuf; position advances in the slot.
st_putc:
        ld      (st_tmp), a
        ld      a, (st_off)
        ld      e, a
        ld      d, 0
        ld      hl, tscm_loadbuf
        add     hl, de
        ld      a, (st_tmp)
        ld      (hl), a
        ld      hl, st_off
        inc     (hl)
        call    st_pos
        inc     hl
        call    st_setpos
        ld      a, (st_off)
        or      a
        ret     nz
        ; sector full: pos already points past it, so
        ; step back one byte for the record computation
        call    st_pos
        dec     hl
        call    st_setpos
        call    st_wrsec
        jp      c, throw_tape
        call    st_pos
        inc     hl
        jp      st_setpos

; (stream-close sd) -> #t
p_streamclose:
        call    pa_arg1
        push    hl
        call    pa_end
        pop     hl
        call    st_get
        ld      a, (hl)
        cp      2
        jr      z, psc_write
        ld      (hl), 0
        jp      ret_true
psc_write:
        call    st_commit
        jp      c, throw_tape
        jp      ret_true

; st_commit: commit the writer at (st_ptr) and free
; the slot.  Carry = failure (slot freed either way).
st_commit:
        ld      a, (st_fs2)
        or      a
        jr      nz, st_commit_fs2
        call    st_pos
        ld      (K_FW_LEN), hl
        ld      hl, 0
        ld      (K_FW_LOAD), hl
        ld      hl, (st_ptr)
        inc     hl
        ld      a, (hl)
        ld      (CUR_DRV), a
        call    svc_wrap
        db      052h                    ; FS_COMMIT
        push    af
        ld      hl, (st_ptr)
        ld      (hl), 0
        pop     af
        ret

; st_close_writer: commit any open writer (exit path,
; best effort).
st_close_writer:
        ld      hl, st_table
        ld      b, 4
stcw_lp:
        ld      a, (hl)
        cp      2
        jr      z, stcw_go
        ld      de, 8
        add     hl, de
        djnz    stcw_lp
        ret
stcw_go:
        ld      (st_ptr), hl
        jp      st_commit

; st_commit_fs2: FS2_COMMIT for the writer at
; (st_ptr); the name/parent saved at ALLOC time
; ride in st_wname/st_wdir (B14).  Slot freed
; either way; carry = failure.
st_commit_fs2:
        call    st_pos
        ld      (st_tmp2), hl           ; length
        call    fsm_pb0
        ld      hl, st_wname
        ld      de, FSMPB + 2
        ld      bc, 16
        ldir
        ld      hl, st_wdir
        ld      de, FSMPB + 18
        ld      bc, 4
        ldir
        ld      hl, (st_tmp2)
        ld      (FSMPB + 26), hl
        ld      hl, (st_ptr)
        inc     hl
        ld      a, (hl)
        ld      (FSMPB), a
        call    svc_wrap
        db      055h                    ; FS2_COMMIT
        push    af
        xor     a
        ld      (st_fs2), a
        ld      hl, (st_ptr)
        ld      (hl), 0
        pop     af
        ret

; st_commit_fs2_empty: commit a zero-length
; FS2 reservation (the ALLOC granted nothing).
st_commit_fs2_empty:
        ld      hl, (st_ptr)
        ld      (hl), 2
        inc     hl
        ld      a, (CUR_DRV)
        ld      (hl), a
        ld      hl, 0
        ld      (st_tmp2), hl
        call    fsm_pb0
        ld      hl, st_wname
        ld      de, FSMPB + 2
        ld      bc, 16
        ldir
        ld      hl, st_wdir
        ld      de, FSMPB + 18
        ld      bc, 4
        ldir
        call    svc_wrap
        db      055h                    ; FS2_COMMIT
        xor     a
        ld      (st_fs2), a
        ld      hl, (st_ptr)
        ld      (hl), 0
        ret
