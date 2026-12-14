# M11 MIR and Native Backend Integration

- **Type Representation (`layout.c`, `backend.c`)**:
  - `Shared[T]`, `SyncShared[T]`, `Mutex[T]`, `Channel[T]`, and `JoinHandle[T]` are modeled as 8-byte pointer-sized (`ptr_sz`) opaque handle slots (`is_aggregate = true`, `needs_drop = true`).
  - `VSS_MIR_STMT_DROP` emits `__vss_shared_drop`, `__vss_sync_shared_drop`, `__vss_mutex_drop`, `__vss_channel_drop`, or `__vss_join_handle_drop` with `&slot`.
- **MIR Lowering (`mir_builder.c`)**:
  - Named `VSS_SYM_FN` arguments (e.g. `worker` in `thread_spawn(worker, arg)`) lower to `VSS_MIR_OP_CONST` with `VSS_SYS_TYPE_FN` and `val.text`.
  - M11 builtin call return types are resolved directly in `VSS_EXPR_CALL` (`JoinHandle[R]`, `SyncShared[T]`, `view T`, `Channel[T]`, etc.) so `ownership.c` and `borrow.c` enforce move/borrow rules before lowering.
- **Cranelift Bridge (`cranelift_bridge.h`, `lib.rs`, `backend.c`)**:
  - Added `VSS_CL_OP_FUNC_ADDR` (`8`) using Cranelift `module.declare_func_in_func` + `builder.ins().func_addr`.
  - `thread_spawn` generates a Cranelift trampoline `__vss_tramp_<worker>_<id>(arg_buf, ret_buf)` unpacking scalar/aggregate args and storing scalar/aggregate return values.
