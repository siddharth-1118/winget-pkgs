# M10 Limitations

1. **Unsupported Aggregate & Control-Flow Features (Explicitly Rejected)**:
   - `Slice[T]` lowering is not implemented (`E0701`).
   - `Result[T, E]`, `None`, payload-carrying `Choices`, and `match` (`VSS_STMT_MATCH`) are not yet lowered in the Systems frontend/MIR and remain unsupported (`E0701` / frontend diagnostic).
   - User-defined `task drop` destructors are not lowered in Systems MIR.
2. **Runtime Allocation Failure**:
   - `__vss_text_from_literal` calls `exit(1)` on `malloc` failure rather than propagating a recoverable error.
3. **Platform Execution Scope**:
   - Native linking and execution of M10 aggregate/Text programs is verified on **Windows x64** (`cl.exe` + `m10_suite.obj` + ASan). Linux ELF / macOS Mach-O aggregate execution was not tested on target hardware.
4. **Optimization**:
   - Cranelift `opt_level` remains `"none"` per M10 scope exclusions.
