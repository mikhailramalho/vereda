# Copy literal spans while expanding inline assembly

The regular expression in `ir::asmText` is anchored at a dollar sign.
Applying it to every suffix made long runs of whitespace expensive in
Linux drivers. Copy all bytes up to the next dollar sign as one span.
Keep the existing parser at that position, including its handling of
double dollars and its one-byte fallback for an unrecognised operand.
The transfer audit still receives the same expanded call targets.

## Driver measurements

Compare 85f2a2aba and this change with LLVM 23.1.6 and RelWithDebInfo.
Use LP64 bitcode from the unreach-call front end for the indicated
driver and rule in SV-Benchmarks eb5dbd4c, directory ldv-linux-4.2-rc1.
Run each row on its own CPU (21, 22, 23 respectively) in the order
base, change, change, base. Keep the input path fixed and hash each
dump before the next run.

```sh
taskset -c "$CPU" perf stat -x , -e instructions:u -- /usr/bin/time -f '%e %M' \
  "$BIN" --unwind 1 --no-unwinding-assertions --entry main --property unreach-call \
  --witness witness.yml --dump-ir-only --dump-dir "$OUT" "$BC"
sha256sum "$OUT/ir.ll"
```

Values are means of the two runs per version. Wall time includes reading
bitcode and writing the dump.

| Driver and rule | IR preparation s | Dump wall s | Billion user instructions | Peak MiB |
|---|---:|---:|---:|---:|
| i915 32_7a | 14.34 → 8.94 | 16.18 → 10.83 | 39.75 → 14.65 | 286 → 283 |
| i915 08_1a | 13.58 → 8.45 | 15.41 → 10.31 | 39.27 → 14.34 | 263 → 264 |
| amdgpu 08_1a | 5.17 → 5.24 | 6.55 → 6.62 | 10.90 → 10.46 | 204 → 204 |

All four SHA-256 hashes matched within each row. Both i915 inputs used
about 63% fewer instructions. The amdgpu wall times overlapped. These
runs measure IR preparation and dumping only. They establish no change
in time to a verdict.

A direct test covers 64 KiB literal spans, integer and global operands,
modifiers, escapes, adjacent operands, malformed and out-of-range
references and a trailing dollar. All 271 tests selected by
`vereda/.*asm|vereda/analysis_ir_deep|vereda/ir_verify` passed.

Follow-up issues: none
