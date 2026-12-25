;; Configuration of the host tests, the input of casting.
;;
;;   racket <casting>/casting-cli.rkt generate path=test/config/chassis-test.rkt out=test/config
;;
;; Every <Module>_Cfg.h and <Module>_Cfg.c in this directory is the output
;; of casting for this file (Fbl_Cfg.h is hand-written, casting does not
;; configure the bootloader yet). Regenerate them after changing this file
;; or a schema of casting; tools/joint-build.rkt and the CI job joint-build
;; regenerate them from the main branch of casting and fail when the output
;; differs from the files kept here.
;;
;; The configuration names the symbols of the test application: the arrays
;; and callbacks are declared in test/stubs/*_Cbk.h and defined by the tests.
(ecu chassis-test
  (module Can
    (CanDevErrorDetect #t)
    (CanVersionInfoApi #t)
    ;; One controller at 500 kbit/s; the transmit object of the diagnostic
    ;; answer and the receive object of the requests are the only objects.
    (controller canc (baudrate 500000) (tx-queue-size 8))
    (hth diag-response (controller canc) (handle 0) (can-id #x7E8))
    (hrh diag (controller canc) (handle 0)))
  (module CanIf
    (CanIfDevErrorDetect #t)
    ;; Physical and functional requests have their own identifier on the
    ;; same receive object; every answer leaves on one transmit object.
    (controller canc)
    (tx-pdu diag-response (controller canc) (hth CAN_HTH_DIAG_RESPONSE) (can-id #x7E8))
    (rx-pdu diag-request-physical (controller canc) (hrh CAN_HRH_DIAG) (can-id #x7E1))
    (rx-pdu diag-request-functional (controller canc) (hrh CAN_HRH_DIAG) (can-id #x7DF)))
  (module CanTp
    (CanTpDevErrorDetect #t)
    (CanTpPaddingByte #xAA)
    ;; One diagnostic connection: physical and functional requests arrive
    ;; on their own frames, every answer leaves on the physical frame.
    (channel diag
      (mode send-receive)
      (addressing normal)
      (flow-control diag-response)
      (wft-max 2)
      (stmin 5)
      (block-size 2)
      (n-as 100)
      (n-ar 100)
      (n-bs 1000)
      (n-cr 1000))
    (rx-sdu diag-request-physical
      (channel diag)
      (frame CANIF_RX_PDU_DIAG_REQUEST_PHYSICAL)
      (addressing physical))
    (rx-sdu diag-request-functional
      (channel diag)
      (frame CANIF_RX_PDU_DIAG_REQUEST_FUNCTIONAL)
      (addressing functional))
    (tx-sdu diag-response
      (channel diag)
      (frame CANIF_TX_PDU_DIAG_RESPONSE)))
  ;; Requests travel from the frames to the transport layer and on to the
  ;; diagnostic manager; the answer goes the other way. The confirmation of
  ;; the answer frame closes the chain.
  (module PduR
    (PduRDevErrorDetect #t)
    (route request-physical (source canif-rx) (src-pdu CANIF_RX_PDU_DIAG_REQUEST_PHYSICAL) (dest-pdu CANTP_RX_SDU_DIAG_REQUEST_PHYSICAL) (dest-module cantp))
    (route request-functional (source canif-rx) (src-pdu CANIF_RX_PDU_DIAG_REQUEST_FUNCTIONAL) (dest-pdu CANTP_RX_SDU_DIAG_REQUEST_FUNCTIONAL) (dest-module cantp))
    (route answer-frame-confirmed (source canif-tx) (src-pdu CANIF_TX_PDU_DIAG_RESPONSE) (dest-pdu CANTP_TX_SDU_DIAG_RESPONSE) (dest-module cantp))
    (route request-received-physical (source cantp-rx) (src-pdu CANTP_RX_SDU_DIAG_REQUEST_PHYSICAL) (dest-pdu DCM_RX_SDU_DIAG_REQUEST_PHYSICAL) (dest-module dcm))
    (route request-received-functional (source cantp-rx) (src-pdu CANTP_RX_SDU_DIAG_REQUEST_FUNCTIONAL) (dest-pdu DCM_RX_SDU_DIAG_REQUEST_FUNCTIONAL) (dest-module dcm))
    (route answer-sent (source cantp-tx) (src-pdu CANTP_TX_SDU_DIAG_RESPONSE) (dest-pdu DCM_TX_SDU_DIAG_RESPONSE) (dest-module dcm))
    (route answer-request (source dcm-tx) (src-pdu DCM_TX_SDU_DIAG_RESPONSE) (dest-pdu CANTP_TX_SDU_DIAG_RESPONSE) (dest-module cantp))
    ;; The DoIP server hands diagnostic messages to the diagnostic manager and
    ;; takes the answers back over SoAd; the identifiers of the DoIP side are
    ;; numbers because the DoIP configuration is hand-written.
    (route doip-request-received (source doip-rx) (src-pdu 0) (dest-pdu DCM_RX_SDU_DIAG_REQUEST_DOIP) (dest-module dcm))
    (route doip-answer-request (source dcm-tx) (src-pdu DCM_TX_SDU_DIAG_RESPONSE_DOIP) (dest-pdu 0) (dest-module doip))
    (route doip-answer-sent (source doip-tx) (src-pdu 0) (dest-pdu DCM_TX_SDU_DIAG_RESPONSE_DOIP) (dest-module dcm)))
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
    (rx-pdu diag-request-doip)
    (tx-pdu diag-response)
    (tx-pdu diag-response-doip)
    (protocol-row physical (rx-pdu diag-request-physical) (tx-pdu diag-response) (rx-buffer-size 128))
    (protocol-row functional (rx-pdu diag-request-functional) (tx-pdu diag-response) (functional #t) (rx-buffer-size 8))
    ;; Requests of the DoIP server and their answers take their own PDUs, so
    ;; that PduR routes the answers to the DoIP server instead of CanTp.
    (protocol-row doip (rx-pdu diag-request-doip) (tx-pdu diag-response-doip) (rx-buffer-size 128))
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
    (service request-transfer-exit (sid #x37) (sessions (programming)) (security (level-1)) (min-length 2) (handler Dcm_DspRequestTransferExit)))
  (module Dem
    (DemDevErrorDetect #t)
    (event under-voltage (dtc #x123456))
    (event sensor-open (dtc #x123457))
    (event sensor-short (dtc #x000001)))
  (module Fls
    ;; The flash of the host port; the test program passes the configuration
    ;; of the chip driver itself (see test_mem.c).
    (FlsTotalSize 65536)
    (FlsSectorSize 1024)
    (FlsPageSize 8))
  (module Fee
    (FeeBaseAddress 0)
    (FeeRegionSize 4096)
    (FeeSectorCount 4)
    (block calibration (size 16))
    (block counters (size 8))
    (block settings (size 100))
    (block counters-copy (size 8)))
  (module NvM
    ;; Declares the RAM blocks and the job callbacks named below.
    (header "NvM_Test_Cbk.h")
    (NvMJobEndNotification JobEnded)
    (NvMJobErrorNotification JobFailed)
    (block calibration (length 16) (data Calibration) (writable #t))
    (block counters (length 8) (data Counters) (init InitialCounters) (writable #t) (redundant FEE_BLOCK_COUNTERS_COPY))
    (block settings (length 100) (data Settings)))
  (module Crypto
    (CryptoKeySlotMax 8)
    (CryptoKeyLengthMax 64)
    (CryptoEngineContextSize 112))
  ;; One secured PDU in both directions: two freshness bytes and an eight
  ;; byte authenticator with the key of crypto slot 0.
  (module SecOC
    (SecOCDevErrorDetect #t)
    (tx-pdu sensor (data-id #x0102) (key 0) (freshness-length 2) (auth-length 8) (max-length 8))
    (rx-pdu sensor (data-id #x0102) (key 0) (freshness-length 2) (auth-length 8) (max-length 8)))
  (module IdsM
    ;; Declares the reaction callback named below and the macros of the
    ;; controllers and PDUs the rules refer to.
    (header "IdsM_Test_Cbk.h")
    (header "CanIf_Cfg.h")
    (header "SecOC_Cfg.h")
    (IdsMReaction IdsM_Test_Reaction)
    (bus-off storm (controller CANIF_CONTROLLER_CANC) (max-count 3) (window 10))
    (unexpected-frame stray (controller CANIF_CONTROLLER_CANC) (max-count 2) (window 5))
    (rate diag-request (pdu CANIF_RX_PDU_DIAG_REQUEST_PHYSICAL) (max-count 4) (window 10))
    (security-access level-1 (level 1) (max-count 2) (window 20))
    (secoc sensor (pdu SECOC_RX_PDU_SENSOR) (max-count 3) (window 10))))
