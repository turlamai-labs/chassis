#lang racket/base
(require racket/file racket/format racket/string)

;; Checks the constant tables of the host crypto engine (ports/host/Crypto_Sw.c)
;; against values computed here from their definitions, so the tables are never
;; trusted because they were typed in:
;;   - AES S-box: multiplicative inverse in GF(2^8) followed by the affine map
;;     of FIPS-197 (0x63 at index 0), and its inverse table.
;;   - SHA-256 round constants: the first 32 bits of the fractional parts of the
;;     cube roots of the first 64 primes (FIPS 180-4).
;; Usage: racket tools/crypto-tables.rkt [path/to/Crypto_Sw.c]

(define target
  (if (> (vector-length (current-command-line-arguments)) 0)
      (vector-ref (current-command-line-arguments) 0)
      "ports/host/Crypto_Sw.c"))

;; GF(2^8) multiply with the AES polynomial 0x11b.
(define (gmul a b)
  (let loop ([a a] [b b] [p 0])
    (if (zero? b) p
        (loop (bitwise-and (bitwise-xor (arithmetic-shift a 1) (if (bitwise-bit-set? a 7) #x1b 0)) #xff)
              (arithmetic-shift b -1)
              (bitwise-xor p (if (odd? b) a 0))))))

(define (inv x) (if (zero? x) 0 (for/or ([i (in-range 1 256)] #:when (= (gmul x i) 1)) i)))

(define (bit b i) (if (bitwise-bit-set? b (bitwise-and i 7)) 1 0))

;; Bit i of the output is b_i ^ b_{i+4} ^ b_{i+5} ^ b_{i+6} ^ b_{i+7} ^ c_i, c = 0x63.
(define (affine b)
  (define r
    (for/fold ([r 0]) ([i (in-range 8)])
      (define v (bitwise-xor (bit b i) (bit b (+ i 4)) (bit b (+ i 5)) (bit b (+ i 6)) (bit b (+ i 7))))
      (bitwise-ior r (arithmetic-shift v i))))
  (bitwise-xor r #x63))

(define sbox (for/vector ([x (in-range 256)]) (affine (inv x))))
(define inv-sbox
  (let ([v (make-vector 256)])
    (for ([i (in-range 256)]) (vector-set! v (vector-ref sbox i) i))
    v))

(define (prime? n) (for/and ([d (in-range 2 (add1 (integer-sqrt n)))]) (not (zero? (remainder n d)))))
(define sha-k
  (for/list ([p (in-list (for/list ([n (in-range 2 312)] #:when (prime? n)) n))] [_ (in-range 64)])
    (define c (expt (exact->inexact p) 1/3))
    (define f (- c (floor c)))
    (inexact->exact (floor (* f 4294967296.0)))))

;; Reads the hex constants of the initializer of the array named name.
(define (array-constants source name)
  (define start (caar (regexp-match-positions (regexp-quote (string-append name "[")) source)))
  (unless start (error "array not found" name))
  (define open (caar (regexp-match-positions (regexp-quote "{") source start)))
  (define close (caar (regexp-match-positions (regexp-quote "}") source open)))
  (define body (substring source open close))
  (map (lambda (h) (string->number h 16))
       (regexp-match* #px"0x([0-9a-fA-F]+)" body #:match-select cadr)))

(define source (file->string target))
(define failures 0)

(define (compare name computed)
  (define found (array-constants source name))
  (unless (= (length found) (vector-length computed))
    (printf "~a: ~a constants, expected ~a\n" name (length found) (vector-length computed))
    (set! failures (add1 failures)))
  (for ([i (in-range (min (length found) (vector-length computed)))]
        #:unless (= (list-ref found i) (vector-ref computed i)))
    (printf "~a[~a]: file has ~a, computed ~a\n" name i
            (~r (list-ref found i) #:base 16 #:min-width 2 #:pad-string "0")
            (~r (vector-ref computed i) #:base 16 #:min-width 2 #:pad-string "0"))
    (set! failures (add1 failures))))

(compare "Crypto_Sw_Sbox" sbox)
(compare "Crypto_Sw_InvSbox" inv-sbox)
(compare "Crypto_Sw_K" (list->vector sha-k))

(if (zero? failures)
    (printf "crypto tables: all constants match their definitions\n")
    (printf "crypto tables: ~a mismatches\n" failures))
(exit (if (zero? failures) 0 1))
