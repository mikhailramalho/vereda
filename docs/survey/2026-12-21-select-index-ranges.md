# Store index ranges a read cannot use, and younger entailment literals

The LDV task `linux-3.14_complex_emg_linux-alloc-spinlock_drivers-media-pci-bt8xx-bttv` (unreach-call, 64-bit) walks bound 1 in about 3 s, then spends about 240 s walking bound 3 under incremental BMC, where small loops unroll to completion. A profile of that walk put 17% of cycles in `Terms::nodeSlow`, 12% in `Terms::selectValues` and 10% in `Terms::entailsCached`.

## Array read values

The path is `Memory::fromAddress` building its object ite chain, `Terms::ite` asking `given` for each arm, and `assumed`, `decided`, `order` and `srange` asking the range of the loaded address, whose bytes are selects from the byte arrays. `selectValues` walks every store and array choice below the read to collect the values it may give. On this task it is called about 130,000 times, nearly always with a read whose index has no known range in either 64-bit word (the index is a symbolic object and offset), on store chains several hundred arrays deep.

For each store, and each 64-bit word of the index, it built `extract(store index)` and asked its range, even when the read's own word had no range. That range is then unused: the disjointness test and the same-index test both need the read's range. The walk now skips the word when the read's range is absent. This removes the extract terms that nothing else used and their range queries. What the walk collects is unchanged, and so is every range built from it.

## Entailment of a younger literal

`Memory::addressEntails` asks whether the path guard entails each object's containment test, one per exposed object per converted address. `Terms::entails` answers by structure only: the literal is the guard, a conjunct of it, or implied by both sides of a disjunction below it. Each of those is a node inside the guard, and a node is made after its operands (as `youngestDecision` and `given` already rely on). A literal node made after the guard node therefore cannot be in it, and `entails` now answers false at once instead of walking up to 128 guard nodes through `entailsCached`. Most containment tests are built after the guard they are checked against.

## Measurement

Instructions are `perf stat -e instructions:u`, three runs each. For bttv, the binary ran on the task's IR with `--entry main --property unreach-call --unlimited-k-steps --k-step 2 --dump-smt-only` under a 12 GiB address-space cap. Both builds walk bounds 1 and 3, write the bound 1 formula, and run out of memory writing the bound 3 formula, so each count covers the two walks. The two trackers ran through the front end with default flags.

| Input | Main (G instructions) | Change (G instructions) | Bound 3 walk (s) | Peak memory |
|---|---:|---:|---:|---|
| bttv, bounds 1 and 3 | 860.4 / 862.6 / 860.0 | 658.0 / 658.5 / 656.8 | 238–243 vs 174–190 | 5,556–5,560 MB on both |
| `tests/esbmc/32_floppy.c.ll` | 235.43 / 235.42 / 235.50 | 235.43 / 235.46 / 235.45 | | 1,254–1,264 MB on both |
| `tests/esbmc-unix2/27_exStbFb.c.ll` | 6.673 / 6.677 / 6.675 | 6.659 / 6.667 / 6.682 | | 190 MB on both |

The bttv walk drops by 23.5% of its instructions. Both trackers stay at FAILED, with unchanged counts within noise. The bound 1 formula of bttv is byte-identical between the builds, and so are the `--unwind 3 --dump-smt-only` formulas of bttv (14.5 MB) and rtl8180 (3.3 MB).

The rtl8180 task of the same family walks bounds 1 and 3 in under a second, then solves bound 3 for about 150 s. Its bound 5 walk did not finish in 5 minutes on either build, so it has no count here.

On 142 regression tests sampled from `tests/vereda` and `tests/esbmc`, `--dump-smt-only` with each test's flags gave byte-identical formulas. The `condition_literals` unit test now checks that a guard entails older literals inside it, through a conjunction and both sides of a disjunction, and not a literal made after it. The `vereda` CTest label and the guard-mutation check pass.

## Other candidates

- `src/encode/terms.cpp` `selectValues`: the walk is still linear in the depth of the array below each read, and each read of a new array repeats it, so a chain of N stores read after each store costs N² steps. After this change it is still about 55% of the bttv bound-3 walk (`nodeSlow` lookups of each array node, the `seen` set). Caching per array the values a read with an unranged index collects would make it linear, but the values stop at a store with the read's own index term, and the stack order and duplicate count feed `shape`, so an exact cache needs the stores' index set per array. Expected gain: most of the remaining walk on this task.
- `src/encode/terms.cpp` `Terms::ite`: `given` runs on both arms before the memo is consulted, so an ite built again repeats both `given` walks. Returning the memoized node first is not exact, since an ite made under `inAssuming` skipped `given`. Expected gain: unmeasured, `given` self time is 2%.
- `src/memory/memory.cpp` `fromAddress`: every converted address scans all exposed objects (about 1,600 here) and builds two ites per object. Expected gain: the remaining `ite`, `given` and solver term construction, about 15% of the walk.

Follow-up issues: none
