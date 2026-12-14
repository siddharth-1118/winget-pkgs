# M11.1 Send & Sync Audit

## Audited Implementation
- `vss/src/systems/type.c` (`type_is_send_depth`, `type_is_sync_depth`, `vss_sys_type_contains_ref`)
- `vss/src/systems/type_check.c` (`thread_spawn`, `sync_shared_new`, `mutex_new`, `channel_send`)

## Adversarial Cases Verified (`tests/c_systems_m11_1_audit_tests.c`)
- Nested tuple `(Shared[i64], i64)` across `thread_spawn` -> rejected `E0601`.
- Fixed array `[Shared[i64]; 2]` across `thread_spawn` -> rejected `E0601`.
- Shape `Wrap { s: Shared[i64] }` across `thread_spawn` -> rejected `E0601`.
- Nested non-`'static` reference `(view i64, i64)` across `thread_spawn` -> rejected `E0601`.
- `SyncShared[view i64]` (`sync_shared_new(view v)`) -> rejected `E0601`.
- `Mutex[view i64]` (`mutex_new(view v)`) -> rejected `E0601`.
- `GenericParam` (`T`) and `Slice[i64]` -> `!Send` and `!Sync`.
- Cyclic/deeply-nested type guard (`depth > 64`) -> conservatively returns `false`.
