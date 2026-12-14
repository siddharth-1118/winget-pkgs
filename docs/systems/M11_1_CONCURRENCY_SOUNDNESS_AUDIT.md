# M11.1 Concurrency Soundness Audit

## Audit Verdict: **PASS** (within documented M11/M11.1 scope)

Every confirmed concurrency, OOM-cleanup, and production-integration defect discovered during the M11.1 audit was remediated and verified with regression tests under MSVC ASan and Linux GCC ThreadSanitizer (TSan).

## Discovered Defects & Remediations

| ID | Severity | Source Location | Root Cause | Remediation & Verification |
| --- | --- | --- | --- | --- |
| **AUD-01** | **High** | `tests/vss_native_rt.c` / `vss/Makefile.win` | Production native runtime lived only in `tests/`; `vss.exe compile-native` users had no linkable runtime library. | Extracted runtime to `vss/runtime/vss_native_rt.c` (Win64 + POSIX `pthread`), built `vss/runtime/vss_native_rt.lib` in `Makefile.win`; verified `vss.exe compile-native` + `vss_native_rt.lib` end-to-end (`42`). |
| **AUD-02** | **High** | `vss/src/systems/backend.c` (`shared_new` / `sync_shared_new` / `mutex_new`) | Moved non-`Copy` `args[0]` (`Text`) was zeroed unconditionally *before* checking `__vss_rt_has_error()`, leaking `args[0]` on OOM. | Checked `__vss_rt_has_error()` -> `err_bb` *before* zeroing `args[0]`. Verified in `m11_1_sync_shared_oom_text` (`alloc=1, drop=1`). |
| **AUD-03** | **High** | `vss/runtime/vss_native_rt.c` (`__vss_channel_send`) | Sending moved `Text` (especially literal temporaries) to a closed channel returned `0` without dropping/zeroing `val_ptr`, leaking `Text`. | When `ch->closed && ch->is_text`, `__vss_channel_send` drops & zeroes `val_ptr`. Verified in `m11_1_closed_channel_text` (`alloc=1, drop=1`). |
| **AUD-04** | **Medium** | `vss/src/systems/type_check.c` (`sync_shared_new`, `mutex_new`) | Allowed storing `view T` (`Send + Sync` when `T: Sync`) inside `SyncShared`/`Mutex` without checking `vss_sys_type_contains_ref`. | Rejected `vss_sys_type_contains_ref(inner)` with `E0601`. Verified in `c_systems_m11_1_audit_tests.c`. |
| **AUD-05** | **Medium** | `vss/runtime/vss_native_rt.c` (`__vss_sync_shared_clone`, `__vss_shared_drop`) | Unchecked `InterlockedIncrement64` could overflow or resurrect dead refcount `0`. | Added CAS loop checking `cur <= 0 || cur >= INT64_MAX - 1` and `b->rc == 0` underflow guard. |
| **AUD-06** | **Medium** | `vss/src/systems/backend.c` (`m10_materialize_text_lit`, `m11_finish_call_bb`, `sync_shared_new`) | `m10_get_err_bb` could `realloc(b->blocks)` after `M10Block *chk/cur` was taken, leaving an unterminated block (`jump block0`). | Evaluated `m10_get_err_bb(b)` before taking `M10Block *` pointers. |
| **AUD-07** | **Low** | `vss/src/systems/type.c` (`vss_sys_type_is_send`, `vss_sys_type_is_sync`) | Unbounded recursion on hypothetical cyclic type graphs. | Added `depth > 64` recursion guard (`type_is_send_depth` / `type_is_sync_depth`). |
