# M10.1 Drop Soundness Report

## Defects Discovered & Fixed

1. **Forward vs Reverse Drop Order (`vss/src/systems/backend.c`)**:
   - `m10_emit_drop_at_ptr` previously iterated arrays and tuple/shape fields in forward index order (`0..n-1`). Fixed to iterate in reverse declaration/construction order (`n-1..0`).
2. **`err_bb` Terminator Overwrite (`vss/src/systems/backend.c`)**:
   - `m10_emit_drop_at_ptr` advances `b.curr_bb` on each `__vss_text_drop` call. Writing the `RETURN` terminator to `b.blocks[b.err_bb]` instead of `b.blocks[b.curr_bb]` previously bypassed cleanup drops on OOM paths. Fixed to terminate `b.blocks[b.curr_bb]`.
3. **Partial Field Moves (`vss/src/systems/ownership.c`)**:
   - Moving a non-`Copy` field out of an owned aggregate (`p.a` of type `Text`) previously did not invalidate `p` or reject the partial move, allowing double-move (`make x = p.a; make y = p.a`) and double-free. Fixed by rejecting non-`Copy` moves out of owned projected places with diagnostic `E0304`.

## Instrumentation Proof

- **Implementation**: `__vss_rt_reset_stats`, `__vss_rt_alloc_count`, `__vss_rt_drop_count` in `tests/vss_native_rt.c`.
- **Tests**: `tests/m10_1_native_verifier.c` proves `alloc_count == drop_count` under both normal execution (empty Text: 1/1, 8KB Text: 1/1, multi-Text aggregate: 8/8, 10-iteration loop + branch move: 10/10, multi-agg ABI: 3/3) and OOM fault injection (0/0, 1/1, 4/4, callee OOM 1/1, `sret` OOM 0/0).
- **Unsupported**: User-defined `task drop` destructors (`E0702`).
