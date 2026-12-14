# M11.1 Production Integration Audit

## Findings & Fix

- **Previous Gap**: M10/M11 placed `vss_native_rt.c` only under `tests/vss_native_rt.c`, so `vss.exe compile-native` users had no production runtime library in `vss/` to link against.
- **Remediation**:
  - Moved the canonical runtime into `vss/runtime/vss_native_rt.c` (supporting both Windows x64 and POSIX `pthread`).
  - Updated `vss/Makefile.win` to build `vss/runtime/vss_native_rt.obj` and `vss/runtime/vss_native_rt.lib` alongside `vss.exe`.
  - Kept `tests/vss_native_rt.c` as a 1-line `#include "../vss/runtime/vss_native_rt.c"` wrapper so tests and production share one source of truth.
- **End-to-End Verification**:
  - Compiled `m11_1_prod_test.vss` (`thread_spawn(w, 21)` + `thread_join(h)` + `say res`) via `vss\vss.exe compile-native`.
  - Linked `m11_1_prod_test.obj` with `vss\runtime\vss_native_rt.lib` via `cl.exe`.
  - Executed `m11_1_prod_test.exe` -> printed `42` and exited `0`.
- **Cross-Platform Status**:
  - Windows x64: full build, link, and execution verified.
  - Linux x86_64: ELF64 object emission + GCC `pthread` + TSan linking & execution verified in WSL `Ubuntu-22.04`.
  - macOS: Mach-O header emission verified in M9.1; native execution on macOS hardware not tested.
