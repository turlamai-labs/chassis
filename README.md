# Chassis

Private, proprietary automotive base software stack in C: CAN, LIN and Ethernet communication, diagnostics (UDS, DoIP), NvM, and a flash bootloader. Organized in the AUTOSAR layers and naming so that it can replace a commercial AUTOSAR stack module by module, without depending on an AUTOSAR tool chain.

**Status: stage 0 (repository, coding standard, CI, base modules).** Nothing in here is production ready yet. See `docs/roadmap.md`.

This is proprietary software. All rights are reserved by Ren Ji (ren.ji). No licence is granted by access to this repository; see `LICENSE.txt`.

## Layout

| Path | Content |
| --- | --- |
| `include/` | Public header of every module |
| `src/core/` | Bus-independent services (Crc, Det, later NvM, Fee, Dcm, Dem) |
| `src/bus/`, `src/tp/`, `src/net/`, `src/os/`, `src/boot/` | Bus drivers and interfaces, transport protocols, Ethernet, OS abstraction, bootloader (to come) |
| `ports/host/` | Reference host port for unit tests and simulation |
| `test/` | Host unit tests |
| `tools/` | `check-headers.rkt`, the comment standard checker |
| `docs/` | Coding standard, architecture, requirements, roadmap |

Chip-specific drivers and OS ports live in the project that uses the chip, not here.

## Build and test

Requirements: CMake 3.20 or later, a C99 compiler, Racket (only for the comment checker).

```bash
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
racket tools/check-headers.rkt .
```

## Related repository

`blueprint` (private, Racket) is the configuration tool that validates an ECU configuration and generates the `<Module>_Cfg.h` and `<Module>_Cfg.c` files consumed by this stack.
