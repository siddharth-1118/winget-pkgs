# M9.1 Native Backend Correctness & Portability Audit

**Branch:** `update-VSS.VSS-3.4.0`  
**Base M9 Commit:** `4da6267167b652e8f9c2ae0154fcd99c84cdefe9`  
**Base M8 Commit:** `71f61fb4f08a785f3162cfd65b0f4794c6780f9a`  
**M7.1 Remediation Verified:** `E0316` move-out check in `vss/src/systems/borrow.c` (`line 517`) and `say *r` non-consuming copy in `vss/src/systems/mir_builder.c` (`line 723`).

---

## Discovered Defects & Fixes

1. **64-bit Integer Literal Precision Loss (`> 2^53`) in Lexer/AST/MIR (`vss/include/ast.h`, `vss/src/parser.c`, `vss/src/ast.c`, `vss/src/systems/mir_builder.c`):**
   - *Defect:* Integer literals were stored exclusively in `double expr->as.number` (53-bit IEEE-754 mantissa), causing `9223372036854775806` to round to `9223372036854775808.0` and overflow `(int64_t)` to `-9223372036854775808`. Additionally, `vss_expr_new_unary` in `ast.c` folded `-literal` without preserving integer fields.
   - *Fix:* Added `has_int_val` and `int_val` (`int64_t`) on `VSS_Expr`, parsed exact `uint64_t` integer tokens in `parser.c`, preserved `is_float_literal`/`has_int_val`/`int_val` across unary `-` folding in `ast.c` using unsigned negation (`0ULL - (uint64_t)int_val`), and lowered `int_val` in `mir_builder.c`.
   - *Evidence:* `sys_i64_boundaries` in `tests/m9_1_bench_and_diff.ps1` (`-9223372036854775807` and `9223372036854775807` exact).

2. **Missing Panic Containment & Stale `FunctionBuilderContext` on Compilation Error (`vss/cranelift_bridge/src/lib.rs`):**
   - *Defect:* `extern "C"` FFI functions lacked `catch_unwind`, `slice::from_raw_parts` was called without alignment/null+nonzero guards, duplicate `vss_cl_declare_function` silently ignored mismatched signatures, out-of-bounds `dest_local` was silently skipped, and a failed `vss_cl_compile_function` left stale state in `ctx.builder_ctx` that caused a subsequent valid compilation to panic (`remove_constant_phis: entry block unknown`).
   - *Fix:* Wrapped all `extern "C"` entrypoints in `std::panic::catch_unwind(AssertUnwindSafe(...))`, added `slice_from_raw` alignment/null/bounds checks, added signature/local/call/return/pointer-type validation, and reset `ctx.builder_ctx = FunctionBuilderContext::new()` on every error path.
   - *Evidence:* `cargo test` (`ffi_rejects_null_and_malformed_inputs_without_panicking`) and `c_sys_m9_1.exe` / `c_sys_m9_1_asan.exe` (15x repeated malformed compile cycles followed by valid compilation and emission).

3. **Benchmark Timing Instrumentation (`vss/src/cli.c`):**
   - *Enhancement:* Added `--timings` to `vss compile-native` to separate `frontend_ms`, `mir_safety_ms`, and `codegen_emit_ms`.
