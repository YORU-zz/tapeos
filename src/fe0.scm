; fe0.scm -- minimal Scheme front end (roadmap 158),
; resident chunk for SCI /s.  (prompt) + (dispatch
; line) -> 0 continue / 1 quit.  Services: print,
; vec-op, vecres, text, load.
; /g run main, /x extra, /a FEA, /b FEB, /n count,
; /q quit.  Forms must fit the 512-byte chunk buffer
; (comments before a form count toward it).
(define count 0)
(define (extra) 0)
(define nl (list->string (list 10)))
(define (prompt) "SCM> ")
(define (sig! idx val)
  (begin (poke (+ -6516 (* idx 2)) (remainder val 256))
         (poke (+ -6515 (* idx 2)) (quotient val 256)) val))
(define (show label val idx)
  (begin (print label) (print (number->string val))
         (print nl) (sig! idx val) 0))
(define (dispatch line)
  (begin (set! count (+ count 1))
    (if (string=? line "/q") 1
      (if (string=? line "/g")
          (begin (vec-op 6 0) (show "RUN=" (vecres 0) 2))
        (if (string=? line "/x") (show "EXTRA=" (extra) 0)
          (if (string=? line "/a") (begin (load "FEA.SCM") 0)
            (if (string=? line "/b") (begin (load "FEB.SCM") 0)
              (if (string=? line "/n") (show "COUNT=" count 1)
                (begin (print "?") (print nl) 0)))))))))
