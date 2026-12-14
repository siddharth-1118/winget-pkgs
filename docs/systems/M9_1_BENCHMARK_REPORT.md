# M9.1 Benchmark Report (Split Measurements & Historical Comparison)

## 1. Historical M9 Single-Run Baseline (Preserved)
From M9 (`tests/m9_differential_and_bench.ps1`, `run_bench(200000)` single shot):
- Compile time: `60.99 ms`, Object size: `449 bytes`, Native exec (including cold process startup): `162.63 ms`, VM exec: `74.24 ms`.

## 2. M9.1 Split Benchmark (`tests/m9_1_bench_and_diff.ps1`, 5 Runs Each, `run_bench(500000)`)
- **Workload Output:** `312501000000` (VM == Native)
- **Object Size:** `449 bytes`

| Phase | Median | Min | Max | Notes |
|---|---|---|---|---|
| **1. Frontend + TypeCheck** | `0.164 ms` | `0.133 ms` | `0.172 ms` | Measured via `--timings` inside `vss.exe` |
| **2. MIR + Safety (M5–M8)** | `0.113 ms` | `0.102 ms` | `0.161 ms` | Measured via `--timings` inside `vss.exe` |
| **3. Cranelift + Object Emit** | `556.417 ms` | `320.885 ms` | `1,910.521 ms` | Includes `vss.exe` cold/AV-scanned file I/O |
| **4. MSVC Link (w/ `vcvars64`)** | `14,935.56 ms` | — | — | Dominated by `vcvars64.bat` + `cl.exe` |
| **5. Native Process Startup (`noop`)** | `12.70 ms` | `11.00 ms` | `156.29 ms` | Empty `say 0` binary |
| **6. Native Total (`500k`)** | `14.48 ms` | `13.09 ms` | `428.93 ms` | Cold first run `428.93 ms`, warm median `14.48 ms` |
| **7. Native Steady-State (est.)** | `~1.79 ms` | — | — | `Native total median - Native startup median` |
| **8. VM Total (`500k`)** | `187.30 ms` | `181.51 ms` | `334.08 ms` | Standard VM (`vss.exe run`) |

*Note:* Native code uses `opt_level = "none"` and is intended as a correctness baseline, not an optimization benchmark.
