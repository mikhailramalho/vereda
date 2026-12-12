# Global updates across calls and byte stores (#1204)

## What the step was missing

I screened the four loop directories from the December 8 survey for C inputs
with a file-scope-looking scalar declaration and an unreach-call YAML entry.
This gave 45 tasks. The filter includes read-only bounds and reducer
temporaries. In particular, the sumt4 through sumt9 programs have a global
SIZE, but the competing increments are on local counters. The Apache and
SpamAssassin reducers have global return slots or temporaries. I found no
timeout in this sample that I could attribute to a missing additive global
recurrence. Main already proves loopv1, loopv3, vnew2 and iftelse.

I therefore reduced the four missing relations to separate loops. At an
arbitrary header, for example, i = 0 and g = 1 can immediately exit the
pointer-update loop and violate g = 3*i. No reachable prefix has that pair.
Main leaves all four safe programs UNKNOWN through k = 4 at both widths.
The variable-trip case already gets a congruence inside the callee, but
the outer header has no such hypothesis. In the caller case the two
direct loop calls are expanded. Initializing in a separate function keeps
the stores outside the loop function, so both copies get an incorrect
zero-start proposal. Passing through another shared wrapper instead hit
the separate single-entry audit. This change leaves that audit alone.

## Checked proposals

The recurrence producer binds pointer arguments to integer globals and
constant byte offsets along direct calls. It compares both address components
at the load and store and counts writes per object, including writes through
different formals. The existing recursion and multiple-store exclusions remain.

Let w be the cell width. For an update by d to b bits beginning at bit p,
the whole cell advances by d times 2^p modulo 2^(p+b). The lower p bits
stay fixed. The target byte order determines p. Project the affine equality
by multiplying both sides by 2^(w-p-b) in w-bit arithmetic. For two sliced
cells use the smaller common modulus. In the low-byte regression the second
increment takes 255 to zero, so carrying into the next byte would be wrong.

When the execution count is unknown, every possible sum of updates remains
divisible by gcd(step, 2^w), including zero updates. Propose just that
congruence at the caller. An odd stride supplies no information. This does
not assume a fixed number of iterations or remove any unwinding obligation.

A full-width dominating load can supply the symbolic starting value for the
same loop called with different initial memory. The original initializer or
dominating store is still tried. Intervening writes can invalidate a snapshot.
All proposals use the existing entry and preservation checks over the actual
memory transition. No new alias or trip-count assumption enters the walker.

## Results

The existing kinduction_nested_counter_callee_safe regression needs exactly
this outer parity fact. Its inner loop advances j by one or two and the
global by two. Both widths move from a k = 5 proof on main to a k = 1
proof, so the regression now requires the earlier proof.

Using LLVM 23, the YAML data models, unreach-call and k-induction through
k = 4, main at d7e67cdc8 and the worktree gave identical results on all 45
inputs. There were 26 SUCCESSFUL, 13 UNKNOWN and six timeouts (sumt4 through
sumt9). All 26 answers match the YAML. Three expected-false inputs remained
UNKNOWN. The screen covered 25 loops-crafted-1, 11 loop-invgen, six loop-lit
and three loop-new inputs. The wall limit was 12 seconds with 30-second
retries. I discarded runs with missing temporary bitcode and used separate
scratch directories for the retries. The remaining difference on the Apache
sep reducer disappeared with an isolated 120-second limit on both binaries.
Both proved it at k = 2. These limits apply only to the test harness.

Both widths prove the pointer, caller and byte-slice reductions at k = 1
and the variable-trip case at k = 2. The pointer proof drops a separate
remainder-by-three proposal, which unsigned wrap can violate. Both zero-start
relations in the caller example are dropped. The four twins remain FAILED
on both binaries. The 30 focused CTest runs passed. With Clang 21 ASan and
UBSan, deterministic inputs gave exit zero on safe cases and the reach_error
stub's 77 on the twins. LP64 ran directly. The sandbox rejects i386 execution
with SIGSYS, so qemu-i386 ran the instrumented ILP32 programs.

Follow-up issues: dynamic alias targets, symbolic trip counts correlated with a caller counter, and caller-specific starts without a saved value.
