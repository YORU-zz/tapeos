; SHBODY.SCM - extended shell body (roadmap 88), loaded
; by TSCMSH.  Startup: AUTO.SCM, AUTO.SH, then argument
; script or command loop.  See docs/programs/tscmsh.md.
; Arenas are small: two-letter internal names (symbol
; names live in the string arena), globals for dispatch.
; Public name: dialog-handler.  TSCM subset: no named
; let, no cond; let with closure-call bindings is
; broken, so lambda form is used where needed.
(gc-mode #t)
(define av0 (command-line))
(define ev (list (cons "PS1" "sh> ")))
(define lc 0) (define eb "") (define oa #f)
(define il #f) (define sg (list)) (define ex #f)
(define dialog-handler #f)
(define cm "") (define ar (list)) (define rd #f)
(define re #f) (define ap #f) (define inf #f)
(define pi #f) (define po #f) (define dw #f)
(define ei #f) (define eo #f) (define ea #f)
(define (ou s) (if oa (set! oa (string-append oa s)) (display s)))
(define (ol s) (ou s) (ou "\n"))
(define (se s) (set! eb s) (es "ERRMSG" s))
(define (eg2 e k) (if (null? e) "" (if (string=? (car (car e)) k) (cdr (car e)) (eg2 (cdr e) k))))
(define (pk k) (or (string=? k "PATH") (string=? k "LIBPATH")))
(define (eg k) (if (pk k) (or (env-get k) "") (eg2 ev k)))
(define (es2 e k v) (if (null? e) (set! ev (cons (cons k v) ev)) (if (string=? (car (car e)) k) (set-cdr! (car e) v) (es2 (cdr e) k v))))
(define (es k v) (if (pk k) (env-set k v) (es2 ev k v)))
(define (ls2 xs ac) (gc) (if (null? xs) ac (ls2 (cdr xs) ((lambda (t) (if (or (null? t) (= (string-ref (car t) 0) 35)) ac (al ac (list t)))) (sh-split (car xs) 32)))))
(define (ls s) (ls2 (sh-split s 59) (list)))
(define (an2 xs i n) (if (null? xs) "" (if (= i n) (car xs) (an2 (cdr xs) (+ i 1) n))))
(define (xp s) (if (or (string=? s "") (not (= (string-ref s 0) 36))) s (if (string=? s "$?") (number->string lc) (if (and (= (string-length s) 2) (> (string-ref s 1) 47) (< (string-ref s 1) 58)) (if (= (string-ref s 1) 48) (eg "0") (an2 sg 1 (- (string-ref s 1) 48))) (eg (substring s 1 (string-length s)))))))
(define (xa ts) (if (null? ts) (list) (cons (xp (car ts)) (xa (cdr ts)))))
(define (rs2 xs kp) (if (null? xs) (dp kp) (if (string=? (car xs) ">") (begin (set! re (car (cdr xs))) (set! ap #f) (rs2 (cdr (cdr xs)) kp)) (if (string=? (car xs) ">>") (begin (set! re (car (cdr xs))) (set! ap #t) (rs2 (cdr (cdr xs)) kp)) (if (string=? (car xs) "<") (begin (set! inf (car (cdr xs))) (rs2 (cdr (cdr xs)) kp)) (rs2 (cdr xs) (al kp (list (car xs)))))))))
(define (rs ts) (set! re #f) (set! ap #f) (set! inf #f) (rs2 ts (list)))
; dp: ei/eo/ea = effective redirect (explicit wins
; over pipe ends pi/po); dw = external already wrote
; eo via exec-program.  il loads only for read/sh.
; dp is split into d1/d2: every SHBODY form
; must fit the 384-byte autoload chunk.
(define (d1 ts) (set! ei (or inf pi)) (set! eo (or re po)) (set! ea (if re ap #f)) (set! dw #f) (if (and ei (or (string=? (car ts) "read") (string=? (car ts) "sh"))) (set! il (if (file-exists? ei) (sh-split (file-read ei) 10) (list)))) (if eo (set! oa "")) (set! cm (car ts)) (set! ar (cdr ts)) (set! rd (or eo ei)))
(define (d2 sa si s1 s2 s3 s4) ((lambda (cd) (if (and eo (not dw)) (file-write eo (string-append (if (and ea (file-exists? eo)) (file-read eo) "") oa))) (set! oa sa) (set! il si) (set! ei s1) (set! eo s2) (set! ea s3) (set! dw s4) cd) (b1)))
(define (dp ts) (if (null? ts) 0 ((lambda (sa si s1 s2 s3 s4) (d1 ts) (d2 sa si s1 s2 s3 s4)) oa il ei eo ea dw)))
(define (sv kv) ((lambda (i) (es (substring kv 0 i) (substring kv (+ i 1) (string-length kv))) 0) (sh-find kv 61)))
(define (q s) (string=? cm s))
(define (b1) (if (sh-find cm 61) (sv cm) (if (q "echo") (begin (ol (sh-join ar)) 0) (b2))))
(define (b2) (if (q "set") (if (null? ar) 0 (if (sh-find (car ar) 61) (sv (car ar)) (begin (es (car ar) (sh-join (cdr ar))) 0))) (if (q "exit") (begin (set! ex #t) (if (null? ar) lc ((lambda (n) (if n n 0)) (string->number (car ar))))) (b3))))
(define (b3) (if (q "sh") (if (null? ar) 1 (rr (car ar) (cdr ar))) (if (q "calc") ((lambda (v) (ol (if (number? v) (number->string v) (if v "#t" "#f"))) (if (or (not v) (and (number? v) (= v 0))) 1 0)) (eval (read-from-string (sh-join ar)))) (b4))))
(define (b4) (if (q "read") ((lambda (ln) (if (null? ar) 0 (begin (es (car ar) ln) 0))) (if (and il (pair? il)) ((lambda (x) (set! il (cdr il)) x) (car il)) (if il "" (read-line)))) (b5)))
(define (b7) (if (q "dialog") (begin (if dialog-handler (dialog-handler (sh-join ar)) (begin (ol (string-append "[" (sh-join ar) "]")) (ou "key") (read-key) (newline))) 0) (if (q "err") (begin (ol eb) 0) (b10))))
(define (b10) (if (or (ms cm "i" "n") (q "z")) (b8 (exec-program "RESCTL" (sh-join (cons cm ar)) ei eo ea)) (b6)))
(define (b5) (if (q "cd") (if (chdir (if (null? ar) "/" (car ar))) 0 1) (if (q "pwd") ((lambda (r) (if (pair? r) (begin (set! dw #t) (car r)) (or r 1))) (exec-program "FSUTIL" "pwd" ei eo ea)) (b7))))
; b6: external; exec-program wires ei/eo/ea (8KB
; capture/feed), returns (code . status) with eo.
(define (b8 r) (if r (if (pair? r) (begin (set! dw #t) (if (= (cdr r) 1) (se "redirect overflow") (if (= (cdr r) 2) (se "redirect write fail"))) (car r)) r) (begin (se (string-append "NO EXEC " cm)) 127)))
(define (b9) (if (or (sh-find cm 47) (sh-find cm 58)) (exec-program cm (sh-join ar) ei eo ea) ((lambda (r) (if r r (exec-program "PATHRUN" (string-append "-x " cm " " (sh-join ar)) ei eo ea))) (exec-program cm (sh-join ar) ei eo ea))))
(define (b6) (if (and ei (not (file-exists? ei))) (begin (se (string-append "NO INPUT " ei)) 1) (b8 (b9))))
; pp: pipeline via .TSPIPE/.TSPIP2 temps alternating;
; code = last stage's.  Explicit redirect wins over
; pipe ends.  Nested sh pipelines clobber temps (v1).
(define (st ts pin pout) ((lambda (s1 s2) (set! pi pin) (set! po pout) ((lambda (cd) (set! pi s1) (set! po s2) cd) (rs (xa ts)))) pi po))
(define (st2 ts pin) ((lambda (nx) (if (file-exists? nx) (delete-file nx)) (st ts pin nx) (if (not (file-exists? nx)) (file-write nx "")) nx) (if (and pin (string=? pin ".TSPIPE")) ".TSPIP2" ".TSPIPE")))
(define (pp2 xs cu pin) (if (null? xs) (st cu pin #f) (if (string=? (car xs) "|") (pp2 (cdr xs) (list) (st2 cu pin)) (pp2 (cdr xs) (al cu (list (car xs))) pin))))
(define (pp ts) ((lambda (cd) (if (file-exists? ".TSPIPE") (delete-file ".TSPIPE")) (if (file-exists? ".TSPIP2") (delete-file ".TSPIP2")) cd) (pp2 ts (list) #f)))
(define (ms x a b) (or (and a (string=? x a)) (and b (string=? x b))))
(define (xs ss a b) (gc) (if (or (null? ss) ex) (cons lc ss) (if (ms (car (car ss)) a b) (cons lc ss) ((lambda (g) (if (string=? (car g) "if") (xi (cdr g) (cdr ss) a b) (if (string=? (car g) "while") (xw (cdr g) (cdr ss) a b) (begin (set! lc (xc g)) (xs (cdr ss) a b))))) (car ss)))))
(define (ks ss a b) (if (null? ss) ss (if (ms (car (car ss)) a b) ss (if (ms (car (car ss)) "if" "while") (ks (cdr (ks (cdr ss) "fi" "done")) a b) (ks (cdr ss) a b)))))
(define (xi ct ss a b) (set! lc (xc ct)) ((lambda (bd) (if (= lc 0) ((lambda (r) (xs (cdr (ks (cdr r) "fi" #f)) a b)) (xs bd "else" "fi")) ((lambda (r) (if (and (pair? r) (string=? (car (car r)) "else")) (xs (cdr (xs (cdr r) "fi" #f)) a b) (xs (cdr r) a b))) (ks bd "else" "fi")))) (if (and (pair? ss) (string=? (car (car ss)) "then")) (cdr ss) ss)))
(define (xw2 ct bd a b) (set! lc (xc ct)) (if (and (= lc 0) (not ex)) (begin (xs bd "done" #f) (xw2 ct bd a b)) (xs (cdr (ks bd "done" #f)) a b)))
(define (xw ct ss a b) (xw2 ct (if (and (pair? ss) (string=? (car (car ss)) "do")) (cdr ss) ss) a b))
(define (xc2 xs cu op cd) (if (null? xs) (if (null? cu) cd (ro cu op cd)) (if (ms (car xs) "&&" "||") (xc2 (cdr xs) (list) (car xs) (if (null? cu) cd (ro cu op cd))) (xc2 (cdr xs) (al cu (list (car xs))) op cd))))
(define (xc ts) (xc2 ts (list) #f lc))
(define (ro ts op pv) (if (and op (string=? op "&&") (not (= pv 0))) pv (if (and op (string=? op "||") (= pv 0)) pv ((lambda (r) (if r (car r) (begin (se (string-append "ERR " (number->string (last-error)))) 1))) (guard (lambda () (list (pp ts))))))))
(define (al a b) (if (null? a) b (cons (car a) (al (cdr a) b))))
(define ba (list)) (define bd 0)
(define (dg g) (if (ms (car g) "if" "while") 1 (if (ms (car g) "fi" "done") -1 0)))
(define (da ss d) (if (null? ss) d (da (cdr ss) (+ d (dg (car ss))))))
; rr: run a script via stream, one line at a time
; (no file-read 384B cap; lines over 255B arrive
; in 255B chunks).  Open failure is NO SH: 127.
; ba/bd are saved so a nested sh cannot clobber
; an outer if/while accumulation.
(define (rr4 sd) (gc) ((lambda (ln) (if ln ((lambda (g) (set! ba (al ba g)) (set! bd (da g bd)) (if (= bd 0) (begin (xs ba #f #f) (set! ba (list)))) (rr4 sd)) (ls ln)) (if (null? ba) 0 (xs ba #f #f)))) (stream-readline sd)))
(define (rr na a) ((lambda (sd) (if sd ((lambda (sa s0 s1 s2 s3) (set! sg a) (es "0" na) (set! ex #f) (set! ba (list)) (set! bd 0) (rr4 sd) (stream-close sd) ((lambda (cd) (set! sg sa) (es "0" s0) (set! ex s1) (set! ba s2) (set! bd s3) cd) lc)) sg (eg "0") ex ba bd) (begin (se (string-append "NO SH: " na)) 127))) (guard (lambda () (stream-open na)))))
(define (sm) (gc) (if (file-exists? "AUTO.SCM") (guard (lambda () (load "AUTO.SCM")))) (if (file-exists? "AUTO.SH") (rr "AUTO.SH" (list))) (if (pair? av0) (exit (rr (car av0) (cdr av0))) (sm2)))
(define (sm2) (gc) (display "TSCMSH") (newline) (sm3))
(define (sm3) (gc) (display (eg "PS1")) ((lambda (ln) (if (string=? ln "") (exit lc) (begin (xs (ls ln) #f #f) (if ex (exit lc) (sm3))))) (read-line)))
(sm)
