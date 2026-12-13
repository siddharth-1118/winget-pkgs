# M9 MIR Lowering & Memory Model Mapping

---

## 1. Supported MIR Subset

### Values & Operations
- **Constants:** `VSS_MIR_CONST_UNIT`, `VSS_MIR_CONST_BOOL`, `VSS_MIR_CONST_INT`, `VSS_MIR_CONST_FLOAT`.
- **Operands:** `VSS_MIR_OP_COPY`, `VSS_MIR_OP_MOVE` on unprojected scalar/reference locals, plus `DEREF` loads (`*r`) in `VSS_MIR_RVAL_USE`.
- **Binary Ops:** `+`, `-`, `*`, `/` (with `trapz` division-by-zero guard), `%` (with `trapz` guard), `same_as`, `not_same_as`, `below`, `at_most`, `above`, `at_least`, `and`, `or`.
- **Unary Ops:** `-` (`ineg`/`fneg`), `not` (`bxor` with 1).
- **Casts:** Scalar integer/bool/float casts (`sextend`, `uextend`, `ireduce`, `fcvt_from_sint`/`uint`, `fcvt_to_sint_sat`/`uint_sat`, `fpromote`/`fdemote`).

### Control Flow & Functions
- `VSS_MIR_TERM_GOTO`, `VSS_MIR_TERM_SWITCH_BOOL`, `VSS_MIR_TERM_CALL` (including `__say` lowered to typed runtime helpers `__vss_say_i64`/`u64`/`f64`/`bool`), `VSS_MIR_TERM_RETURN`, `VSS_MIR_TERM_UNREACHABLE`.
- Multi-function modules with parameters, return values, recursion, and loops (`during`).
- Unreachable MIR blocks (such as dead `join_bb` blocks after exhaustive early `send` branches) are pruned before Cranelift `FunctionBuilder` verification.

### Memory & Locals Mapping
- **Owned / Copy / Move scalar locals:** Lowered to Cranelift SSA `Variable`s. Moves transfer value without runtime drop overhead.
- **Address-taken locals (`view x` / `edit x`):** Assigned an explicit Cranelift `StackSlot` (`StackSlotKind::ExplicitSlot`) and `stack_addr`; all reads/writes to that local synchronize via `stack_load`/`stack_store` so mutations through `*r` are observed by subsequent reads of `x`.
- **`*r = val` / `val = *r`:** Lowered to Cranelift `store` / `load` (`MemFlagsData::trusted()`).
- **Trivial `STMT_DROP`:** Scalar/reference drops require no destructor and lower to no-op after borrow-checker validation.

---

## 2. Explicitly Unsupported MIR Operations (Structured Diagnostics)

Every unsupported construct fails compilation cleanly with `E0701` (unsupported type) or `E0702` (unsupported MIR instruction) and line/column info:
- `VSS_MIR_CONST_TEXT` / `Text` values
- Aggregate rvalues: `VSS_MIR_RVAL_ARRAY`, `TUPLE`, `STRUCT_INIT`, `OPTION_SOME`
- Projected assignments/operands beyond `*r` (`FIELD`, `INDEX`, projected borrows)
- Non-trivial `VSS_MIR_STMT_DROP` (types with destructors)
- `VSS_MIR_TERM_NONE`
