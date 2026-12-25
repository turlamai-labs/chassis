#!/usr/bin/env racket
#lang racket/base
;; tools/joint-build.rkt
;;
;; Proves that the two repositories agree on the generated configuration:
;; the main branch of casting regenerates the host test configuration from
;; test/config/chassis-test.rkt, every file must equal the file kept in
;; test/config, and the host tests must pass against the regenerated files.
;;
;; Usage: racket tools/joint-build.rkt casting=<casting checkout>
;;   casting  directory of a casting checkout; run from any directory
;; The regenerated files, the build tree and the test results are written
;; to a temporary directory that is removed afterwards. The exit code is
;; non-zero when casting, the comparison, the compiler or a test fails.
;; A file of test/config that casting does not generate (Fbl_Cfg.h) is used
;; unchanged; the generated configuration is listed in the output.

(require racket/file
         racket/format
         racket/list
         racket/path
         racket/string
         racket/port
         racket/system
         file/glob)

;; ------------------------------------------------------------ arguments

;; Returns the value of `name=value` on the command line or #f.
(define (argument name)
  (define prefix (~a name "="))
  (define hit (findf (lambda (a) (string-prefix? a prefix))
                     (vector->list (current-command-line-arguments))))
  (if hit (substring hit (string-length prefix)) #f))

(define casting-dir (argument 'casting))
(unless casting-dir
  (eprintf "usage: racket tools/joint-build.rkt casting=<casting checkout>\n")
  (exit 2))
(define root (simplify-path (build-path (path-only (find-system-path 'run-file)) "..")))
(define config-path (build-path root "test" "config" "chassis-test.rkt"))
(define sample-dir (build-path root "test" "config"))
;; The running interpreter runs casting, so the script does not depend on PATH.
(define racket-exe (or (find-executable-path "racket") (find-system-path 'exec-file)))
(define cmake-exe (or (find-executable-path "cmake")
                      (error "cmake not found on PATH")))
(define ctest-exe (or (find-executable-path "ctest")
                      (error "ctest not found on PATH")))

;; ------------------------------------------------------------ steps

;; Runs a command, shows its output and returns #t on a zero exit code.
(define (run label cmd)
  (printf "~a: ~a\n" label (string-join (map ~a (vector->list cmd)) " "))
  (apply system* (vector->list cmd)))

;; Runs a command without showing its output; returns #t on a zero exit
;; code. On failure the step is named and its output is shown, because
;; that is the only place the reason can come from.
(define (run-quiet label cmd)
  (define port (open-output-string))
  (define ok
    (parameterize ([current-output-port port]
                   [current-error-port port])
      (apply system* (vector->list cmd))))
  (unless ok
    (eprintf "~a failed:\n~a" label (get-output-string port)))
  ok)

;; The text of a file with the line ends of the platform removed, so that a
;; checkout with other line endings compares equal.
(define (normalized-text path)
  (string-replace (file->string path) "\r\n" "\n"))

;; Names of the files of `generated` that differ from the files of the
;; sample configuration, in alphabetical order.
(define (differing-files generated)
  (sort (for/list ([f (in-list (directory-list generated))]
                  #:unless (directory-exists? (build-path generated f))
                  #:unless (and (file-exists? (build-path sample-dir f))
                                (string=? (normalized-text (build-path sample-dir f))
                                          (normalized-text (build-path generated f)))))
         (path->string f))
        string<?))

(define work (make-temporary-file "chassis-joint-~a"))
(delete-file work)
(make-directory work)
(define generated (build-path work "config"))
(define build (build-path work "build"))

(define ok
  (and (run-quiet "casting check" (vector racket-exe (build-path casting-dir "casting-cli.rkt")
                                             "check" (~a "path=" config-path)))
       (run-quiet "casting generate" (vector racket-exe (build-path casting-dir "casting-cli.rkt")
                                                "generate" (~a "path=" config-path) (~a "out=" generated)))
       (printf "generated files: ~a\n"
               (string-join (map (compose path->string file-name-from-path)
                                 (sort (directory-list generated)
                                       (lambda (a b) (string<? (path->string a) (path->string b)))))
                            ", "))
       ;; The sample configuration stands in for the files casting does not
       ;; generate yet (the bootloader); the build needs them too.
       (let* ([kept (for/list ([f (in-list (directory-list sample-dir))]
                              #:unless (directory-exists? (build-path sample-dir f))
                              #:when (regexp-match? #px"\\.(c|h)$" (path->string f))
                              #:unless (file-exists? (build-path generated f)))
                       (copy-file (build-path sample-dir f) (build-path generated f))
                       (path->string f))])
         (unless (null? kept)
           (printf "kept from test/config (not generated by casting): ~a\n"
                   (string-join (sort kept string<?) ", ")))
         #t)
       (let ([differences (differing-files generated)])
         (if (null? differences)
             (printf "generated files equal the files in test/config\n")
             (begin
               (eprintf "generated files differ from test/config: ~a\n"
                        (string-join differences ", "))
               (eprintf "regenerate them with casting and commit the result\n")))
         (null? differences))
       (run-quiet "cmake configure" (vector cmake-exe "-S" (path->string root) "-B" (path->string build)
                                                 (~a "-DCHASSIS_CONFIG_DIR=" generated)
                                                 "-DCMAKE_BUILD_TYPE=Debug"))
       (run "build" (vector cmake-exe "--build" (path->string build) "--config" "Debug"))
       (run "test" (vector ctest-exe "--test-dir" (path->string build) "-C" "Debug" "--output-on-failure"))))

(delete-directory/files work #:must-exist? #f)
(exit (if ok 0 1))
