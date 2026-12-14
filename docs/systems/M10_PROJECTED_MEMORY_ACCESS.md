# M10 Projected Memory Access

`vss/src/systems/backend.c` lowers MIR `VSS_MirPlace` projection chains (`DEREF`, `FIELD`, `INDEX`) into native address arithmetic without bypassing frontend borrow/ownership checks.

## Address Resolution

Starting from the base local's stack address (`LOCAL_ADDR`) or scalar pointer value (`DEREF` on `view T` / `edit T`):
- **`VSS_MIR_PROJ_DEREF`**: Loads the pointer (`I64`) from the current address when dereferencing a `view` or `edit` reference.
- **`VSS_MIR_PROJ_FIELD`**: Resolves the field index against the current `VSS_SysType` (`Shape` or `Tuple`) and adds `layout.field_offsets[idx]` via `ADDR_OFFSET`.
- **`VSS_MIR_PROJ_INDEX`**: Computes `base + index * layout.stride` via `INDEX_ADDR`, emitting an unsigned bounds check (`index >= count` traps with `HEAP_OUT_OF_BOUNDS`, catching both `index >= count` and negative signed indices).

## Statements

- `mir_builder.c` lowers both `VSS_STMT_SET_FIELD` (e.g. `r.inner.a = 150`) and `VSS_STMT_SET_ITEM` (e.g. `arr item 1 = 99`) into `VSS_MIR_STMT_ASSIGN` with projected target places.
- Reads from projected places use `MEM_LOAD` for scalars or `MEM_COPY` for aggregates.
- Writes to projected places use `MEM_STORE` for scalars or `MEM_COPY` (with source zeroing on non-Copy move) for aggregates.
