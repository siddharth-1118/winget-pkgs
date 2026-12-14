# M10.1 Benchmark Report

## Methodology Corrections

1. **Separated Phases**: Compilation (`vss.exe compile-native`), MSVC linking (`vcvars64.bat` + `cl.exe`), native process startup (`m10_1_bench_noop.exe`), native total execution, and Standard VM total execution are measured separately.
2. **Repeated Runs & Variability**: 7 runs per execution target, reporting median, min, max, and sample standard deviation (`stdev`).
3. **Output Equality**: Both Systems native (`Shape Acc { sum: i64, cnt: i64 }`) and Standard VM (`s`, `c` locals) execute 500,000 loop iterations accumulating `(sum + i) % 100003` and `cnt`, verifying identical output `500120`.
4. **Workload Differences Documented**: Systems native uses 64-bit integer arithmetic and a `Shape` stack slot (`opt_level = "none"`), whereas the Standard VM executes bytecode with `double` numbers and includes frontend parsing/bytecode compilation inside `vss.exe` wall-clock time. No performance superiority claims are made.

## M10.1 Results (7 Runs, `opt_level = "none"`, Windows x64)

| Metric | Median | Min | Max | Stdev |
| --- | --- | --- | --- | --- |
| Compile (2 modules, `compile-native`) | 54.47 ms | — | — | — |
| MSVC Link (`vcvars64` + `cl.exe`) | 2,817.19 ms | — | — | — |
| Native startup (`noop`) | 10.68 ms | 9.36 ms | 128.41 ms | 44.56 ms |
| Native total (500k iterations) | 13.73 ms | 11.37 ms | 180.20 ms | 63.07 ms |
| Native steady-state (`total - startup`) | 3.05 ms | — | — | — |
| Standard VM total (500k iterations) | 134.17 ms | 128.29 ms | 146.83 ms | 6.18 ms |

## Historical Results Preserved

- **M9.1 / M10 Split Benchmark (5 runs)**: Frontend+TypeCheck median `0.219 ms`, MIR+Safety `0.189 ms`, Cranelift+ObjEmit `3.638 ms`, Native total `13.29 ms` vs VM total `332.12 ms`.
- **M9 Historical Result**: Native `162.63 ms` vs VM `74.24 ms`.
