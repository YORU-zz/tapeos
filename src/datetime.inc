; datetime.inc - DATE / TIME / CAL: date and time
; commands for scripts (TOSD programs, load 0x4000).
; User request 2026-12-14: now that a plain shell is
; usable, scripts want date/time/calendar commands.
; The shell C command already prints the RTC, but it is
; a resident built-in: it cannot be run from TSHELL /
; TSCMSH scripts, and there is no calendar view.  These
; are the scriptable forms, sharing one body the way
; CAT/MORE/LESS share pager.inc:
;   DT_MODE 0  DATE  2026-12-15 TUE 14:06:06
;   DT_MODE 1  TIME  14:06:06
;   DT_MODE 2  CAL   month calendar (see below)
;
; The clock source is the IOCS RTGET seat (22), whose
; body on the X1 reads the sub-CPU calendar (roadmap
; 26); the X1 family has an RTC, so no manual setting
; or retention scheme is needed there.  On a machine
; whose RTGET seat is a defined-failure stub (no RTC),
; the command prints NO RTC and exits with code 1
; (ARGBUF+63, spec 1.6) instead of inventing a time.
; CAL with explicit month/year arguments does not need
; the RTC at all, so it works even then.
;
; Argument form (roadmap 82): G 4000 [-v] [args].
; The output itself is the purpose of the run and is
; always printed; the banner is not (user rule,
; 2026-12-14): -v / --verbose adds the banner, -V /
; --version as the first argument prints the banner
; only (veropt.inc).  CAL takes [MM [YYYY]] or [YYYY]
; (a single argument over 12 is a year and prints all
; twelve months); no argument means the current month
; from the RTC, with today marked '*'.  DATE and TIME
; take no numeric arguments.  Bad arguments print a
; usage line and exit 1.  Nothing here writes to disk.
;
; Weekday and month length are computed (Zeller's
; congruence, Gregorian leap rule), not read from the
; RTC: RTGET's buffer contract carries no weekday.

IOCS_BASE       equ     0e400h
C_CONOUT        equ     IOCS_BASE + 3 * 2
C_PRTMSG        equ     IOCS_BASE + 3 * 3
C_CRLF          equ     IOCS_BASE + 3 * 4
C_RTGET         equ     IOCS_BASE + 3 * 22
C_ARGADR        equ     IOCS_BASE + 3 * 32

        org     04000h
        jp      dt_main

dt_main:
        call    ver_check               ; -V/--version?
        ret     c                       ; banner only
        call    dt_args                 ; parse; carry=bad
        jp      c, dt_usage
        ld      a, (dt_verb)
        or      a
        jr      z, dt_go
        ld      hl, msg_banner
        call    C_PRTMSG
dt_go:
        IF      DT_MODE = 2
        ; CAL: explicit month/year needs no RTC
        ld      a, (dt_nnum)
        or      a
        jr      nz, dt_cal_args
        call    dt_read_rtc
        jr      c, dt_nortc
        ld      a, (dt_buf)             ; year (2 digits)
        ld      l, a
        ld      h, 0
        ld      de, 2000
        add     hl, de
        ld      (dt_year), hl
        ld      a, (dt_buf + 1)
        ld      (dt_month), a
        ld      a, (dt_buf + 2)
        ld      (dt_today), a           ; mark today
        jp      dt_cal_month
dt_cal_args:
        xor     a
        ld      (dt_today), a           ; no today mark
        ld      a, (dt_nnum)
        cp      2
        jr      z, dt_cal_my
        ; one number: <=12 is a month of the RTC year,
        ; over 12 is a whole year
        ld      hl, (dt_num1)
        ld      a, h
        or      a
        jr      nz, dt_cal_year
        ld      a, l
        cp      13
        jr      nc, dt_cal_year
        ld      (dt_month), a
        call    dt_read_rtc             ; year from RTC
        jr      c, dt_nortc
        ld      a, (dt_buf)
        ld      l, a
        ld      h, 0
        ld      de, 2000
        add     hl, de
        ld      (dt_year), hl
        jp      dt_cal_month
dt_cal_year:
        ld      (dt_year), hl
        ld      a, 1
        ld      (dt_month), a
dt_cal_yloop:
        call    dt_cal_month
        call    C_CRLF
        ld      a, (dt_month)
        inc     a
        ld      (dt_month), a
        cp      13
        jr      nz, dt_cal_yloop
        ret
