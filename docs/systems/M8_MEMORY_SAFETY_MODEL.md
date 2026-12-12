# M8 Memory Safety Model — VSS Systems

**Document Status:** Milestone M8 Memory Safety Specification  
**Pipeline:** `Lexer -> Parser -> Type Checker (M4/M8) -> MIR Lowering (M5/M7.1) -> CFG Validation (M8) -> Ownership (M5/M7.1) -> Borrow & NLL & Drop-Check (M6/M7/M7.1/M8)`

---

## 1. Enforcement Layers

VSS Systems enforces memory safety across two complementary layers:

1. **Static Compile-Time Verification (`vss\vss.exe check-systems` and `profile systems` pre-execution check):**
   - **Type & Cast Safety (`type_check.c`, `type.c`):** Prohibits type confusion, invalid explicit casts (`E0204`), missing struct fields (`E0210`), invalid field projections (`E0212`), and statically detectable out-of-bounds or negative constant indices on `[T; N]` arrays (`E0215`).
   - **MIR/CFG Integrity (`mir_cfg.c`, `borrow.c`):** `vss_mir_cfg_validate()` runs on every MIR function before borrow/NLL analysis (`E0400`).
   - **Ownership & Move Semantics (`ownership.c`):** Forward RPO dataflow lattice (`UNINIT`, `INIT`, `MOVED`, `MAYBE_MOVED`, `DROPPED`) prevents use-after-move (`E0301`), use-of-uninit/dropped (`E0302`), non-Copy duplication (`E0303`), and dereference-writes through moved references (`E0301`).
   - **Borrowing, NLL & Lifetimes (`borrow.c`):** Enforces shared `view` / exclusive `edit` aliasing (`E0311`), immutability (`E0312`), no move-out of `edit` references (`E0316`), owner mutation/move/drop restrictions (`E0314`/`E0315`), scope escape / local ref return (`E0320`), `'a` outlives constraints (`E0322`/`E0323`), and `dropck`.

2. **Runtime Verification (`vm.c`, `object.c`, `builtins.c`):**
   - **Dynamic Array/Slice/Buffer Bounds (`vm.c:993-1039`, `vm.c:1245-1285`):** `VSS_OP_GET_ITEM` and `VSS_OP_SET_ITEM` validate finite integer indices and bounds against `count`/`size`/`length`, raising a runtime error on out-of-bounds access.
   - **Reference-Counted Runtime Values (`value.c`, `object.c`):** Standard VM values are reference-counted; deterministic Systems `DROP` / `STORAGE_DEAD` semantics are verified statically on MIR/CFG prior to VM execution.

---

## 2. Runtime & FFI Boundary Classification

| Boundary | Classification | Enforcement / Rule |
|---|---|---|
| `profile systems` core (`make`/`keep`, `view`/`edit`, `shape`, `when`/`during`, `[T; N]`) | **Statically Verified + Runtime Bounds** | Full M3–M8 static pipeline + VM runtime bounds checks |
| Dynamic `Slice[T]` / dynamic `[T; N]` index | **Runtime Checked** | `vm.c` bounds check on `OP_GET_ITEM`/`OP_SET_ITEM` (note: negative runtime index wraps in Standard VM) |
| C FFI (`ffi_*` / `test_bridge_ffi` / native DLL calls) | **Outside Static Guarantee (Unsafe Boundary)** | Not verified by Systems borrow/lifetime checker; requires explicit unsafe boundary in future M9+ |
| `SecretBuffer` / PQC / Crypto buffers | **Runtime Checked** | `vm.c` forbids indexed read/write on `SecretBuffer` at runtime |
| Standard (non-`profile systems`) code | **Legacy Dynamic / GC-Refcounted** | Bypasses Systems static checker; preserves M1–M2 Standard behavior |
