# M10 Native Aggregate ABI

## Scalar vs Aggregate Calling Convention

- **Scalar types** (`i8`–`i64`, `u8`–`u64`, `f32`, `f64`, `bool`, `Choices` unit discriminant, `view T`, `edit T`): Unchanged from M9/M9.1 — passed and returned by value in native registers/stack slots per the target calling convention (Windows x64 / System V).
- **Aggregate types** (`Text`, `[T; N]`, `(T...)`, `Shape`, `Option[T]`):
  - **Parameters**: Passed by pointer (`I64`) to a caller-owned `StackSlot` (or C-allocated struct with matching layout).
  - **Return values**: Uses a hidden `sret` pointer (`I64`) as the **first** parameter in the Cranelift function signature; the callee writes/moves the return aggregate into `*sret` and returns `void`.
  - **Call-site move semantics**: When a caller passes a non-Copy aggregate argument by move, `backend.c` emits `MEM_ZERO` on the caller's source slot in `post_call_bb` after the call returns, transferring ownership to the callee.

## C Interoperability Verified on Windows x64

- Verified in `tests/m10_native_verifier.c` under `/fsanitize=address`:
  - `extern void echo_text(VssNativeText *sret, const VssNativeText *t);`
  - C allocates `VssNativeText` via `__vss_text_from_literal`, passes `&in_t` to `echo_text(&out_t, &in_t)`, and frees `out_t` via `__vss_text_drop` (plus idempotent double-drop check).