dt_cal_my:
        ld      a, (dt_num1)
        ld      (dt_month), a
        ld      hl, (dt_num2)
        ld      (dt_year), hl
        jp      dt_cal_month
        ELSE
        call    dt_read_rtc
        jr      c, dt_nortc
        IF      DT_MODE = 0
        ; DATE: 20YY-MM-DD WWW HH:MM:SS
        ld      hl, msg_cent
        call    C_PRTMSG
        ld      a, (dt_buf)
        call    dt_dec2
        ld      a, '-'
        call    C_CONOUT
        ld      a, (dt_buf + 1)
        call    dt_dec2
        ld      a, '-'
        call    C_CONOUT
        ld      a, (dt_buf + 2)
        call    dt_dec2
        ld      a, ' '
        call    C_CONOUT
        ; weekday of 2000+yy-mm-dd
        ld      a, (dt_buf)
        ld      l, a
        ld      h, 0
        ld      de, 2000
        add     hl, de
        ld      (dt_year), hl
        ld      a, (dt_buf + 1)
        ld      (dt_month), a
        ld      a, (dt_buf + 2)
        call    dt_weekday              ; a = 0 Sun..6 Sat
        ld      hl, dt_wdnames
        add     a, a
        add     a, a                    ; 4 bytes per name
        ld      e, a
        ld      d, 0
        add     hl, de
        call    C_PRTMSG
        ld      a, ' '
        call    C_CONOUT
        ENDIF
        ; TIME (and the tail of DATE): HH:MM:SS
        ld      a, (dt_buf + 3)
        call    dt_dec2
        ld      a, ':'
        call    C_CONOUT
        ld      a, (dt_buf + 4)
        call    dt_dec2
        ld      a, ':'
        call    C_CONOUT
        ld      a, (dt_buf + 5)
        call    dt_dec2
        jp      C_CRLF
        ENDIF
dt_nortc:
        ld      hl, msg_nortc
        call    C_PRTMSG
        ld      a, 1
        jp      dt_exit
dt_usage:
        ld      hl, msg_usage
        call    C_PRTMSG
        ld      a, 1
dt_exit:
        ; exit code to ARGBUF+63 (spec 1.6)
        push    af
        call    C_ARGADR
        ld      de, 63
        add     hl, de
        pop     af
        ld      (hl), a
        ret

; dt_read_rtc: fill dt_buf via RTGET; carry set when
; there is no usable RTC (stub seat or nonsense).
dt_read_rtc:
        ld      hl, dt_buf
        call    C_RTGET
        ret     c
        ld      a, (dt_buf + 1)         ; month 1..12
        or      a
        jr      z, dt_rt_bad
        cp      13
        jr      nc, dt_rt_bad
        ld      a, (dt_buf + 2)         ; day 1..31
        or      a
        jr      z, dt_rt_bad
        cp      32
        jr      nc, dt_rt_bad
        ld      a, (dt_buf + 3)         ; hour 0..23
        cp      24
        jr      nc, dt_rt_bad
        ld      a, (dt_buf + 4)         ; minute 0..59
        cp      60
        jr      nc, dt_rt_bad
        ld      a, (dt_buf + 5)         ; second 0..59
        cp      60
        jr      nc, dt_rt_bad
        or      a                       ; carry clear
        ret
dt_rt_bad:
        scf
        ret

        IF      DT_MODE = 2
; dt_cal_month: print (dt_year)-(dt_month) as a
; Sunday-first grid; (dt_today) != 0 marks that day
; with '*' in place of the leading space.
dt_cal_month:
        ld      hl, (dt_year)
        call    dt_dec4
        ld      a, '-'
        call    C_CONOUT
        ld      a, (dt_month)
        call    dt_dec2
        call    C_CRLF
        ld      hl, msg_wdhead
        call    C_PRTMSG
        call    C_CRLF
        ld      a, 1
        call    dt_weekday              ; weekday of 1st
        ld      (dt_wd), a
        call    dt_mdays               ; a = days in month
        ld      (dt_ndays), a
        ; leading blanks: 3 spaces per weekday
        ld      a, (dt_wd)
        or      a
        jr      z, dt_cal_days
        ld      b, a
dt_cal_blank:
        push    bc
        ld      hl, msg_3sp
        call    C_PRTMSG
        pop     bc
        djnz    dt_cal_blank
dt_cal_days:
        ld      a, 1
        ld      (dt_day), a
