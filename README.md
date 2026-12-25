# Chassis

Open source automotive base software stack in C: CAN, LIN and Ethernet communication, diagnostics (UDS, DoIP), NvM, and a flash bootloader. Organized in the AUTOSAR layers and naming so that it can replace a commercial AUTOSAR stack module by module, without depending on an AUTOSAR tool chain.

**Status: stage 1 (Crc, Det, Can, CanIf, PduR, CanTp, Dcm server, Dem, Fls, Fee, NvM, Crypto, SecOC, IdsM, FBL secure boot, the Bridge link to the SoC, the Os schedule tables, StbM, Com, CanNm, WdgM, FiM, EthTSyn, Eth, EthIf, TcpIp, SoAd, DoIP server with host tests; the rest to come).** Nothing in here is production ready yet. See `docs/roadmap.md`.
Licensed under the Apache License, Version 2.0; see `LICENSE`. You may use, modify and distribute this software under the terms of that licence. It is provided without warranty of any kind.

## Layout

| Path | Content |
| --- | --- |
| `include/` | Public header of every module |
| `src/core/` | Bus-independent services (Crc, Det, Dcm, Dem, Fee, NvM, StbM: synchronized time bases over the counters of the project with rate correction, jumps and sync timeouts; WdgM: alive supervision of supervised entities with margins, global state and deadline, modes and the watchdog trigger; FiM: function inhibition from the event status bits of the Dem) |
| `src/security/` | Security services: Crypto (key slots plus a pluggable engine; the host engine is a pure C reference) and SecOC (freshness counters, AES-CMAC, routed through PduR), SecCert (160-byte certificates signed by a trust anchor) and IdsM (rule tables with windows, events from CanIf, Dcm and SecOC) and FBL (signed image header, chunked SHA-256 and ECDSA P-256 verification, A/B slot fallback) now; secure download with a CMAC or an ECDSA signature on every block, the memory check routine that verifies the download and raises the persisted anti-rollback counter, and 0x29 authentication with compact SecCert certificates and a signed challenge, and the asymmetric 0x27 (0x07/0x08: certificate and proof of ownership in one round trip) now |
| `src/tp/` | Transport protocols (CanTp, Bridge; LinTp and J1939Tp to come) |
| `src/bus/` | Bus interfaces: CanIf, PduR, EthIf (controller modes, transmit buffers with VLAN tagging, receive dispatch by EtherType; Eth driver interface with a host reference driver), TcpIp (socket abstraction over a pluggable engine, loopback engine of the host) and SoAd (socket connection groups) now, `src/net/DoIP` the DoIP server (ISO 13400-2: routing activation, diagnostic messages to Dcm over PduR, alive check); Com (signal packing per the DBC numbering, update bits, transmit modes with repetitions and minimum delay, receive timeouts with invalidation values); CanNm (CAN network management: wake-up with immediate NM PDUs, repeat message and network message states, NM timeout, wait bus sleep); LinIf to come || `ports/host/` | Reference host ports for unit tests and simulation (`Can_Host.c`, a software CAN controller; `Fls_Host.c`, a byte array that clears bits on programming; `Crypto_Sw.c`, the software crypto engine; `Bridge_Udp.c`, the UDP link to the SoC) |
| `test/config/` | Sample configurations (`<Module>_Cfg.h/.c`), the shape casting generates |
| `test/` | Host unit tests, with `stubs/` (Dcm callbacks, Dcm stand-in for the transport tests, CanSm, the RAM blocks of NvM) and `config/` (`chassis-test.rkt`, the configuration of the tests, and the `<Module>_Cfg` files `casting` generates from it) |
| `tools/` | `check-headers.rkt`, the comment standard checker; `crypto-tables.rkt`, recomputes the AES and SHA-256 constant tables of the host engine and compares them with the file; `joint-build.rkt`, regenerates `test/config` with a `casting` checkout, compares the files and runs the host tests on the output |
| `docs/` | Coding standard, architecture, requirements, roadmap |

Chip-specific drivers and OS ports live in the project that uses the chip, not here.

## Architecture

```mermaid
flowchart TB
    subgraph APP[Application / CDD, written per project]
    end
    subgraph SVC[Services]
        Dcm[Dcm<br/>UDS server and client]
        NvM[NvM / Fee]
        Crc[Crc]
        Det[Det]
        Crypto[Crypto<br/>key slots, engine]
    end
    subgraph TP[Transport]
        CanTp[CanTp<br/>ISO 15765-2]
        DoIP[DoIP<br/>ISO 13400]
    end
    subgraph IF[Interfaces]
        PduR[PduR]
        CanIf[CanIf]
        EthIf[EthIf]
        SoAd[SoAd]
        TcpIp[TcpIp<br/>engine: lwIP]
    end
    subgraph DRV[Drivers]
        Can[Can]
        Eth[Eth]
        Fls[Fls]
    end
    Osal[Osal<br/>AUTOSAR OS, FreeRTOS or bare metal]
    HW[Hardware and chip port, per project]
    FBL[FBL<br/>src/boot, same repository]

    APP --> Dcm
    APP --> SVC
    Dcm --> CanTp
    Dcm --> DoIP
    SVC --> PduR
    CanTp --> PduR
    PduR --> CanIf
    DoIP --> SoAd
    SoAd --> TcpIp
    TcpIp --> EthIf
    CanIf --> Can
    EthIf --> Eth
    Dcm --> Fls
    SVC --> DRV
    FBL -. reuses Can, CanIf, PduR, CanTp, Fls, Crc, Dcm subset .-> DRV
    DRV --> Osal
    Osal --> HW
```

Dependencies point downwards only; modules of the same layer talk to each other through `PduR`. The upper layers never know which chip the drivers run on. `casting` reads one textual ECU configuration and generates the `<Module>_Cfg.h` and `<Module>_Cfg.c` files every module consumes; the generated code is written to be read like hand-written code (see the readability rules in `docs/architecture.md`).

## Build and test

Requirements: CMake 3.20 or later, a C99 compiler, Racket (only for the checkers).

```bash
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
racket tools/check-headers.rkt .
racket tools/crypto-tables.rkt
```

`test/config/` is the configuration the tests are built against by default: every `<Module>_Cfg` file there is the output of `casting` for `test/config/chassis-test.rkt`. To prove that the `casting` in a checkout still generates exactly these files and that the tests pass on its output, run the whole chain (generate, compare, build, test) with:

```bash
racket tools/joint-build.rkt casting=<casting checkout>
```

## Related repository

`casting` (open source, Racket) is the configuration tool that validates an ECU configuration and generates the `<Module>_Cfg.h` and `<Module>_Cfg.c` files consumed by this stack.
