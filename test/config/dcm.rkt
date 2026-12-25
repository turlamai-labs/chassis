;; Diagnostic configuration of the host tests, the input of casting.
;;
;;   racket <casting>/casting-cli.rkt generate path=test/config/dcm.rkt out=<dir> modules=Dcm
;;   cp <dir>/Dcm_Cfg.[ch] test/config
;;
;; Dcm_Cfg.h and Dcm_Cfg.c in this directory are the result; regenerate
;; them after changing this file or the Dcm schema of casting.
(ecu chassis-test
  (module Dcm
    ;; Declares the callbacks the tables below refer to.
    (header "Dcm_Cbk_Stub.h")
    (DcmDevErrorDetect #t)
    (DcmMainFunctionPeriodMs 10)
    (DcmS3ServerMs 5000)
    (DcmSecurityAttemptsMax 3)
    (DcmTxBufferSize 32)
    (rx-pdu diag-request-physical)
    (rx-pdu diag-request-functional)
    (tx-pdu diag-response)
    (protocol-row physical (rx-pdu diag-request-physical) (tx-pdu diag-response) (rx-buffer-size 32))
    (protocol-row functional (rx-pdu diag-request-functional) (tx-pdu diag-response) (functional #t) (rx-buffer-size 8))
    (session default (id #x01))
    (session programming (id #x02))
    (session extended (id #x03))
    (security level-1 (level #x01) (get-seed Dcm_Cbk_Stub_GetSeed) (compare-key Dcm_Cbk_Stub_CompareKey))
    (did version-info (number #xF190) (read Dcm_Cbk_Stub_ReadDid))
    (did secret (number #x0203) (sessions (extended)) (security (level-1)) (read Dcm_Cbk_Stub_ReadDid))
    (service session-control (sid #x10) (min-length 2) (suppression #t) (handler Dcm_DspSessionControl))
    (service ecu-reset (sid #x11) (min-length 2) (handler Dcm_DspEcuReset))
    (service clear-dtc (sid #x14) (min-length 4) (handler Dcm_DspClearDiagnosticInformation))
    (service read-data-by-id (sid #x22) (min-length 3) (handler Dcm_DspReadDataByIdentifier))
    (service security-access (sid #x27) (sessions (default extended)) (min-length 2) (handler Dcm_DspSecurityAccess))
    (service tester-present (sid #x3E) (min-length 2) (suppression #t) (handler Dcm_DspTesterPresent))))
