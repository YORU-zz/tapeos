(define (bi) (gc) ((lambda (d)  (if (or (pair? d) (null? d)) ((lambda (e)  (if (pair? e) (nt (car e) 1) (er 'file?)))  (fl d (lambda (e) (string=? (car e)  (string-append tn o4))))) (er 'dir?)))  (dir-list)))
(define (bl9 k a) (if (if (= k 8099) (copy-file (nt a 1) (string-append tn o4)) (if (= k 5961) (copy-file (string-append tn o4) (nt a 1)) #f)) 'ok (er 'file?)))
(define (bl8 a) (if (not tn) (er 'no-tbl) (if (null? a) (er '?) ((lambda (k) (if (= k 7702) (bi) (if (< (length a) 2) (er '?) (bl9 k a)))) (hs (car a) 0 0)))))
(define (blob . a) (bl8 (mp a vs)))
