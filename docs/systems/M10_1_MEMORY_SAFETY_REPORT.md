# M10.1 Memory & Bounds Safety Report

## Bounds & Overflow Hardening

- **`vss/src/systems/layout.c`**:
  - `vss_layout_align_up` saturates at `SIZE_MAX` instead of wrapping.
  - `VSS_SYS_TYPE_ARRAY` checks `elem.size + elem.align` and `stride * len` for `size_t` overflow before computing `out->size`.
  - Verified in `tests/c_systems_m10_1_audit_tests.c` (`[u64; SIZE_MAX / 4]` rejected).
- **`vss/cranelift_bridge/src/lib.rs`**:
  - `INDEX_ADDR` validates `aux_u64_2 <= i64::MAX`, `aux_u64 <= i64::MAX`, and `aux_u64.checked_mul(aux_u64_2)` before emitting `UnsignedGreaterThanOrEqual` bounds check (`TrapCode::HEAP_OUT_OF_BOUNDS`).
  - `ADDR_OFFSET` validates `aux_u64 <= i64::MAX` via `i64::try_from`.
- **Static & Dynamic Bounds Tests**:
  - Static OOB index rejected at compile time (`E0215`).
  - Dynamic OOB (`idx = 2`) and negative (`idx = -1`) indices on `m10_1_array_oob` trap with `0xC000001D` (`-1073741795`).

## Sanitizer Scope

- MSVC AddressSanitizer (`/fsanitize=address`) passed with 0 errors on `c_sys_m10_1_asan.exe`, `m10_1_native_verifier_asan.exe`, `c_sys_m10_asan.exe`, `m10_native_verifier_asan.exe`, and `c_sys_m9_1_asan.exe`.
- Note: ASan validates observed executions; soundness for unsupported constructs (`Slice[T]`, `Result`, `None`, `match`, `task drop`) relies on explicit compile-time rejection.
