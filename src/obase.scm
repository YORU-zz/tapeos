; OBASE.SCM - OUROBase tiny database (roadmap 84)
; Run: r tscm / g 4000 OBASE.SCM
; One table = NAME.OB text: header line, then one
; record per line, space-separated fields.  NAME is
; a file-spec path (final component 1..12 chars, no
; dot).  In-memory cap 384 bytes header+rows (string
; arena 928B is the wall; measured 2026-12-17).
; Mutations flush on .close/.quit/.open/.create.
; Dot commands and S-expressions both work.  B31:
; .syntax dot|sexp|sql|dbase, MEMO/BLOB side files
; NAME.MEM/NAME.BLB (.OB unchanged), .import,
; TSCM: no cond/named let; forms must fit the
; 384-byte script chunk (autoload_big), names short.
(gc-mode #t) (define tn #f) (define cs (list)) (define rs (list))
  (define (er m) (display "ERR ") (display m) (newline) #f)
(define o1 ".OB") (define o2 ".CSV")
(define o3 ".MEM") (define o4 ".BLB")
; number? avoided (ERR 7 after load, arena?).
; Rows are whole line strings, split on demand.
(define (vs v) (if (string? v) v (if (symbol? v) (symbol->string v)
  (number->string v))))
; char-list serialize: cons churn GCs, strings not.
; string->list broken on TSCM (2026-12-13).
(define (scl s i) (if (= i (string-length s)) (list)
  (cons (string-ref s i) (scl s (+ i 1))))) (define (cv s)
  (list->string (mp (scl s 0)
  (lambda (ch) (if (= ch 32) 44 ch)))))
  (define (wr sd xs f) (if (null? xs) #t (begin
  (stream-writeline sd (f (car xs))) (wr sd (cdr xs) f))))
  (define (rd sd ac) ((lambda (ln) (if ln
  (rd sd (ap ac (cp ln))) ac))
  (stream-readline sd)))
  (define (nt xs i) (if (= i 0) (car xs) (nt (cdr xs) (- i 1))))
  (define (rp xs i v) (if (= i 0) (cons v (cdr xs))
  (cons (car xs) (rp (cdr xs) (- i 1) v)))) (define (ap xs x)
  (if (null? xs) (list x) (cons (car xs) (ap (cdr xs) x))))
  (define (mp xs f)
  (if (null? xs) (list) (cons (f (car xs)) (mp (cdr xs) f))))
  (define (fl xs f) (if (null? xs) (list)
  (if (f (car xs)) (cons (car xs) (fl (cdr xs) f)) (fl (cdr xs) f))))
  (define (c2 c n i) (if (null? c) #f
  (if (equal? n (car c)) i (c2 (cdr c) n (+ i 1)))))
  (define (ci n) (c2 cs n 0)) (define (ok2 n i c d)
  (if (= i (string-length n)) (and (>= c 1) (<= c 12) (not d))
  ((lambda (ch) (if (= ch 47) (and (or (>= c 1) (= i 0) (= (string-ref n (- i 1)) 58)) (<= c 16)
  (ok2 n (+ i 1) 0 #f)) (if (= ch 92) #f
  (ok2 n (+ i 1) (+ c 1) (or d (= ch 46))))))
  (string-ref n i)))) (define (ok n)
  (and (string? n) (>= (string-length n) 1)
  (<= (string-length n) 59) (ok2 n 0 0 #f))) (define (v1 v)
  (and (string? v) (> (string-length v) 0)
  (not (sh-find v 44)) (not (sh-find v 32)))) (define (vc xs)
  (if (null? xs) #t (and (v1 (car xs)) (vc (cdr xs))))) (define (sl xs)
  (if (null? xs) 0 (+ (string-length (car xs)) (sl (cdr xs)))))
  (define (s3 r) (+ (sl r) (length r))) (define (cm r n)
  (if (> (+ (sl cs) (length cs) (s3 r)) 384) (er 'big)
  (begin (set! rs r) n))) (define (sv n c r)
  (gw (string-append n o1) (lambda (sd)
   (stream-writeline sd (sh-join c))
   (wr sd r (lambda (x) x)))))
  (define (fl8) (if tn (sv tn cs rs) #t))
; cp: copy out of read buffer (views truncate)
(define (cp s) (list->string (scl s 0))) (define (ld n) ((lambda (ls)
  (if ls (if (null? ls) (er 'file?)
   (cons (mp (sh-split (car ls) 32) cp) (cdr ls)))
   (er 'no-tbl))) (rf (string-append n o1)))) (define (cr8 n c) (if (not (ok n)) (er 'name?)
  (if (or (null? c) (not (vc c))) (er 'cols?)
  (if (file-exists? (string-append n o1)) (er 'exists)
  (if (and (fl8) (sv n c (list))) (begin (set! tn n) (set! cs c)
  (set! rs (list)) 'ok) #f))))) (define (op8 n)
  (if (not (ok n)) (er 'name?) (if (fl8) ((lambda (d)
  (if d (begin (set! tn n) (set! cs (car d)) (set! rs (cdr d)) 'ok) #f))
  (ld n)) #f))) (define (cl8) (if tn (if (fl8)
  (begin (set! tn #f) (set! cs (list)) (set! rs (list)) 'ok) #f)
  (er 'no-tbl))) (define (in8 v) (if (not tn) (er 'no-tbl)
  (if (and (= (length v) (length cs)) (vc v)) (cm (ap rs (sh-join v)) 1)
  (er 'vals?)))) (define (pr r) (display (sh-join cs)) (newline)
  (mp r (lambda (x) (display x) (newline)))
  (display (length r)) (display " rows") (newline) #f) (define (mt r c v) (string=? (nt (sh-split r 32) (ci c)) v))
  (define (se8 a) (if (not tn) (er 'no-tbl)
  (if (null? a) (pr rs) (if (and (= (length a) 2) (ci (car a)))
  (pr (fl rs (lambda (r) (mt r (car a) (nt a 1)))))
  (er 'usage))))) (define (up8 c v w x) (if (not tn) (er 'no-tbl)
  (if (and (ci c) (ci w) (v1 v))
  (cm (mp rs (lambda (r) (if (mt r w x)
  (sh-join (rp (sh-split r 32) (ci c) v)) r)))
  (length (fl rs (lambda (r) (mt r w x))))) (er 'args?))))
  (define (de8 c v) (if (not tn) (er 'no-tbl)
  (if (ci c) ((lambda (r)
  (cm r (- (length rs) (length r))))
  (fl rs (lambda (r) (not (mt r c v)))))
  (er 'col?))))
  (define (tb2 e) ((lambda (x) (and
   (> (string-length x) 3) (string=? (substring x
    (- (string-length x) 3) (string-length x)) o1)))
   (car e)))
  (define (tb8) (gc) ((lambda (d)
  (if (or (pair? d) (null? d)) ((lambda (r)
   (if (null? r) (begin (display "(none)")
    (newline)) (mp r (lambda (e)
     (display (substring (car e) 0
      (- (string-length (car e)) 3))) (newline)))) #f)
   (fl d tb2)) (er 'dir?))) (dir-list)))
  (define (ex9 n d) (if (gw (string-append n o2)
   (lambda (sd) (stream-writeline sd (cv (sh-join (car d))))
    (wr sd (cdr d) cv)))
  (begin (display (string-append n o2)) (newline) 'ok)
  #f))
  (define (ex8 n) (if (not (ok n)) (er 'name?)
  ((lambda (d) (if d (ex9 n d) #f))
  (if (and tn (string=? n tn)) (cons cs rs) (ld n))))) (define (hp) (display '(create open insert select update delete tables export import memo blob browse syntax close quit)) (newline) #f)
  (define (create n . c) (cr8 (vs n) (mp c vs))) (define open op8)
  (define close cl8) (define (insert . v) (in8 (mp v vs)))
  (define (select . a) (se8 (mp a vs)))
  (define (update c v w x) (up8 (vs c) (vs v) (vs w) (vs x)))
  (define (delete c v) (de8 (vs c) (vs v))) (define tables tb8)
  (define export ex8) (define help hp) (define (quit) (fl8) 'quit)

 ; B31: sy 0 dot(+sexp) 1 sexp 2 sql 3 dbase.
; Keywords dispatch by hash (hs): string literals
; would exhaust the 768B string arena.
(define sy 0)
(define (hs s i h) (if (= i (string-length s)) h
 (hs s (+ i 1) (remainder (+ (* h 33)
  ((lambda (c) (if (and (>= c 97) (<= c 122))
    (- c 32) c)) (string-ref s i))) 8191))))
(define (syntax . a) ((lambda (m)
 (if m (begin (set! sy m) (display 'syntax)
  (display (car a)) (newline) #f) (er '?)))
 (if (null? a) #f (c2 '(3024 5653 3035 6750)
  (hs (vs (car a)) 0 0) 0))))
; gd: guard thunk -> (value) or #f
(define (gd f) (guard (lambda () (list (f)))))
(define (gw n f) (if (gd (lambda ()
  ((lambda (sd) (f sd) (stream-close sd) #t)
   (stream-open n "w")))) #t (er 'file?)))
; rf: file lines or #f
(define (rf n) (if (file-exists? n)
 ((lambda (g) (if g (car g) #f)) (gd (lambda ()
  ((lambda (sd) ((lambda (ls)
    (stream-close sd) ls) (rd sd (list))))
   (stream-open n "r"))))) #f))




















; sq9: open FROM/INTO table, return rest or #f

; sq7: verb symbol for hash h, token t


; B31 feature code is load-on-demand (OB*.SCM,
; one define per line, stream-read + eval: TSCM
; load would need the whole file in the string
; arena).  Resident cons was
; 3667/3668 with everything in, leaving no room
; to run.  First use loads the real definitions
; (they then stay; a session using every feature
; can still exhaust the arena, ERR 5).
(define (ld8 fs y a) (if (null? (fl fs
  (lambda (f) (not (gd (lambda ()
   ((lambda (sd) ((lambda (ls) (stream-close sd)
     (mp ls (lambda (ln) (gc)
      (eval (read-from-string ln)))))
    (rd sd (list)))) (stream-open f "r"))))))))
 (ev y a) (er 'file?)))
(define (memo . a) (ld8 '("OBMEMO.SCM") 'memo a))
(define (blob . a) (ld8 '("OBBLOB.SCM") 'blob a))
(define (import n) (ld8 '("OBIMP.SCM") 'import (list n)))
(define (browse . a) (ld8 '("OBBROW.SCM") 'browse a))
(define (sq8 ts) (ld8 '("OBSQL.SCM") 'sq8 (list ts)))
; tokens: , ; ( ) = ' " become spaces
(define (tz ln) (fl (sh-split
 (list->string (mp (scl ln 0) (lambda (c)
  (if (c2 '(44 59 40 41 61 39 34) c 0) 32 c)))) 32)
 (lambda (t) (> (string-length t) 0))))
; dot command = same-named procedure, string args
(define (ev y a) ((lambda (r)
 (if r (car r) (er '?))) (gd (lambda ()
  (apply (eval y) a)))))
(define (dc ts) (if (> (string-length (car ts)) 1)
 (ev (string->symbol (substring (car ts) 1
  (string-length (car ts)))) (cdr ts)) (er '?)))
; DECL 6507 SYNTAX 1392 .SYNTAX 6986
(define (rl9 ln ts) (if (and (c2 '(6986 1392 6507) (hs (car ts) 0 0) 0) (<= (length ts) 3))
 (syntax (nt ts (- (length ts) 1)))
 (if (or (= sy 2) (= sy 3)) (sq8 ts)
  (if (= (string-ref ln 0) 40)
   (eval (read-from-string ln))
   (if (and (= sy 0) (= (string-ref ln 0) 46))
    (dc (sh-split ln 32)) (er '?))))))
(define (rl ln) (if (not (string? ln))
 (begin (fl8) 'quit) ((lambda (v)
  (if (and v (not (eq? v 'quit)))
   (begin (display v) (newline))) v)
  (if (string=? ln "") #f (rl9 ln (tz ln))))))
(define (lp) (gc) (display "obase> ")
 ((lambda (r) (if (and r (eq? (car r) 'quit))
   (display "BYE") (begin (if r #f (begin
    (display "ERR ") (display
     (number->string (last-error))) (newline)))
    (lp)))) (guard (lambda ()
   (list (rl (read-line)))))))
(display "OBASE .help\n") (lp) (newline)