dt_cal_loop:
        ld      a, (dt_today)
        ld      hl, dt_day
        cp      (hl)
        ld      a, ' '
        jr      nz, dt_cal_mark
        ld      a, '*'
dt_cal_mark:
        call    C_CONOUT
        ld      a, (dt_day)
        call    dt_dec2sp               ; 2 digits, space pad
        ld      a, (dt_wd)
        inc     a
        cp      7
        jr      nz, dt_cal_nowrap
        xor     a
        ld      (dt_wd), a
        call    C_CRLF
        jr      dt_cal_next
dt_cal_nowrap:
        ld      (dt_wd), a
dt_cal_next:
        ld      a, (dt_day)
        ld      hl, dt_ndays
        cp      (hl)
        jr      z, dt_cal_end
        inc     a
        ld      (dt_day), a
        jr      dt_cal_loop
dt_cal_end:
        ld      a, (dt_wd)
        or      a
        ret     z                       ; ended on Saturday
        jp      C_CRLF

; dt_mdays: days in (dt_month) of (dt_year) -> a.
dt_mdays:
        ld      a, (dt_month)
        cp      2
        jr      z, dt_md_feb
        ld      hl, dt_mtab
        dec     a
        ld      e, a
        ld      d, 0
        add     hl, de
        ld      a, (hl)
        ret
dt_md_feb:
        call    dt_leap                 ; carry = leap
        ld      a, 28
        ret     nc
        inc     a
        ret
dt_mtab:
        db      31, 28, 31, 30, 31, 30
        db      31, 31, 30, 31, 30, 31

; dt_leap: carry set when (dt_year) is a leap year
; (Gregorian: /4, except /100 unless /400).
dt_leap:
        ld      hl, (dt_year)
        ld      a, l
        and     3                       ; year mod 4 (low
        jr      nz, dt_lp_no            ; bits decide /4)
        ; divisible by 4: check /100 and /400
        ld      hl, (dt_year)
        ld      de, 100
        call    dt_mod16                ; hl = year mod 100
        ld      a, h
        or      l
        jr      nz, dt_lp_yes           ; not /100: leap
        ld      hl, (dt_year)
        ld      de, 400
        call    dt_mod16
        ld      a, h
        or      l
        jr      z, dt_lp_yes            ; /400: leap
dt_lp_no:
        or      a
        ret
dt_lp_yes:
        scf
        ret
        ENDIF

; dt_weekday: weekday of (dt_year)-(dt_month)-A
; -> A = 0 Sunday .. 6 Saturday.  Zeller's congruence
; (Gregorian): h = (q + 13(m+1)/5 + K + K/4 + J/4
; + 5J) mod 7, 0 = Saturday; Jan/Feb count as months
; 13/14 of the previous year.
dt_weekday:
        ld      (dt_q), a
        ld      hl, (dt_year)
        ld      a, (dt_month)
        ld      (dt_m), a
        cp      3
        jr      nc, dt_wd_go
        add     a, 12
        ld      (dt_m), a
        dec     hl                      ; previous year
dt_wd_go:
        ld      (dt_wy), hl
        ; sum = q
        ld      a, (dt_q)
        ld      l, a
        ld      h, 0
        ld      (dt_sum), hl
        ; + 13(m+1)/5
        ld      a, (dt_m)
        inc     a
        ld      l, a
        ld      h, 0
        ld      de, 13
        call    dt_mul16                ; hl = 13(m+1)
        ld      de, 5
        call    dt_div16                ; hl = quotient
        call    dt_addsum
        ; K = year mod 100, J = year / 100
        ld      hl, (dt_wy)
        ld      de, 100
        call    dt_divmod16             ; hl=J, de=K
        ld      (dt_j), hl
        ld      (dt_k), de
        ex      de, hl
        call    dt_addsum               ; + K
        ld      hl, (dt_k)
        srl     h
        rr      l
        srl     h
        rr      l                       ; K/4
        call    dt_addsum
        ld      hl, (dt_j)
        srl     h
        rr      l
        srl     h
        rr      l                       ; J/4
        call    dt_addsum
        ld      hl, (dt_j)
        ld      de, 5
        call    dt_mul16                ; 5J
        call    dt_addsum
        ld      hl, (dt_sum)
        ld      de, 7
        call    dt_mod16                ; hl = h (0=Sat)
        ld      a, l
        add     a, 6                    ; -> 0=Sunday
        cp      7
        ret     c
        sub     7
        ret
