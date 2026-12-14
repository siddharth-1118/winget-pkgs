# M10 Drop and Destruction Semantics

`vss/src/systems/backend.c` lowers `VSS_MIR_STMT_DROP` for all locals whose type has `vss_layout_type_needs_drop(ty) == true` rather than treating `DROP` as a no-op.

## Recursive Drop Lowering

- **`Text`**: Calls `__vss_text_drop(addr)`. Because `__vss_text_drop` checks `cap > 0 && ptr != NULL` and zeroes all fields afterward, dropping a moved-from or already-zeroed `Text` slot is idempotent and safe.
- **Tuples & Shapes**: Recursively emits drop code for each field whose type satisfies `vss_layout_type_needs_drop`, in field order at `base + field_offsets[i]`.
- **Fixed-size Arrays `[T; N]`**: If `T` needs drop, emits drop code for each element `0..N-1` at `base + i * layout.stride`.
- **`Option[T]`**: If `T` needs drop, loads the `u8` tag at offset `0`, branches on `tag != 0`, and drops the payload at `base + field_offsets[1]` only when `Some`.

## Move Zeroing and Control Flow

- Every non-Copy move (`ASSIGN` with `VSS_MIR_OP_MOVE`, aggregate element/field move, `RETURN` move, or `CALL` argument move in `post_call_bb`) zeroes the source slot with `MEM_ZERO`.
- Consequently, branch-dependent moves, early returns (`send`), and nested scope exits execute `VSS_MIR_STMT_DROP` cleanly without double-free or use-after-free, as verified under MSVC AddressSanitizer (`/fsanitize=address`).
