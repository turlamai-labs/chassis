/**
 * @file Dcm_Services.h
 * @module Dcm
 * @brief Service handlers the configuration binds to the service table.
 * @description
 *   Every handler follows Dcm_ServiceHandlerType (Dcm_Types.h). The
 *   generated Dcm_Cfg.c names the handlers in its service table; the
 *   diagnostic manager itself decides nothing about which service runs
 *   in which session, that is configuration.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */
#ifndef DCM_SERVICES_H
#define DCM_SERVICES_H

#include "Dcm_Types.h"

/** 0x10 DiagnosticSessionControl. */
uint8 Dcm_DspSessionControl(const uint8 * Request, uint32 RequestLength,
                            uint8 * Response, uint32 * ResponseLength, uint32 ResponseCapacity);

/** 0x11 ECUReset. */
uint8 Dcm_DspEcuReset(const uint8 * Request, uint32 RequestLength,
                      uint8 * Response, uint32 * ResponseLength, uint32 ResponseCapacity);

/** 0x14 ClearDiagnosticInformation. */
uint8 Dcm_DspClearDiagnosticInformation(const uint8 * Request, uint32 RequestLength,
                                         uint8 * Response, uint32 * ResponseLength, uint32 ResponseCapacity);

/** 0x22 ReadDataByIdentifier. */
uint8 Dcm_DspReadDataByIdentifier(const uint8 * Request, uint32 RequestLength,
                                  uint8 * Response, uint32 * ResponseLength, uint32 ResponseCapacity);

/** 0x27 SecurityAccess. */
uint8 Dcm_DspSecurityAccess(const uint8 * Request, uint32 RequestLength,
                            uint8 * Response, uint32 * ResponseLength, uint32 ResponseCapacity);

/** 0x3E TesterPresent. */
uint8 Dcm_DspWriteDataByIdentifier(const uint8 * Request, uint32 RequestLength,
                                   uint8 * Response, uint32 * ResponseLength, uint32 ResponseCapacity);

uint8 Dcm_DspCommunicationControl(const uint8 * Request, uint32 RequestLength,
                                   uint8 * Response, uint32 * ResponseLength, uint32 ResponseCapacity);

uint8 Dcm_DspReadDtcInformation(const uint8 * Request, uint32 RequestLength,
                                uint8 * Response, uint32 * ResponseLength, uint32 ResponseCapacity);

uint8 Dcm_DspRoutineControl(const uint8 * Request, uint32 RequestLength,
                            uint8 * Response, uint32 * ResponseLength, uint32 ResponseCapacity);

uint8 Dcm_DspInputOutputControlByIdentifier(const uint8 * Request, uint32 RequestLength,
                                            uint8 * Response, uint32 * ResponseLength, uint32 ResponseCapacity);

/** 0x29 Authentication: certificate, challenge and proof of ownership. */
uint8 Dcm_DspAuthentication(const uint8 * Request, uint32 RequestLength,
                            uint8 * Response, uint32 * ResponseLength, uint32 ResponseCapacity);

/** 0x34 RequestDownload. */
uint8 Dcm_DspRequestDownload(const uint8 * Request, uint32 RequestLength,
                              uint8 * Response, uint32 * ResponseLength, uint32 ResponseCapacity);

/** 0x36 TransferData. */
uint8 Dcm_DspTransferData(const uint8 * Request, uint32 RequestLength,
                           uint8 * Response, uint32 * ResponseLength, uint32 ResponseCapacity);

/** 0x37 RequestTransferExit. */
uint8 Dcm_DspRequestTransferExit(const uint8 * Request, uint32 RequestLength,
                                 uint8 * Response, uint32 * ResponseLength, uint32 ResponseCapacity);

uint8 Dcm_DspTesterPresent(const uint8 * Request, uint32 RequestLength,
                           uint8 * Response, uint32 * ResponseLength, uint32 ResponseCapacity);

#endif /* DCM_SERVICES_H */
