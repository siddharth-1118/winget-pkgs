# M9 Limitations & Scope Boundaries

1. **Scalar & Simple Reference Subset Only:** Aggregates (`Shape`, `Choices`, `[T; N]`, `Tuple`, `Option`, `Result`), `Text` constants/values, projected field/index operands, and non-trivial `Drop` destructors emit explicit `E0701`/`E0702` diagnostics and are deferred to M10.
2. **Unoptimized Codegen (`opt_level = "none"`):** M9 establishes a correct foundation without Cranelift speed/size optimizations or an optimization pass pipeline.
3. **External Linking Required:** `vss compile-native` emits `.obj`/`.o` object files (no custom linker); producing an executable requires linking with a system linker (e.g., MSVC `cl.exe`/`link.exe` + `tests/vss_native_rt.c` for `__vss_say_*` and `main`).
4. **Division-by-Zero Native Trap:** Cranelift lowers integer division/remainder by zero via `trapz(TrapCode::INTEGER_DIVISION_BY_ZERO)`, terminating the native process with a hardware trap (`0xC0000095` / `SIGFPE`) rather than a formatted VM runtime message.
5. **Differential Reference Syntax:** Standard `semantic.c` rejects Systems type names (`i64`, `f64`, `Bool`) and does not perform truncating integer division (`a / b` is `f64` in Standard VM).
6. **Build Dependency:** Rebuilding `vss\vss.exe` requires Rust/Cargo (`vss\cranelift_bridge`) in addition to MSVC `nmake`.
