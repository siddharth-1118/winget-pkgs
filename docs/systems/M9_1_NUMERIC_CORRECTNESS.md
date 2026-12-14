# M9.1 Numeric & Arithmetic Correctness Report

**Verified Binary:** `m9_1_native_verifier.exe` (linked against Cranelift-emitted `m9_1_suite.obj`) + `tests/m9_1_bench_and_diff.ps1`

| Category | Verified Behavior | Evidence |
|---|---|---|
| **Integer Widths (`i8`..`i64`, `u8`..`u64`)** | Exact two's-complement wrap on `+`, `-`, `*`; 64-bit literal precision preserved up to `INT64_MIN`/`INT64_MAX`. | `m9_1_native_verifier.exe`, `sys_i64_boundaries` |
| **Signed vs. Unsigned Comparisons** | `i64_lt(-1, 1) == 1` (`SignedLessThan`) vs. `u64_lt(UINT64_MAX, 1) == 0` (`UnsignedLessThan`); `u8_lt(255, 1) == 0`. | `m9_1_native_verifier.exe`, `sys_i64_boundaries` |
| **Division & Remainder by Zero** | `trapz(rhs, INTEGER_DIVISION_BY_ZERO)` traps deterministically (`exit -1073741795` / `0xC000001D`). | `--trap-div-zero`, `--trap-rem-zero` |
| **Signed Division Overflow (`INT64_MIN / -1`)** | Cranelift `sdiv` traps cleanly (`exit -1073741675` / `0xC0000095`). | `--trap-min-div-neg1` |
| **Casts** | Narrowing (`ireduce`), widening (`sextend`/`uextend`), float->int saturating (`fcvt_to_sint_sat`: `NaN -> 0`, `+Inf -> INT64_MAX`, `-Inf -> INT64_MIN`), `f32 <-> f64`. | `m9_1_native_verifier.exe`, `sys_casts_and_trunc_div` |
| **IEEE-754 Float Edge Cases** | `-0.0 == +0.0` (`1`), `NaN == NaN` (`0`), `NaN != NaN` (`1`), `NaN < 1.0` (`0`), `-Inf < +Inf` (`1`). | `m9_1_native_verifier.exe` |
