;; Event configuration of the host tests, the input of casting.
;;
;;   racket <casting>/casting-cli.rkt generate path=test/config/dem.rkt out=<dir> modules=Dem
;;   cp <dir>/Dem_Cfg.[ch] test/config
;;
;; Dem_Cfg.h and Dem_Cfg.c in this directory are the result of casting
;; 0.8.0; regenerate them after changing this file or the Dem schema.
(ecu chassis-test
  (module Dem
    (DemDevErrorDetect #t)
    (event under-voltage (dtc #x123456))
    (event sensor-open (dtc #x123457))
    (event sensor-short (dtc #x000001))))
