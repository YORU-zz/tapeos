(define (br8 a) ((lambda (n) (if (not n)  (er 'no-tbl) (if (or (not (ok n))  (> (string-length n) 6) (sh-find n 47)  (sh-find n 58)) (er 'name?) (br9 n))))  (if (null? a) tn (vs (car a)))))
(define (br9 n) (if (and (fl8) ((lambda (d)  (if d (ex9 (uc n 97 122) d) #f))  (if (and tn (string=? n tn)) (cons cs rs)  (ld n)))) (if (exec-program "CALC"  (string-append (uc n 97 122) o2)) 'ok  (er 'file?)) #f))
(define browse br8)
(define (uc s a b) (list->string (mp (scl s 0)  (lambda (c) (if (and (>= c a) (<= c b))  ((if (= a 97) - +) c 32) c)))))