dt_addsum:
        ex      de, hl
        ld      hl, (dt_sum)
        add     hl, de
        ld      (dt_sum), hl
        ret

; dt_mul16: HL = HL * DE (small factors only).
dt_mul16:
        push    bc
        ld      b, d
        ld      c, e
        ld      de, 0
dt_mu_lp:
        ld      a, b
        or      c
        jr      z, dt_mu_end
        ex      de, hl
        add     hl, de
        ex      de, hl
        dec     bc
        jr      dt_mu_lp
dt_mu_end:
        ex      de, hl
        pop     bc
        ret

; dt_divmod16: HL / DE -> HL quotient, DE remainder.
dt_divmod16:
        push    bc
        ld      bc, 0
dt_dm_lp:
        or      a
        sbc     hl, de
        jr      c, dt_dm_end
        inc     bc
        jr      dt_dm_lp
dt_dm_end:
        add     hl, de                  ; remainder
        ex      de, hl
        ld      h, b
        ld      l, c
        pop     bc
        ret
dt_div16:
        jp      dt_divmod16
dt_mod16:
        call    dt_divmod16
        ex      de, hl
        ret

; dt_dec2: print A as two digits, zero padded.
dt_dec2:
        push    bc
        ld      b, '0'
dt_d2_t:
        cp      10
        jr      c, dt_d2_u
        sub     10
        inc     b
        jr      dt_d2_t
dt_d2_u:
        push    af
        ld      a, b
        call    C_CONOUT
        pop     af
        add     a, '0'
        call    C_CONOUT
        pop     bc
        ret
        IF      DT_MODE = 2
; dt_dec2sp: print A as two digits, space padded.
dt_dec2sp:
        push    bc
        ld      b, 0
dt_ds_t:
        cp      10
        jr      c, dt_ds_u
        sub     10
        inc     b
        jr      dt_ds_t
dt_ds_u:
        push    af
        ld      a, b
        or      a
        ld      a, ' '
        jr      z, dt_ds_p
        ld      a, b
        add     a, '0'
dt_ds_p:
        call    C_CONOUT
        pop     af
        add     a, '0'
        call    C_CONOUT
        pop     bc
        ret
; dt_dec4: print HL as four digits, zero padded
; (years 1000..9999 in practice).
dt_dec4:
        ld      de, 100
        call    dt_divmod16             ; hl=hi, de=lo
        push    de
        ld      a, l
        call    dt_dec2
        pop     hl
        ld      a, l
        jp      dt_dec2
        ENDIF

; dt_args: scan argv.  -v/--verbose sets dt_verb;
; numeric tokens fill dt_num1/dt_num2 (CAL only, at
; most two, month 1..12 when two are given, year
; 1900..2199 when a year is given).  Carry set on any
; bad argument.
dt_args:
        xor     a
        ld      (dt_verb), a
        ld      (dt_nnum), a
        ld      (dt_idx), a
        call    get_argc
        ld      a, l
        ld      (dt_cnt), a
dt_arg_lp:
        ld      a, (dt_idx)
        ld      hl, dt_cnt
        cp      (hl)
        jr      nc, dt_arg_done
        call    arg_nth                 ; hl = argv[idx]
        jr      c, dt_arg_done
        push    hl
        ld      de, msg_verb_short
        call    vc_eq
        pop     hl
        jr      z, dt_arg_verb
        push    hl
        ld      de, msg_verb_long
        call    vc_eq
        pop     hl
        jr      z, dt_arg_verb
        ; numeric token?
        call    dt_parse_num            ; hl=value, c=bad
        jr      c, dt_arg_bad
        IF      DT_MODE = 2
        ld      a, (dt_nnum)
        cp      2
        jr      nc, dt_arg_bad
        or      a
        jr      nz, dt_arg_num2
        ld      (dt_num1), hl
        jr      dt_arg_numok
dt_arg_num2:
        ld      (dt_num2), hl
dt_arg_numok:
        ld      a, (dt_nnum)
        inc     a
        ld      (dt_nnum), a
        jr      dt_arg_next
        ELSE
        jr      dt_arg_bad              ; DATE/TIME: none
        ENDIF
dt_arg_verb:
        ld      a, 1
        ld      (dt_verb), a
dt_arg_next:
        ld      a, (dt_idx)
        inc     a
        ld      (dt_idx), a
        jr      dt_arg_lp
