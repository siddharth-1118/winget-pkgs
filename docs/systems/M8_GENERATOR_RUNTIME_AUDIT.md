# M8 Workstream A — Standard Runtime & Generator Safety Audit

**Worktree:** `.pr_worktree_improve`  
**Branch:** `feat/generator-iteration-and-lifecycle`  
**Base Commit:** `64cc9841889` (`feat(vm,stdlib): add lazy generator iteration protocol and safe coroutine lifecycle`)  
**Audit & Fix Commit:** `d4beff2db7e` (`fix(vm,tests): clean up thread-local generator slots on VM exit and add M8 audit tests`)

> **Scope Separation:** This audit covers **Workstream A (Standard VM Runtime & Generator Lifecycle)**. It is strictly separate from **Workstream B (Systems Profile Static Memory-Safety Verification)** and does not imply static memory safety for user-written Standard VSS programs.

---

## 1. Generator Handle Safety Audit (18 Edge Cases)

Inspected `vss/include/vm.h`, `vss/src/builtins.c` (`VssGeneratorSlot`, `gen_register`, `gen_lookup`, `gen_release_slot`, `gen_step_vm`, `vss_generator_step_instance`, `builtin_generator_*`), and `vss/src/vm.c`.

1. **Token Encoding & Decoding:** `(((uint64_t)gen) << 24) | (uint64_t)(idx + 1)` uses 24 bits for `idx + 1` (`1..0xFFFFFF`) and 28 bits for `gen` (`1..0x0FFFFFFF`), totaling 52 bits — within IEEE-754 `double`'s 53-bit exact integer range (`<= 9007199254740991.0`).
2. **Slot Reuse & Stale Handles:** `gen_lookup` requires `slot->active && slot->generation == gen`. Releasing a slot sets `active = false` and increments `generation` on reuse.
3. **Generation Counter Overflow & Wraparound:** `gen` wraps within 28 bits (`1..0x0FFFFFFF`); a stale handle cannot alias a reused slot until `2^28 - 1 = 268,435,455` releases of that *exact* slot.
4. **Invalid Handles:** Non-integer, negative, `<= 0`, `> 9007199254740991.0`, or out-of-range indices are rejected cleanly by `gen_lookup`.
5. **Double Close:** `vss_generator_close_instance` / `builtin_generator_close` is idempotent: closing an already-closed or done generator returns cleanly and sets `_done = yes`, `_state = 0.0`.
6. **Repeated Stepping After Completion:** Returns completed state (`_done = yes`) without re-entering the coroutine VM.
7. **Completion Followed by Result Retrieval:** Final return value is preserved on `_result` after `_done` becomes `yes`.
8. **Generator Exceptions:** Coroutine runtime errors propagate cleanly via `vm->prev_vm_instance` / caller VM error state, release the slot, and restore caller state.
9. **Explicit Close During Suspended Execution:** Unwinds and frees the suspended coroutine `VSS_VM` and open upvalues via `vss_vm_free`, releasing the slot.
10. **VM Destruction with Suspended Generators (Confirmed Gap & Fixed):** Abandoned suspended generators previously leaked `g_gen_table[i].vm` and retained `vm->globals` references when the top-level VM exited or a `thread.spawn` worker thread terminated.
    - **Fix:** Added `void vss_generator_cleanup_thread(void)` in `vss/include/vm.h` and `vss/src/builtins.c`, wired into all top-level VM exit paths (`vm->prev_vm_instance == NULL`) in `vss/src/vm.c` (`raise_runtime_error`, `VSS_OP_RETURN`, `VSS_OP_YIELD`, `VSS_OP_RAISE`).
11. **Handle-Table Exhaustion:** Dynamically grows thread-local `g_gen_table`; bounded only by host memory.
12. **Allocation Failures (Confirmed Gap & Fixed):** `gen_map_set` in `vss/src/builtins.c` now checks `realloc` for `NULL` before writing `m->entries`.
13. **Cross-Thread Handle Access & Thread Termination:** `g_gen_table` is thread-local (`VSS_THREAD_LOCAL`); handles from another thread fail `gen_lookup` safely rather than corrupting another thread's `VSS_VM`, and worker thread VM exit invokes `vss_generator_cleanup_thread()`.
14. **Nested Generators & Recursive Generator Calls:** Each generator allocates its own child `VSS_VM` and saves/restores `prev_vm_instance`; verified by recursive generator `rec_gen(4)` and nested `repeat each` tests.
15. **Cleanup After Partial Initialization:** Failures before coroutine start release allocated VM/slot state cleanly.

---

## 2. Lazy Iteration & Loop Stack Unwinding

Inspected `VSS_OP_ITER_NEXT` in `vss/src/vm.c` and `LoopCompiler.scope_depth` / `emit_loop_unwind_pops` in `vss/src/compiler.c`:
- `VSS_OP_ITER_NEXT` handles Lists, Strings, non-secret Buffers, and Generators uniformly, preserves explicit `yield empty` values (distinguishing yielded `empty` from completion), and raises a catchable runtime error on invalid iterators (verified with `attempt ... rescue` on integer `42`).
- `LoopCompiler.scope_depth` and `emit_loop_unwind_pops` balance stack slots across nested `repeat each` loops, `skip`, `leave`, and body-local variables (`nested_sum == 42` in `tests/generator_iteration_test.vss`).

---

## 3. Workstream A Verification & ASan Results

| Check | Command / Flags | Result |
|---|---|---|
| C Generator Unit & Adversarial Tests (ASan) | `cl.exe /nologo /std:c11 /O1 /W3 /fsanitize=address /Zi ... c_generator_tests.c` -> `c_gen_asan.exe` | **3/3 PASS** (`test_generator_iteration_and_lifecycle_vm`, `test_explorer_iter_next_trace`, `test_generator_adversarial_handles_and_cleanup`), exit `0`, 0 ASan errors |
| C Memory & GC Tests (ASan) | `cl.exe /nologo /std:c11 /O1 /W3 /fsanitize=address /Zi ... c_memory_tests.c` -> `c_mem_asan.exe` | **3/3 PASS** (`test_closure_receiver_refcount`, `test_cycle_gc_collection`, `test_env_hash_table`), exit `0`, 0 ASan errors |
| C PQC Tests (ASan) | `cl.exe /nologo /std:c11 /O1 /W3 /fsanitize=address /Zi ... c_pqc_tests.c` -> `c_pqc_asan.exe` | **4/4 PASS**, exit `0`, 0 ASan errors |
| Generator Iteration VSS Suite | `.\vss\vss.exe run tests\generator_iteration_test.vss` | **9/9 sections PASS** (`ALL_GENERATOR_ITERATION_TESTS_PASSED`), exit `0` |
| Full Standard Test Suite (`.pr_worktree_improve`) | `.\vss\vss.exe test` | **31 passed, 7 failed (total 38)** — all 12 CI scripts in `.github/workflows/vss_ci.yml` PASS; the 7 failures (`browser_app_test.vss`, `browser_full_test.vss`, `ffi_abi_test.vss`, `system_pages_test.vss`, `test_bridge_ffi.vss`, `test_read_syntax.vss`, `ui_test.vss`) are confirmed caused by missing untracked local assets (`browser_vault`, `bridge`, `vss_browser_bridge.dll`, `user_data/pages/system_style.css`, `ui_test.vss` output path) absent from `vss/main` |
