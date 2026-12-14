# M9.1 Remaining Limitations

1. **Cross-Target Linking/Execution:** Only `x86_64-pc-windows-msvc` was linked and executed end-to-end; Linux (`x86_64-unknown-linux-gnu`) and macOS (`x86_64-apple-darwin`) are verified for object-header emission only on this Windows host.
2. **Differential VM Equivalence:** Standard `semantic.c` rejects Systems type names (`i64`, `f64`, `Bool`), so unmodified Systems programs are verified against an independent expected-result oracle rather than `vss run`.
3. **Scalar + Simple Reference Subset:** Aggregates, `Text`, projected field/index operands, and non-trivial `Drop` destructors remain unsupported (`E0701`/`E0702`, deferred to M10).
4. **Declaration-Order Functions:** `type_check.c` requires functions to be declared before use (mutual recursion without forward declarations is rejected with `E0102`).
5. **Unoptimized Codegen:** Cranelift uses `opt_level = "none"` in M9/M9.1.
