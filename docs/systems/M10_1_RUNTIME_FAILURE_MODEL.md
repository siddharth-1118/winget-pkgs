# M10.1 Runtime Failure Model

## Problem Identified in M10

In M10, `__vss_text_from_literal` (`tests/vss_native_rt.c`) terminated the process via `exit(1)` on `malloc` failure or length overflow, bypassing stack cleanup and preventing C callers or callers with owned locals from recovering or freeing already-initialized values.

## M10.1 Fix

- **Implementation**: `tests/vss_native_rt.c` (`__vss_text_from_literal`, `__vss_rt_has_error`, `__vss_rt_last_error`, `__vss_rt_clear_error`, `__vss_rt_inject_alloc_fail_after`) and `vss/src/systems/backend.c` (`m10_materialize_text_lit`, `m10_get_err_bb`, `VSS_MIR_TERM_CALL` error propagation).
- **Mechanism**:
  1. `__vss_text_from_literal(lit, len, out)` zeroes `out` (`ptr = NULL, len = 0, cap = 0`) upfront, checks `len >= UINT64_MAX - 1 || len > SIZE_MAX - 1`, checks deterministic fault injection (`g_inject_fail_after`), and returns `uint8_t` (`1` = success, `0` = failure) while recording a deterministic error message.
  2. Generated Cranelift code checks the `BOOL` return of `__vss_text_from_literal` and (when `module_uses_text` is true) checks `__vss_rt_has_error()` in `post_call_bb` after user function calls.
  3. On failure, control jumps to `err_bb`, which drops all remaining owned locals in reverse declaration order, zeroes `*sret` (if aggregate return), and returns cleanly to the caller.
  4. Standalone `main()` in `tests/vss_native_rt.c` checks `__vss_rt_has_error()` after `__main__()` returns, prints the error to `stderr`, and exits with code `1`.
- **Verification**: `tests/m10_1_native_verifier.c` injects OOM on the 1st, 2nd, and 5th allocations, inside a callee (`m10_1_call_chain`), and on `sret` return (`m10_1_text_ret`), verifying `alloc_count == drop_count` and zeroed `sret` with 0 ASan errors.
- **Unsupported**: Recoverable user-level `Result[T, E]` propagation is not yet lowered in Systems MIR.
