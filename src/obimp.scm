(define (im7 n c r) (if (> (+ (sl c) (length c) (s3 r)) 384) (er 'big) (begin (set! tn n) (set! cs c) (set! rs r) (if (sv n c r) 'ok #f))))
(define (im9 n ls) (if (or (not ls) (null? ls)) (er 'file?) (im7 n (mp (sh-split (car ls) 44) cp) (mp (cdr ls) (lambda (ln) (sh-join (sh-split ln 44)))))))
(define (im8 n) (if (not (ok n)) (er 'name?)  (if (fl8) (im9 n (rf (string-append n o2))) #f)))
(define import im8)
