; OBASE.SCM - OUROBase tiny database (roadmap 84)
; Run:  r tscm / g 4000 OBASE.SCM
; One table = one file NAME.OB, line-oriented text:
; first line is the column names, then one record per
; line, fields separated by spaces (LF line ends).
; Values are numbers or short strings without spaces
; or commas.  NAME is a file-specification path
; (B14: descriptor/directories on the current
; drive) whose final component is 1..12 chars
; without a dot, so NAME.OB / NAME.CSV fit the
; 16-char component cap.  Table I/O is line-streamed
; (stream-open/readline/writeline), so the old 384-byte
; file-read/file-write cap no longer applies; the
; in-memory cap is 384 bytes of header+rows: the
; string arena (928 bytes, ~457 free after this
; script loads) is the real wall, and the cap keeps
; flush/export inside it (measured 2026-12-17:
; 375 bytes flush+export fine; a 448-byte cap
; exhausts the arena on flush after export and
; loses data).  ERR big past the cap.  The C
; version COBASE lifts this.  Mutations flush to
; file on .close/.quit/.open/.create.
; Dot commands and S-expressions
; both work at the obase> prompt (DECL SYNTAX
; switching and BLOB/MEMO side files are future work,
; reserved only).  TSCM subset: no cond, no named
; let.  Internal names are two letters, forms small,
; defines few: the cons arena is tiny (SHBODY rule).
(gc-mode #t) (define tn #f) (define cs (list)) (define rs (list))
  (define (er m) (display "ERR ") (display m) (newline) #f)
; number? is avoided: calling it after this script
; loads raises ERR 7 on TSCM (arena pressure?);
; string?/symbol?/number->string all work.
; Rows are kept as whole line strings; fields are
; split on demand.  Mutations commit in memory and
; flush to file on .close/.quit/.open/.create (the
; string arena does not reclaim churn, so writing
; the whole file per mutation exhausts it quickly).
(define (vs v) (if (string? v) v (if (symbol? v) (symbol->string v)
  (number->string v)))) (define (jn xs s) (if (null? xs) ""
  (if (null? (cdr xs)) (car xs) (string-append (car xs)
  (string-append s (jn (cdr xs) s))))))
; serialize via char lists: one string allocation,
; cons churn is GC-able, string/atom churn is not.
; string->list is avoided: on TSCM it returns only
; the first char code (rest 0), measured 2026-12-13.
(define (scl s i) (if (= i (string-length s)) (list)
  (cons (string-ref s i) (scl s (+ i 1))))) (define (al xs ys)
  (if (null? xs) ys (cons (car xs) (al (cdr xs) ys)))) (define (rv xs ac) (if (null? xs) ac
  (rv (cdr xs) (cons (car xs) ac)))) (define (cv s)
  (list->string (mp (scl s 0)
  (lambda (ch) (if (= ch 32) 44 ch)))))
  (define (wr sd xs f) (if (null? xs) #t (begin
  (stream-writeline sd (f (car xs))) (wr sd (cdr xs) f))))
  (define (rd sd ac) ((lambda (ln) (if ln
  (rd sd (cons (cp ln) ac)) (rv ac (list))))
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
  (if (string=? n (car c)) i (c2 (cdr c) n (+ i 1)))))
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
  (define (s3 r) (if (null? r) 0
  (+ (string-length (car r)) 1 (s3 (cdr r))))) (define (cm r n)
  (if (> (+ (sl cs) (length cs) (s3 r)) 384) (er "big")
  (begin (set! rs r) n))) (define (sv n c r) ((lambda (g) (if g (car g)
  (er "file?"))) (guard (lambda () (list ((lambda (sd)
  (stream-writeline sd (sh-join c)) (wr sd r (lambda (x) x))
  (stream-close sd) #t)
  (stream-open (string-append n ".OB") "w")))))))
  (define (fl8) (if tn (sv tn cs rs) #t))
; copy strings out of the file-read buffer: split
; pieces left as views get truncated after GC
(define (cp s) (list->string (scl s 0))) (define (ld n)
  (if (file-exists? (string-append n ".OB")) ((lambda (g)
  (if (not g) (er "file?") ((lambda (ls)
  (if (null? ls) (er "file?") (cons (mp (sh-split (car ls) 32) cp)
  (cdr ls)))) (car g))))
  (guard (lambda () (list ((lambda (sd) ((lambda (ls)
  (stream-close sd) ls) (rd sd (list))))
  (stream-open (string-append n ".OB") "r"))))))
  (er "no tbl"))) (define (cr8 n c) (if (not (ok n)) (er "name?")
  (if (or (null? c) (not (vc c))) (er "cols?")
  (if (file-exists? (string-append n ".OB")) (er "exists")
  (if (and (fl8) (sv n c (list))) (begin (set! tn n) (set! cs c)
  (set! rs (list)) 'ok) #f))))) (define (op8 n)
  (if (not (ok n)) (er "name?") (if (fl8) ((lambda (d)
  (if d (begin (set! tn n) (set! cs (car d)) (set! rs (cdr d)) 'ok) #f))
  (ld n)) #f))) (define (cl8) (if tn (if (fl8)
  (begin (set! tn #f) (set! cs (list)) (set! rs (list)) 'ok) #f)
  (er "no tbl"))) (define (in8 v) (if (not tn) (er "no tbl")
  (if (and (= (length v) (length cs)) (vc v)) (cm (ap rs (sh-join v)) 1)
  (er "vals?")))) (define (pr r) (display (sh-join cs)) (newline)
  (mp r (lambda (x) (display x) (newline)))
  (display (length r)) (display " rows") (newline) #f) (define (se8 a)
  (if (not tn) (er "no tbl") (if (null? a) (pr rs)
  (if (and (= (length a) 2) (string? (car a))
  (string? (car (cdr a))) (ci (car a))) (pr (fl rs (lambda (r)
  (string=? (nt (sh-split r 32) (ci (car a))) (car (cdr a))))))
  (er "usage"))))) (define (up8 c v w x) (if (not tn) (er "no tbl")
  (if (and (string? c) (string? w) (ci c) (ci w) (v1 v) (string? x))
  (cm (mp rs (lambda (r) (if (string=? (nt (sh-split r 32) (ci w)) x)
  (sh-join (rp (sh-split r 32) (ci c) v)) r))) (length (fl rs (lambda (r)
  (string=? (nt (sh-split r 32) (ci w)) x))))) (er "args?"))))
  (define (de8 c v) (if (not tn) (er "no tbl")
  (if (and (string? c) (string? v) (ci c))
  ((lambda (r) (cm r (- (length rs) (length r)))) (fl rs (lambda (r)
  (not (string=? (nt (sh-split r 32) (ci c)) v))))) (er "col?"))))
  (define (tb8) ((lambda (d)
  (if (or (pair? d) (null? d)) (tb2 d 0) (er "dir?"))) (dir-list)))
  (define (tb2 xs n) (if (null? xs) (begin (if (= n 0)
  (begin (display "(none)") (newline))) #f) ((lambda (s)
  (if (and (sh-find s 46) (= (sh-find s 46) (- (string-length s) 3))
  (string=? (substring s (sh-find s 46) (string-length s)) ".OB"))
  (begin (display (substring s 0 (sh-find s 46)))
  (newline) (tb2 (cdr xs) (+ n 1))) (tb2 (cdr xs) n))) (car (car xs)))))
  (define (ex9 n d) ((lambda (g) (if g (begin
  (display (string-append n ".CSV")) (newline) 'ok)
  (er "file?"))) (guard (lambda () (list ((lambda (sd)
  (stream-writeline sd (jn (car d) ",")) (wr sd (cdr d) cv)
  (stream-close sd) #t)
  (stream-open (string-append n ".CSV") "w")))))))
  (define (ex8 n) (if (not (ok n)) (er "name?")
  ((lambda (d) (if d (ex9 n d) #f))
  (if (and tn (string=? n tn)) (cons cs rs) (ld n))))) (define (hp)
  (display ".create N c.. .open N .insert v..\n")
  (display ".select [c v] .update c v w x\n")
  (display ".delete c v .tables .export N\n")
  (display ".close .quit .help\n") #f)
  (define (create n . c) (cr8 (vs n) (mp c vs))) (define open op8)
  (define close cl8) (define (insert . v) (in8 (mp v vs)))
  (define (select . a) (se8 (mp a vs)))
  (define (update c v w x) (up8 (vs c) (vs v) (vs w) (vs x)))
  (define (delete c v) (de8 (vs c) (vs v))) (define tables tb8)
  (define export ex8) (define help hp) (define (quit) (fl8) 'quit)
; dot command = same-named procedure, string args:
; .insert APPLE 120  is  (insert "APPLE" "120")
(define (dc ts) (if (> (string-length (car ts)) 1) ((lambda (r)
  (if r (car r) (er "?"))) (guard (lambda ()
  (list (apply (eval (string->symbol (substring (car ts) 1 (string-length
  (car ts))))) (cdr ts)))))) (er "?"))) (define (rl ln)
  (if (not (string? ln)) (begin (fl8) 'quit) ((lambda (v)
  (if (and v (not (eq? v 'quit))) (begin (display v) (newline))) v)
  (if (string=? ln "") #f (if (= (string-ref ln 0) 40)
  (eval (read-from-string ln)) (if (= (string-ref ln 0) 46)
  (dc (sh-split ln 32)) (er "?"))))))) (define (lp) (gc) (display "obase> ")
  ((lambda (r) (if (and r (eq? (car r) 'quit)) (display "BYE") (begin
  (if r #f (begin (display "ERR ") (display (number->string (last-error)))
  (newline))) (lp)))) (guard (lambda () (list (rl (read-line)))))))
  (display "OBASE OUROBase .help\n") (lp) (newline)

