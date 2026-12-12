# M8 Known Limitations & Scope Boundaries

1. **Dynamic Array & Slice Bounds:** Dynamic indices (`arr item i`) cannot be proven in-bounds at compile time; they rely on `vm.c` runtime bounds checking (`OP_GET_ITEM`/`OP_SET_ITEM`), where negative dynamic indices wrap Python-style in the Standard VM.
2. **C FFI & Raw Pointers:** C FFI calls (`ffi_*`) and native DLL bridges are outside the static Systems borrow/lifetime guarantee.
3. **`task drop` Body Lowering:** `shape` member `task drop` triggers `dropck` enforcement at drop sites, while lowering `task drop` bodies to standalone MIR functions remains deferred to M9 codegen.
4. **Root `vss.exe` Binary:** The repository root `vss.exe` is an older build without `check-systems`; `vss\vss.exe` is the Systems-enabled compiler binary.
5. **No Native Codegen / M9+ Features:** Native Cranelift/LLVM codegen, `Shared[T]`/`SyncShared[T]`, `Send`/`Sync`, and self-hosting are explicitly out of scope for M8.
