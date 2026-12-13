# M9 Native Backend Architecture

**Milestone:** M9 — Native Compilation Backend Foundation (Cranelift)  
**Status:** Foundation Implemented

---

## 1. Pipeline Separation

VSS Systems enforces strict separation between the frontend, static safety verification, backend abstraction, and native object generation:

```
Source (.vss)
  │
  ▼
[1. Lexer & Parser]              (vss/src/lexer.c, parser.c) -> AST
  │
  ▼
[2. Systems Type Checker]        (vss/src/systems/type_check.c) -> Typed AST
  │
  ▼
[3. MIR & CFG Lowering]          (vss/src/systems/mir_builder.c, mir_cfg.c) -> VSS_MirProgram
  │
  ▼
[4. Mandatory Safety Pipeline]   (ownership.c -> borrow.c: NLL, lifetimes, dropck)
  │   * Cannot be bypassed by native codegen
  ▼
[5. Backend Abstraction]         (vss/include/systems/backend.h, vss/src/systems/backend.c)
  │   * VSS_CodegenBackend vtable, target config, MIR subset validation
  ▼
[6. Cranelift C-ABI Bridge]      (vss/include/systems/cranelift_bridge.h, vss/cranelift_bridge/)
  │   * Translates flat C-ABI MIR descriptors -> Cranelift IR -> native machine code
  ▼
[7. Native Object File (.obj/.o)]
  │
  ▼
[8. System Linker (MSVC link/cl, ld/cc)] -> Native Executable
```

---

## 2. Backend-Independent Interface (`VSS_CodegenBackend`)

Defined in `vss/include/systems/backend.h`:
- `init(target, module_name, &ctx, diags)` — initializes target ISA and object module.
- `declare_global(ctx, name, size, align, is_mut, diags)` — declares static/global data symbols.
- `declare_function(ctx, sig, diags)` — declares internal or external (`Import`) function signatures.
- `compile_function(ctx, fn, diags)` — lowers a single `VSS_MirFunction` to backend IR.
- `emit_object(ctx, output_path, diags)` — emits native COFF/ELF/Mach-O object bytes to disk.
- `destroy(ctx)` — frees all backend resources cleanly on both success and failure.

Future backends (e.g., an optional optimizing LLVM backend) can implement `VSS_CodegenBackend` without modifying the frontend, MIR, or CLI.
