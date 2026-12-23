# Reuse function scans in pointer analysis and diagnostics

The existing pass over stores now collects eligible pointer initializers in
function order. Each header still checks dominance. Predicate counts and
pointer proposals use the same dominator tree and loop info.

Andersen keeps one entry for consecutive equal widths on a given pointer
and effect. New targets still replay each retained effect. Unknown offsets
and zero fills keep their separate handling. Checking the last width avoids
a linear search through distinct widths on every registration.

The VLA diagnostic fallback depends only on the function. A trap's own
location and the bound's location still take priority.

Three paired Release runs against 76baac707 gave the following medians.
These stress individual passes, so whole-program gains depend on the input.

| Probe | Main | Change |
|---|---:|---:|
| Candidate discovery for 2,500 successive pointer PHI loops | 150 ms | 38 ms |
| Five points-to builds with 12,500 i32 writes to a select of 60 globals | 111 ms | 4.76 ms |
| IR preparation for 2,500 VLA traps without source locations | 176 ms | 34 ms |

Both candidate runs produced 2,500 proposals. All pointer graphs were
valid. The prepared IR matched after removing the timing line. The local
induction, VLA, pointer and sanitizer selection passed 1,959 tests with
49 skips, including repeated byte effects at both widths.

Follow-up issues: none.
