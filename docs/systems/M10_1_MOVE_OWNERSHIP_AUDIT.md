# M10.1 Move & Ownership Audit

## Audited Paths

- **Local-to-local moves**: `MEM_COPY` + `MEM_ZERO` on source slot (`backend.c`).
- **Aggregate element/field initialization**: `m10_store_mir_operand_to_addr` copies value to destination offset and zeroes source slot only after `m10_lower_operand` succeeds.
- **Function argument & return moves**: Caller zeroes moved non-`Copy` aggregate argument slots in `post_call_bb` after call returns; `RETURN` copies into `*sret` and zeroes source slot.
- **Projected moves**:
  - Moving non-`Copy` values out of `view`/`edit` references is rejected by `borrow.c` (`E0316`).
  - Moving non-`Copy` values out of owned aggregate projections (`p.a`, `arr item i` for `Text`) is now rejected by `ownership.c` (`E0304`).
- **Loop & branch ownership**: Verified via 10-iteration loop with conditional branch move (`m10_1_branch_and_loop(10)`) achieving `alloc_count == 10 && drop_count == 10`.
