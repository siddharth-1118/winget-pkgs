# M10.1 Aggregate Initialization Audit

## Verified Behavior

- **Implementation**: `vss/src/systems/backend.c` (`cl_backend_compile_function`, `m10_emit_zero_local`, `m10_store_mir_operand_to_addr`), `vss/src/systems/mir_builder.c` (`VSS_EXPR_STRUCT_LITERAL` declaration-order normalization).
- **Stack Slot Zero-Initialization**: Every non-parameter aggregate `StackSlot` is zero-initialized via `MEM_ZERO` in the function entry block (`cl_backend_compile_function`), and temporary `Text` literal slots are zeroed in `m10_materialize_text_lit` prior to calling `__vss_text_from_literal`.
- **Exact-Once Field Initialization**:
  - Tuples, fixed-size arrays `[T; N]`, declaration-ordered `Shape`s, and `Option[T]` (`Some(x)`) materialize each field/element sequentially into its computed offset (`layout.c`).
  - If an allocation fails mid-aggregate, already-initialized fields are owned by the zero-initialized destination slot and cleaned up in `err_bb`, while uninitialized fields remain zeroed (`ptr = NULL, cap = 0`, `tag = 0`) and are safely skipped by `__vss_text_drop`.

## Option[T] Support Status (Option B)

- `Some(x)` construction and tag-checked `Option[T]` payload destruction are implemented and verified.
- `None` is not registered in `type_check.c` / `mir_builder.c` and is rejected prior to codegen (verified in `tests/c_systems_m10_1_audit_tests.c`).
