# M9 Type Mapping (VSS Systems -> Cranelift IR)

| VSS Systems Type | `VssClType` | Cranelift IR Type | Notes |
|---|---|---|---|
| `Empty` / `Unit` | `VSS_CL_TYPE_UNIT` | *(omitted)* | Zero-sized unit return/param |
| `Bool` | `VSS_CL_TYPE_BOOL` | `I8` | Normalized `0` / `1` |
| `i8` | `VSS_CL_TYPE_I8` | `I8` | Signed 8-bit integer |
| `i16` | `VSS_CL_TYPE_I16` | `I16` | Signed 16-bit integer |
| `i32` | `VSS_CL_TYPE_I32` | `I32` | Signed 32-bit integer |
| `i64` / `isize` | `VSS_CL_TYPE_I64` | `I64` | Signed 64-bit integer |
| `u8` | `VSS_CL_TYPE_U8` | `I8` | Unsigned 8-bit integer |
| `u16` | `VSS_CL_TYPE_U16` | `I16` | Unsigned 16-bit integer |
| `u32` | `VSS_CL_TYPE_U32` | `I32` | Unsigned 32-bit integer |
| `u64` / `usize` | `VSS_CL_TYPE_U64` | `I64` | Unsigned 64-bit integer |
| `f32` | `VSS_CL_TYPE_F32` | `F32` | IEEE-754 single precision |
| `f64` | `VSS_CL_TYPE_F64` | `F64` | IEEE-754 double precision |
| `view T` / `edit T` *(scalar `T`)* | `VSS_CL_TYPE_PTR` | `isa.pointer_type()` (`I64`) | Address of `StackSlot` |
| `Text`, `Shape`, `Choices`, `[T; N]`, `Slice[T]`, `Tuple`, `Option`, `Result` | — | **Unsupported (`E0701`)** | Deferred to M10 |
