# M8 Known Limitations & Scope Boundaries

1. **Dynamic Array & Slice Bounds / Integer Overflow:** Dynamic indices (`arr item i`) and index arithmetic overflow cannot be proven in-bounds at compile time; they rely on `vm.c` runtime bounds checking (`OP_GET_ITEM`/`OP_SET_ITEM`), where negative dynamic indices wrap Python-style in the Standard VM. Slice range expressions (`VSS_EXPR_PORTION`) are not yet lowered in the Systems checker.
2. **Per-Field Partial Moves on Owned Structs:** Moving non-Copy fields out of borrowed `edit`/`view` references (`r.field`, `(*r).field`, `*r`) is statically rejected (`E0316`/`E0312`), but `ownership.c` tracks `VSS_OwnershipState` per local (`proj_count == 0`) rather than per-field initialization bitmasks on owned structs.
3. **C FFI & Raw Pointers:** C FFI calls (`ffi_*`) and native DLL bridges are outside the static Systems borrow/lifetime guarantee; raw pointers are unsupported in Systems.
4. **`task drop` Body Lowering:** `shape` member `task drop` triggers `dropck` enforcement at drop sites, while lowering `task drop` bodies to standalone MIR functions remains deferred to M9 codegen.
5. **Root `vss.exe` Binary:** The repository root `vss.exe` is an older build without `check-systems`; `vss\vss.exe` is the Systems-enabled compiler binary.
6. **No Native Codegen / M9+ Features:** Native Cranelift/LLVM codegen, `Shared[T]`/`SyncShared[T]`, `Send`/`Sync`, and self-hosting are explicitly out of scope for M8.
