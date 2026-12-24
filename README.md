# Chassis

Private, proprietary automotive base software stack in C: CAN, LIN and Ethernet communication, diagnostics (UDS, DoIP), NvM, and a flash bootloader. Organized in the AUTOSAR layers and naming so that it can replace a commercial AUTOSAR stack module by module, without depending on an AUTOSAR tool chain.

**Status: stage 1 (Crc, Det, Can, CanIf, PduR, CanTp with host tests; the rest to come).** Nothing in here is production ready yet. See `docs/roadmap.md`.

This is proprietary software. All rights are reserved by Ren Ji (ren.ji). No licence is granted by access to this repository; see `LICENSE.txt`.

## Layout

| Path | Content |
| --- | --- |
| `include/` | Public header of every module |
| `src/core/` | Bus-independent services (Crc, Det, later NvM, Fee, Dcm, Dem) |
| `src/tp/` | Transport protocols (CanTp now, LinTp and J1939Tp to come) |
| `src/bus/` | Bus interfaces: CanIf, PduR now; LinIf, EthIf, Com to come |
| `src/net/`, `src/os/`, `src/boot/` | Ethernet, OS abstraction, bootloader (to come) |
| `ports/host/` | Reference host port for unit tests and simulation (`Can_Host.c`, a software CAN controller) |
| `test/` | Host unit tests, with `stubs/` (Dcm, CanSm) and `config/` (sample output of `casting`) |
| `tools/` | `check-headers.rkt`, the comment standard checker |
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
        TcpIp[TcpIp<br/>wraps lwIP]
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

Requirements: CMake 3.20 or later, a C99 compiler, Racket (only for the comment checker).

```bash
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
racket tools/check-headers.rkt .
```

## Related repository

`casting` (private, Racket) is the configuration tool that validates an ECU configuration and generates the `<Module>_Cfg.h` and `<Module>_Cfg.c` files consumed by this stack.
