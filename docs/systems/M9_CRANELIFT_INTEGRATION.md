# M9 Cranelift Integration & C ABI Design

**Cranelift Version:** `0.138.1` (`cranelift-codegen`, `cranelift-frontend`, `cranelift-module`, `cranelift-object`, `target-lexicon 0.13.6`)  
**Rust Toolchain:** `rustc 1.100.1` / `cargo 1.100.1` (`x86_64-pc-windows-msvc`)

---

## 1. Integration Strategy

The VSS compiler remains written in **C11**. Cranelift is integrated via an isolated Rust `staticlib` crate (`vss/cranelift_bridge/`, producing `vss_cranelift_bridge.lib`) linked directly into `vss.exe`.

### Trade-offs
- **Pros:** Preserves the C11 compiler and VM intact; avoids rewriting frontend/safety passes in Rust; static linking yields a single `vss.exe` without runtime DLL search issues.
- **Cons:** Requires `cargo` + `rustc` to rebuild `vss_cranelift_bridge.lib` when bridge code changes, and links Rust `std` system libraries (`ws2_32.lib`, `userenv.lib`, `ntdll.lib`, `bcrypt.lib`, `advapi32.lib`, `synchronization.lib` on Windows).

---

## 2. C ABI Boundary (`vss/include/systems/cranelift_bridge.h`)

No Rust-internal structs, enums, slices, or `Result` types cross the FFI boundary. All MIR data is passed via `#[repr(C)]` POD descriptors (`VssClFunction`, `VssClBlock`, `VssClStmt`, `VssClTerm`, `VssClOperand`, `VssClLocal`).

### Memory Ownership Rules
- **Caller (C):** Owns all input descriptor arrays and C strings for the duration of each call.
- **Callee (Rust):** Owns the opaque `VssClContext *` returned by `vss_cl_context_create()` and freed via `vss_cl_context_destroy()`.
- **Errors:** Returned as heap-allocated `char *` via `out_err` and freed by C via `vss_cl_free_string()`.

---

## 3. Calling Convention & Targets

- **Windows x64 (`x86_64-pc-windows-msvc`):** `WindowsFastcall` (`isa.default_call_conv()`), COFF `.obj` emission.
- **Linux x64 (`x86_64-unknown-linux-gnu`):** `SystemV`, ELF `.o` emission (`is_pic = true`).
- **macOS (`x86_64-apple-darwin`, `aarch64-apple-darwin`):** Mach-O `.o` emission (`is_pic = true`).

---

## 4. Build Instructions

```powershell
# 1. Build the Rust Cranelift staticlib bridge
cd vss\cranelift_bridge
cargo build --release

# 2. Build vss.exe with MSVC
cd ..
nmake /f Makefile.win
```

### CLI Usage
```powershell
vss\vss.exe target-info
vss\vss.exe compile-native <file.vss> [-o <out.obj>] [--target <triple>] [--backend cranelift] [--verbose] [--force]
```
