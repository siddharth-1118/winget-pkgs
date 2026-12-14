# M10 Aggregate Lowering

Aggregate lowering in `vss/src/systems/backend.c` translates MIR aggregate rvalues and stack locals into Cranelift `StackSlot` allocations and explicit memory instructions via the C-to-Rust bridge (`LOCAL_ADDR`, `MEM_LOAD`, `MEM_STORE`, `MEM_COPY`, `MEM_ZERO`, `ADDR_OFFSET`, `INDEX_ADDR`).

## Lowered Aggregate Constructs

- **Tuples (`VSS_MIR_RVAL_TUPLE_INIT`)**: Each element is materialized into its `field_offsets[i]` inside the destination `StackSlot`. Non-Copy elements are copied into the destination slot and the source local slot is zeroed (`MEM_ZERO`) to prevent double-drop.
- **Fixed-size Arrays (`VSS_MIR_RVAL_ARRAY_INIT`)**: Each element `i` is materialized at `i * layout.stride` inside the destination `StackSlot`. Dynamic indexing uses `INDEX_ADDR` with an `UnsignedGreaterThanOrEqual` bounds check against `array.count`, trapping via `TrapCode::HEAP_OUT_OF_BOUNDS` on out-of-bounds or negative indices.
- **Shapes (`VSS_MIR_RVAL_STRUCT_INIT`)**: `mir_builder.c` normalizes `VSS_EXPR_STRUCT_LITERAL` key order into `shape.fields` declaration order before ownership/borrow checking. `backend.c` stores each field at `layout.field_offsets[f]`.
- **Unit-Variant Choices (`VSS_STMT_CHOICES`)**: `mir_builder.c` lowers `ChoicesType.Variant` expressions to `I32` discriminant constants (`0..variant_count-1`).
- **`Option[T]` (`Some(x)`)**: Stores `tag = 1` (`I8`) at offset `0` and materializes payload `x` at `field_offsets[1]`.
- **Unsupported Aggregates**: `Slice[T]`, `Result[T, E]`, and `None` / payload-carrying `Choices` / `match` statements remain explicitly rejected with diagnostic `E0701` (or frontend diagnostics where not yet lowered in MIR).
