# M10.1 Native ABI Audit

## Ownership & Calling Convention Contract (Windows x64)

- **Scalar types** (`i8`–`i64`, `u8`–`u64`, `f32`, `f64`, `bool`, unit `Choices`, `view T`, `edit T`): Passed and returned by value; unchanged from M9/M9.1.
- **Aggregate parameters** (`Text`, `[T; N]`, `(T...)`, `Shape`, `Option[T]`):
  - Passed as `I64` pointer to caller-owned storage.
  - Callee copies `layout.size` bytes into a local `StackSlot` in its entry block and owns that copy (dropping it at scope exit / `err_bb`).
  - Caller zeroes its source slot in `post_call_bb` when the argument was passed by `MOVE`.
- **Aggregate returns (`sret`)**:
  - Hidden `I64` `sret` pointer is passed as the **first** parameter; callee returns `void`.
  - On normal return, callee moves the return value into `*sret` and zeroes its local slot; caller owns `*sret`.
  - On runtime error (`err_bb`), callee zeroes `*sret` before returning; caller detects `__vss_rt_has_error()`.

## Verification

- `tests/m10_1_native_verifier.c`: Tested C calling `m10_1_abi_multi_agg(&out_p, &in_p, &in_tup)` (multiple aggregate args + `sret` return + idempotent double-drop) and `m10_1_text_ret` under OOM (`sret` zeroed), with `alloc_count == drop_count` and 0 ASan errors.
- Platform scope: Verified on **Windows x64** only.
