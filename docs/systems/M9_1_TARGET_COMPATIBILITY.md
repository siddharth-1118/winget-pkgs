# M9.1 Target Compatibility & Portability Report

| Target Triple | Status | Evidence & Toolchain Notes |
|---|---|---|
| `x86_64-pc-windows-msvc` (`win-x64`) | **Verified (Compile + Link + Execute)** | COFF `.obj` emission, MSVC `cl.exe`/`link.exe` linking, and native execution verified (`m9_1_native_verifier.exe`, `m9_test_suite_native.exe`, differential/oracle suites). |
| `x86_64-unknown-linux-gnu` (`linux-x64`) | **Object-Emission-Only** | ELF64 (`\x7fELF`, `ELFCLASS64`, `EM_X86_64 == 0x3E`) object emission verified in `c_sys_m9_1.exe`. Linking/execution not verified on this Windows host (no Linux linker/runtime installed). |
| `x86_64-apple-darwin` (`macos-x64`) | **Object-Emission-Only** | Mach-O 64-bit (`0xFEEDFACF`) object header emission verified in `c_sys_m9_1.exe`. Linking/execution not verified on this Windows host. |
| `aarch64-apple-darwin` (`macos-arm64`) | **Target Lookup Supported / Unverified Execution** | `vss_cl_is_target_supported` accepts `aarch64-apple-darwin`; execution not tested on Windows x64 host. |
