;; Diagnostic configuration of the host tests, the input of casting.
;;
;;   racket <casting>/casting-cli.rkt generate path=test/config/dcm.rkt out=<dir> modules=Dcm
;;   cp <dir>/Dcm_Cfg.[ch] test/config
;;
;; Dcm_Cfg.h and Dcm_Cfg.c in this directory are the result of casting
;; 0.14.0; regenerate them after changing this file or the Dcm schema.
(ecu chassis-test
  (module Dcm
    ;; Declares the callbacks the tables below refer to.
    (header "Dcm_Cbk_Stub.h")
    (DcmDevErrorDetect #t)
    (DcmMainFunctionPeriodMs 10)
    (DcmS3ServerMs 5000)
    (DcmSecurityAttemptsMax 3)
    (DcmTxBufferSize 32)
    ;; Every block of a download (0x36) carries a truncated AES-CMAC of the
    ;; SHA-256 of its address, counter and data, compared with Crypto slot 3.
    (DcmDownloadProtection cmac)
    (DcmDownloadMacLength 8)
    (DcmDownloadKeyId 3)
    (DcmAuthCaKeyId 1)
    (DcmAuthTesterKeyId 5)
    (DcmAuthLevel 1)
    (rx-pdu diag-request-physical)
    (rx-pdu diag-request-functional)
    (tx-pdu diag-response)
    (protocol-row physical (rx-pdu diag-request-physical) (tx-pdu diag-response) (rx-buffer-size 128))
    (protocol-row functional (rx-pdu diag-request-functional) (tx-pdu diag-response) (functional #t) (rx-buffer-size 8))
    (session default (id #x01))
    (session programming (id #x02))
    (session extended (id #x03))
    (security level-1 (level #x01) (get-seed Dcm_Cbk_Stub_GetSeed) (compare-key Dcm_Cbk_Stub_CompareKey))
    (did version-info (number #xF190) (read Dcm_Cbk_Stub_ReadDid))
    (did secret (number #x0203) (sessions (extended)) (security (level-1)) (read Dcm_Cbk_Stub_ReadDid) (write-security (level-1)) (write Dcm_Cbk_Stub_WriteSecret))
    (service session-control (sid #x10) (min-length 2) (suppression #t) (handler Dcm_DspSessionControl))
    (service ecu-reset (sid #x11) (min-length 2) (handler Dcm_DspEcuReset))
    (service clear-dtc (sid #x14) (min-length 4) (handler Dcm_DspClearDiagnosticInformation))
    (service read-data-by-id (sid #x22) (min-length 3) (handler Dcm_DspReadDataByIdentifier))
    (service security-access (sid #x27) (sessions (default extended programming)) (min-length 2) (handler Dcm_DspSecurityAccess))
    (service authentication (sid #x29) (sessions (default extended programming)) (min-length 2) (suppression #t) (handler Dcm_DspAuthentication))
    (service tester-present (sid #x3E) (min-length 2) (suppression #t) (handler Dcm_DspTesterPresent))
    (service write-data-by-id (sid #x2E) (min-length 4) (handler Dcm_DspWriteDataByIdentifier))
    (service communication-control (sid #x28) (min-length 3) (suppression #t) (handler Dcm_DspCommunicationControl))
    (service read-dtc-information (sid #x19) (min-length 3) (handler Dcm_DspReadDtcInformation))
    (service routine-control (sid #x31) (sessions (default extended programming)) (min-length 4) (handler Dcm_DspRoutineControl))
    (service io-control-by-id (sid #x2F) (min-length 4) (handler Dcm_DspInputOutputControlByIdentifier))
    (service request-download (sid #x34) (sessions (programming)) (security (level-1)) (min-length 4) (handler Dcm_DspRequestDownload))
    (service transfer-data (sid #x36) (sessions (programming)) (security (level-1)) (min-length 2) (handler Dcm_DspTransferData))
    (service request-transfer-exit (sid #x37) (sessions (programming)) (security (level-1)) (min-length 2) (handler Dcm_DspRequestTransferExit))))