dt_arg_done:
        IF      DT_MODE = 2
        ; validate month/year ranges
        ld      a, (dt_nnum)
        or      a
        jr      z, dt_arg_ok
        cp      2
        jr      z, dt_arg_my
        ld      hl, (dt_num1)
        ld      a, h
        or      a
        jr      nz, dt_arg_y1
        ld      a, l
        or      a
        jr      z, dt_arg_bad           ; month 0
        cp      13
        jr      c, dt_arg_ok            ; month 1..12
dt_arg_y1:
        ld      hl, (dt_num1)
        call    dt_year_ok
        jr      c, dt_arg_bad
        jr      dt_arg_ok
dt_arg_my:
        ld      a, (dt_num1)
        or      a
        jr      z, dt_arg_bad
        cp      13
        jr      nc, dt_arg_bad
        ld      hl, (dt_num2)
        call    dt_year_ok
        jr      c, dt_arg_bad
        ENDIF
dt_arg_ok:
        or      a
        ret
dt_arg_bad:
        scf
        ret
        IF      DT_MODE = 2
; dt_year_ok: carry set unless 1900 <= HL <= 2199.
dt_year_ok:
        ld      de, 1900
        or      a
        sbc     hl, de
        jr      c, dt_yo_bad
        ld      de, 300
        or      a
        sbc     hl, de
        jr      nc, dt_yo_bad
        or      a
        ret
dt_yo_bad:
        scf
        ret
        ENDIF

; dt_parse_num: HL = token -> HL = value (0..9999),
; carry set when not a plain decimal number.
dt_parse_num:
        ld      de, 0
        ld      b, 0                    ; digit count
dt_pn_lp:
        ld      a, (hl)
        or      a
        jr      z, dt_pn_end
        cp      '0'
        jr      c, dt_pn_bad
        cp      '9' + 1
        jr      nc, dt_pn_bad
        sub     '0'
        push    hl
        push    af
        ex      de, hl
        add     hl, hl
        ld      d, h
        ld      e, l
        add     hl, hl
        add     hl, hl
        add     hl, de                  ; hl = value*10
        pop     af
        ld      e, a
        ld      d, 0
        add     hl, de
        ex      de, hl
        pop     hl
        inc     hl
        inc     b
        ld      a, b
        cp      5
        jr      nc, dt_pn_bad           ; over 4 digits
        jr      dt_pn_lp
dt_pn_end:
        ld      a, b
        or      a
        jr      z, dt_pn_bad
        ex      de, hl
        or      a
        ret
dt_pn_bad:
        scf
        ret

        include "src/arglib.inc"
        include "src/veropt.inc"

msg_verb_short: db      "-v", 0
msg_verb_long:  db      "--verbose", 0
        IF      DT_MODE = 0
msg_banner:     db      "DATE - DATE AND TIME", 13, 10, 0
msg_usage:      db      "USAGE: DATE [-v]", 13, 10, 0
msg_cent:       db      "20", 0
dt_wdnames:
        db      "SUN", 0, "MON", 0, "TUE", 0, "WED", 0
        db      "THU", 0, "FRI", 0, "SAT", 0
        ENDIF
        IF      DT_MODE = 1
msg_banner:     db      "TIME - TIME OF DAY", 13, 10, 0
msg_usage:      db      "USAGE: TIME [-v]", 13, 10, 0
        ENDIF
        IF      DT_MODE = 2
msg_banner:     db      "CAL - CALENDAR", 13, 10, 0
msg_usage:      db      "USAGE: CAL [-v] [MM [YYYY]|YYYY]"
                db      13, 10, 0
msg_wdhead:     db      " SU MO TU WE TH FR SA", 0
msg_3sp:        db      "   ", 0
        ENDIF
msg_nortc:      db      "NO RTC", 13, 10, 0

dt_buf:         ds      6
dt_verb:        db      0
dt_nnum:        db      0
dt_idx:         db      0
dt_cnt:         db      0
dt_num1:        dw      0
dt_num2:        dw      0
dt_year:        dw      0
dt_month:       db      0
        IF      DT_MODE = 2
dt_today:       db      0
dt_day:         db      0
dt_ndays:       db      0
dt_wd:          db      0
        ENDIF
dt_q:           db      0
dt_m:           db      0
dt_wy:          dw      0
dt_j:           dw      0
dt_k:           dw      0
dt_sum:         dw      0
