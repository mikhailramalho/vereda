# Multi-way value grouping in `Terms::choose` and `Memory::merge` (2026-12-06)

Inspecting the `k=5` SMT dump of `combinations/Problem05_label40+token_ring.02.cil-1.c` showed
state-machine variables taking 4–7 distinct values across 1,636 `return` paths being represented as
43 KB chains of ~1,635 nested `ite`s (15,261 `ite`s total), because `Walk::merged` and
`Walk::leave` chained pairwise `Memory::ite` calls one arrival at a time.

Added:

- `Terms::choose(ArrayRef<std::pair<Ref, Ref>>)` in `src/encode/terms.{h,cpp}`: given pairwise
  mutually exclusive `(guard, value)` arms whose disjunction holds, groups arms with identical
  values into a single `ite` whose condition is the disjunction of their guards, using the largest
  group as the default `else` arm. When all arm values are distinct, the emitted `ite` order is
  identical to pairwise chaining.
- `Memory::merge(ArrayRef<std::pair<Term, const State *>>)` in `src/memory/memory.{h,cpp}`: when
  all `N >= 3` arms share the same backing arrays (`data`, `prov`, `dead`, `separate`) and stay
  within `known` (`<= MaxChoices` differing bytes per object, passing the `guardStrides` check),
  merges each differing `known` cell in one pass with `Terms::choose`. Otherwise falls back to
  pairwise `Memory::ite`.
- Wired `Walk::merged` and `Walk::leave` in `src/walker/walker.cpp` to use `Memory::merge` and
  `Terms::choose`.

On `Problem05_label40` (`--unwind 5`), `ite`s drop from 15,261 to 1,868 (-88%).

## Side-by-side measurements against `main` (`4abdd3d1`)

Measured on cores `0-15` with `taskset`, comparing `main` and the branch side by side:

| Benchmark | `main` time | Branch time | Delta | `main` peak | Branch peak | Verdict |
|---|---:|---:|---:|---:|---:|---|
| `esbmc-nonz3/33_s3_srvr_blast_04` | 203.00 s | 203.00 s | 0.0% | 1,266 MB | 1,255 MB | FAILED |
| `esbmc/32_floppy` | 121.52 s | 121.02 s | -0.4% | 1,498 MB | 1,484 MB | FAILED |
| `esbmc-unix2/27_exStbFb` | 96.40 s | 97.50 s | +1.1% | 784 MB | 803 MB | FAILED |
| `combinations/Problem05_label40` | 119.72 s | 100.80 s | -15.8% | 812 MB | 660 MB (-18.7%) | FAILED |
| `combinations/Problem05_label41` | 114.71 s | 110.91 s | -3.3% | 824 MB | 663 MB (-19.5%) | FAILED |
| `combinations/Problem05_label44` | 105.51 s | 95.60 s | -9.4% | 768 MB | 666 MB (-13.3%) | FAILED |
| `combinations/Problem05_label47` | 123.02 s | 114.31 s | -7.1% | 849 MB | 650 MB (-23.4%) | FAILED |
| `seq-pthread/cs_fib_longer-1.i` | 95.60 s | 93.99 s | -1.7% | 301 MB | 302 MB | SUCCESSFUL |
| **Total (8 benchmarks)** | **979.48 s** | **937.13 s** | **-4.3%** | — | — | — |

## Not adopted variants

- **Adjacent same-value `Terms::ite` merges (`ite(c, a, ite(d, a, e)) -> ite(c || d, a, e)` and
  `ite(c, ite(d, b, e), b) -> ite(c && !d, e, b)`):** regressed `33_s3_srvr_blast_04` to >240 s
  timeout (vs 196 s on `main`).
- **Grouping `phi` joins in `Walk::block` with `Terms::choose`:** spiked peak memory on
  `esbmc/32_floppy` from 1,446 MB to 1,707 MB (+261 MB) and slowed the combined solve to 172 s.
- **Grouping `Array`-modifying joins in `Memory::merge`:** although it cut `33_s3_srvr_blast_04`
  by ~20% and `cs_fib_longer-1.i` by ~10%, reordering `Array` `ite`s consistently caused
  `esbmc-unix2/27_exStbFb` to time out (>300 s vs 90 s on `main`). Restricting `Memory::merge` to
  joins sharing the same backing arrays avoids all array-reordering regressions while keeping the
  full `Problem05` wins.
