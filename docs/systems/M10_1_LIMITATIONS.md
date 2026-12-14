# M10.1 Limitations

1. **Unsupported Language Features (Explicitly Rejected)**:
   - `Slice[T]`, `Result[T, E]`, `None`, payload-carrying `Choices`, `match`, and user-defined `task drop` destructors remain unsupported (`E0701` / `E0702` / frontend diagnostics).
   - Partial moves out of owned aggregates (e.g., `p.a` of type `Text`) are explicitly rejected (`E0304`).
2. **Runtime Error Handling Scope**:
   - Allocation failure uses an internal thread-unsafe global runtime status (`g_rt_has_err`) in `tests/vss_native_rt.c`, sufficient for single-threaded M10.1 verification prior to M11 concurrency.
3. **Platform & Optimization Scope**:
   - Native linking and execution are verified on **Windows x64** only.
   - Cranelift `opt_level` remains `"none"`.
