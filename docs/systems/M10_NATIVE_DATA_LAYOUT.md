# M10 Native Data Layout

This document specifies the target-aware native data layout implemented in `vss/include/systems/layout.h` and `vss/src/systems/layout.c` (`vss_layout_compute`, `vss_layout_free`, `vss_layout_type_needs_drop`, `vss_layout_align_up`).

## Scalar and Reference Primitives

| VSS Type | Size (bytes) | Alignment (bytes) | Cranelift Representation | `needs_drop` |
| --- | --- | --- | --- | --- |
| `void` / `unit` | 0 | 1 | none | `false` |
| `bool` | 1 | 1 | `I8` | `false` |
| `i8` / `u8` | 1 | 1 | `I8` | `false` |
| `i16` / `u16` | 2 | 2 | `I16` | `false` |
| `i32` / `u32` | 4 | 4 | `I32` | `false` |
| `i64` / `u64` | 8 | 8 | `I64` | `false` |
| `f32` | 4 | 4 | `F32` | `false` |
| `f64` | 8 | 8 | `F64` | `false` |
| `view T` / `edit T` | `ptr_bytes` (8 on x86_64) | `ptr_bytes` (8) | `I64` | `false` |
| `Choices` (unit variants) | 4 | 4 | `I32` discriminant | `false` |

## Aggregate Types

1. **`Text`**: `{ uint8_t *ptr; uint64_t len; uint64_t cap; }`
   - Size: `24` bytes, Alignment: `8` bytes (on 64-bit targets).
   - Field offsets: `ptr = 0`, `len = 8`, `cap = 16`.
   - `needs_drop`: `true`.
2. **Tuples `(T0, T1, ..., Tn-1)`**:
   - Declaration-order sequential layout with per-field alignment padding (`vss_layout_align_up`) and tail padding to `max_align`.
   - Verified example `(i8, i64, i16)`: offsets `[0, 8, 16]`, size `24`, align `8`.
   - `needs_drop`: `true` if any element type has `needs_drop`.
3. **Fixed-size Arrays `[T; N]`**:
   - `stride = vss_layout_align_up(elem.size, elem.align)`
   - `size = stride * N`, `align = elem.align` (minimum 1).
   - Verified example `[(i8, i64); 3]`: element size `16`, align `8`, stride `16`, total size `48`.
   - `needs_drop`: `true` if `T` has `needs_drop`.
4. **Shapes (`shape Name ... finish`)**:
   - Declaration-order layout of `shape.fields[0..field_count-1]` regardless of literal initialization key order (`mir_builder.c` reorders `VSS_MIR_RVAL_STRUCT_INIT` operands into declaration order).
   - `needs_drop`: `true` if any field type has `needs_drop`.
5. **`Option[T]` (`VSS_SYS_TYPE_GENERIC_APP` over `Option`)**:
   - Layout: `{ u8 tag; <padding>; T payload; }`
   - `field_offsets[0] = 0` (`tag`: `0 = None`, `1 = Some`), `field_offsets[1] = vss_layout_align_up(1, inner.align)`.
   - Total size: `vss_layout_align_up(payload_off + inner.size, max_align)`.
   - Verified example `Option[Text]`: `tag = 0`, `payload = 8`, size `32`, align `8`, `needs_drop = true`.
