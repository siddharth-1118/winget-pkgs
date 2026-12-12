# M8 Memory Safety Threat Model — VSS Systems

| # | Memory-Safety Property | Classification | Mechanism & Evidence |
|---|---|---|---|
| 1 | **Use-after-free** | **Statically Prevented** | `E0320` (scope escape/local return), `E0315` (drop while borrowed), `E0302` (use after drop). |
| 2 | **Use-after-move** | **Statically Prevented** | `ownership.c` (`E0301`) on both direct uses and `*r = val` deref writes; `borrow.c` (`E0313`). |
| 3 | **Use-after-drop** | **Statically Prevented** | `ownership.c` transitions `DROP`ped locals to `VSS_OWN_DROPPED` -> `E0302` on subsequent use. |
| 4 | **Double-free** | **Statically Prevented (MIR) / Runtime Refcounted (VM)** | MIR tracks `VSS_OWN_MOVED` / `VSS_OWN_DROPPED` so `STMT_DROP` is idempotent; Standard VM runtime uses refcounting/cycle GC. |
| 5 | **Double-drop** | **Statically Prevented** | `ownership.c` & `borrow.c` treat `STMT_DROP` as idempotent on `MOVED`/`DROPPED`; `leave`/`skip` emit single-path drops. |
| 6 | **Dangling references** | **Statically Prevented** | `E0320` (scope depth & local return), `E0323` (`where 'b: 'a`), `dropck` (`E0314` for `Guard['a]`). |
| 7 | **Invalid reference lifetime** | **Statically Prevented** | NLL backward liveness + `region_outlives_pairs` DFS (`E0322`, `E0323`). |
| 8 | **Mutable aliasing** | **Statically Prevented** | `borrow.c` (`E0311`, `E0314`) + `ownership.c` (`E0301` on moved `edit` ref). |
| 9 | **Uninitialized memory** | **Statically Prevented** | `VSS_OWN_UNINIT` -> `E0302` (`ownership.c`), `E0313` (`borrow.c`), `E0210` (missing struct literal fields). |
| 10 | **Array and slice out-of-bounds access** | **Statically Prevented (const) / Runtime Checked (dynamic)** | `E0215` in `type_check.c` for constant `[T; N]` indices (including negative); `vm.c` `OP_GET_ITEM`/`OP_SET_ITEM` for dynamic indices. |
| 11 | **Invalid pointer dereference** | **Statically Prevented (refs) / Unsupported (raw ptrs)** | `*r` requires `VSS_SYS_TYPE_REF` (`E0203`), initialized ref (`E0301`/`E0302`), and valid provenance; raw pointers are unsupported in Systems. |
| 12 | **Invalid field projection** | **Statically Prevented** | `type_check.c` (`E0212` unknown field/non-shape) + `vss_borrow_places_conflict` + `mir_builder.c` projection type resolution. |
| 13 | **Incorrect ownership transfer** | **Statically Prevented** | `E0301`/`E0303` across assignments, calls, returns; `E0316` forbids moving non-Copy data or fields out of `edit` ref (`*r`, `r.field`, `(*r).field`, `**rr`). |
| 14 | **Invalid destruction order** | **Statically Prevented** | `emit_scope_drops` emits reverse declaration-order drops on block exit, `send`, `leave`, and `skip`. |
| 15 | **Partial initialization** | **Statically Prevented** | `type_check.c` (`E0210`) requires all fields in `Shape` literals; MIR locals require full assignment before use (`VSS_OWN_UNINIT`). |
| 16 | **Partial moves** | **Statically Prevented (borrowed refs) / Not Guaranteed (owned fields)** | Moving non-Copy fields out of `edit`/`view` refs is rejected (`E0316`/`E0312`); however, `ownership.c` tracks `states[lid]` per-local (`proj_count == 0`) rather than per-field bitmasks on owned structs. |
| 17 | **Invalid reference escape** | **Statically Prevented** | `check_scope_escape_for_dst` (`E0320`) across `ASSIGN`, `STRUCT_INIT`, `ARRAY`, `TUPLE`, `OPTION_SOME`, `CALL`, `RETURN`. |
| 18 | **Function-call ownership violations** | **Statically Prevented** | `TERM_CALL` checks argument aliasing (`E0311`), move-after-move (`E0301`), and region outlives provenance (`E0323`). |
| 19 | **Invalid FFI boundaries** | **Explicitly Unsafe / Outside Static Guarantee** | C FFI calls (`ffi_*`) and native DLL bridges are not statically verified by Systems borrow/lifetime analysis. |
| 20 | **Integer overflow affecting memory access** | **Not Statically Prevented / Runtime Checked** | Systems performs no static integer-overflow proof for index arithmetic; dynamic bounds rely on VM runtime checks. |
