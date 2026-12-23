# Share interval values across guard maps

The LP64 ldv-challenges stv090x task creates many external pointers.
Converting each address scans exposed objects and builds choices. The
arms are simplified under the corresponding guard. On 434491e48 a
sampled jemalloc profile at 42 seconds attributed 2,327 MiB of 3,838
MiB live heap to Terms::given, overlapping 3,113 MiB in fromAddress.

Keep a single copy of each distinct Bounds in a pool. A guard map
stores pointers into it. Equality includes both signed and unsigned
limits and all exclusions. References survive unordered_set rehashing.
Discard the pool with the maps when global bounds change or the walk
tables are released. A value with no operations that consult contextual
bounds can skip collecting the guard facts entirely. This leaves the
address scan and alias rules intact. Unique intervals can now cost
an extra allocation and hash lookup.

## Comparison on 4873ac35f

I used the same LP64 bitcode with the unreach-call wrapper options,
incremental BMC, k-induction, unlimited k steps and k step 2. I sampled
the process at the first indirect-call warning at stv090x_init line
15151, polling every 20 ms on separate sequential runs.

| At the warning | Main | Shared bounds |
| --- | ---: | ---: |
| Wall seconds | 39.85 | 31.64 |
| CPU seconds | 39.62 | 31.47 |
| RSS MiB | 3565 | 1276 |

The longer runs used an 8 GiB address space limit. At 97 seconds RSS
was 7.46 GiB on main and 3.77 GiB on the patch. Main exhausted the
limit at 98.5 seconds. The patch reached an additional warning in
stv090x_algo at line 11902 and exhausted the limit after 136.9 seconds.
Both were still walking the first base bound. Neither reached the
solver or returned a verdict.

At both pointer widths the address_recovery, address_unsigned_distance
and ite_arms_given_once tests gave byte-identical SMT-LIB dumps with
--unwind 4 --dump-smt-too and the same ten successes and six failures.
The focused regression selection passed 189 tests including a rerun
after building given_open_query. Two tests skipped. The bounds unit
test now revisits a guard after inserting 512 distinct exclusions.

Follow-up issues: none
