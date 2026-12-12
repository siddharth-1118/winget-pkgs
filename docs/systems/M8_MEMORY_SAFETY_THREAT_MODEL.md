# M8 Memory Safety Threat Model — VSS Systems

| # | Memory-Safety Property | Classification | Mechanism & Evidence |
|---|---|---|---|
| 1 | **Use-after-free** | **Statically Prevented** | `E0320` (scope escape/local return), `E0315` (drop while borrowed), `E0302` (use after drop). |
| 2 | **Use-after-move** | **Statically Prevented** | `ownership.c` (`E0301`) on both direct uses and `*r = val` deref writes; `borrow.c` (`E0313`). |
| 3 | **Use-after-drop** | **Statically Prevented** | `ownership.c` transitions `DROP`ped locals to `VSS_OWN_DROPPED` -> `E0302` on subsequent use. |
| 4 | **Double-free / Double-drop** | **Statically Prevented** | `ownership.c` & `borrow.c` treat `STMT_DROP` as idempotent on `MOVED`/`DROPPED`; `leave`/`skip` emit single-path drops. |
| 5 | **Dangling references** | **Statically Prevented** | `E0320` (scope depth & local return), `E0323` (`where 'b: 'a`), `dropck` (`E0314` for `Guard['a]`). |
| 6 | **Invalid reference lifetime** | **Statically Prevented** | NLL backward liveness + `region_outlives_pairs` DFS (`E0322`, `E0323`). |
| 7 | **Mutable aliasing** | **Statically Prevented** | `borrow.c` (`E0311`) + `ownership.c` (`E0301` on moved `edit` ref). |
| 8 | **Invalid shared aliasing** | **Statically Prevented** | `E0311` (`view` vs `edit`), `E0312` (no write through `view`), `E0314` (no owner write during `view`). |
| 9 | **Uninitialized memory access** | **Statically Prevented** | `VSS_OWN_UNINIT` -> `E0302` (`ownership.c`), `E0313` (`borrow.c`), `E0210` (missing struct literal fields). |
| 10 | **Out-of-bounds array/slice access** | **Statically Prevented (const) / Runtime Checked (dynamic)** | `E0215` in `type_check.c` for constant `[T; N]` indices; `vm.c` `OP_GET_ITEM`/`OP_SET_ITEM` for dynamic indices. |
| 11 | **Invalid pointer dereference** | **Statically Prevented / Unsupported (raw ptrs)** | `*r` requires `VSS_SYS_TYPE_REF` (`E0203`), initialized ref (`E0301`/`E0302`), and valid provenance; raw pointers unsupported in Systems. |
| 12 | **Invalid field projection** | **Statically Prevented** | `type_check.c` (`E0212` unknown field/non-shape) + `vss_borrow_places_conflict`. |
| 13 | **Incorrect ownership transfer** | **Statically Prevented** | `E0301`/`E0303` across assignments, calls, returns; `E0316` forbids moving non-Copy data out of `edit` ref. |
| 14 | **Invalid reference escape** | **Statically Prevented** | `check_scope_escape_for_dst` (`E0320`) across `ASSIGN`, `STRUCT_INIT`, `ARRAY`, `TUPLE`, `OPTION_SOME`, `CALL`, `RETURN`. |
| 15 | **Invalid destruction order** | **Statically Prevented** | `emit_scope_drops` emits reverse declaration-order drops on block exit, `send`, `leave`, and `skip`. |
| 16 | **Unsafe reinitialization** | **Statically Prevented** | Direct write to borrowed owner rejected (`E0314`); reinit of moved owner restores `VSS_OWN_INIT` cleanly. |
| 17 | **Invalid access through calls** | **Statically Prevented** | `TERM_CALL` checks argument aliasing (`E0311`), ownership (`E0301`), and region outlives provenance. |
| 18 | **Deterministic destruction leaks** | **Statically Prevented (MIR) / Runtime Refcounted (VM)** | MIR emits `DROP`+`STORAGE_DEAD` on all CFG exits; actual native destructors (`task drop` MIR lowering) deferred to M9. |
| 19 | **C FFI / Raw pointer boundary** | **Explicitly Outside Static Guarantee** | FFI/native DLL calls are not statically checked by Systems borrow/lifetime analysis. |
