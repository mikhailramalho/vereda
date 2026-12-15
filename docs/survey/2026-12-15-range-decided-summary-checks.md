# Range decisions for checks in array summaries (#1834)

An array summary checks an arbitrary index in its remaining iteration
range. A violation is existential in that index, so proving its guard
false over the entire range discharges the original check. A hull that
includes a violating value does not prove a failure: the original
bit-vector query must still decide whether that value is reachable.
Neither a live side exit nor the loop's size invalidates the summary.
The frame proof still establishes iteration independence, including
loads used only by checks. Its trial claims remain private; the real
iteration keeps every surviving check and failure edge.

The encoder already decides arithmetic overflow and comparisons from
signed and unsigned intervals and path facts. Two missing connections
prevented that machinery from settling the free-index checks:

* Reads through stores and array choices had no value range. The term
  builder now gathers every possibly selected stored value and the base
  fill, and computes their unsigned and signed hulls separately. An
  unexplained base leaves the result unknown. A definitely matching
  write hides the base. Disjoint index intervals or stride residues can
  exclude writes. Wide memory indices are compared in words: one unequal
  word proves disjointness, while equality requires every word to agree.
* Separate byte hulls forget the correlation between an integer's sign
  byte and its remaining bytes. Integer loads of at most 64 bits now
  reconstruct complete cells from explicit bytes and a fill value. Only
  offsets whose reads touch explicit bytes need separate alternatives;
  the rest share the repeated fill. Without a fill, every offset in the
  bounded domain and every byte of each read must be explained. Symbolic
  writes are barriers in the existing byte-table collector. Known bytes
  overlay the collected stores, and partial writes are assembled in byte
  order. The resulting choice is an exact load representation, so its
  ranges survive substitution into a later summary's lambda.

Reviewing the newly reachable overflow decisions also exposed an existing
boundary error: the modular range of multiplication by the signed minimum
was accepted as a proof of no overflow. That special range is now enabled
only for computing wrapped values, never for overflow discharge. A solver
oracle confirms that the overflowing product remains satisfiable, while
multipliers restricted to zero and one still discharge safely. Additional
safe and failing C twins exercise the signed-minimum boundary at both
pointer widths, retaining the array summary in each case.

These changes introduce no solver assumptions or new solver calls. Path
bounds remain local, and only globally valid ranges enter global caches.
Unknown ranges retain the existing terms and queries. The small-loop
live-exit fallback is removed. The cheap bounded-backedge test runs
before summary trials, retaining its result for ordinary unrolling when
an independent summary precondition fails.

The new read abstraction is enabled only while proving and encoding an
array summary. Turning it on or off invalidates both signed and unsigned
range caches and path scratch. Applying it globally also changed unrelated
induction formulas: several existing pointer controls no longer completed
in the bounded test runs. A direct comparison showed main answering the
guard-shift control. Restricting the abstraction to its intended verification context keeps those obligations
unchanged. Unit coverage checks the cache transition in both directions.

The new safe and failing twins each run with six and 4096 elements at
both pointer widths. The small safe case goes from unrolling to one
summary with zero checks; the large safe case keeps its summary and goes
from one live check to zero. In the failing twin, only the last cell
overflows during the second call; both sizes still report the real
multiplication failure with the summary retained. The earlier frame
multiplication regression now also requires the summary. Unit coverage
checks mixed signs, path-local bounds, unknown tails, array choices,
symbolic aliasing, wide object indices and byte stride residues.

All sixteen main-versus-change verdict comparisons agree, including
both widths of overflow_12_adpcm. ADPCM retains its three distinct
summarised loops and finishes with no live checks. Native 64-bit
ASan+UBSan executions agree with all six new configurations: safe
programs exit normally and failing programs report signed overflow.
The 32-bit sanitizer builds succeed, but this execution environment
terminates all six with SIGSYS before sanitizer output; their native
verdicts could not be checked.

The final focused suite passed all 25 configurations. The two required
suite halves reached their command limits. Continuations completed every
CORE, THOROUGH and KNOWNBUG configuration, with 6287 passes and
56 skips over 6343 unique completed configurations and no failures.
The two existing native sanitizer fixtures passed separately, with only
verifier children subject to the address-space cap. Another 169 declared
FUTURE configurations remain unverified after the bounded half-runs.
No performance measurements were used to choose or validate the technique.

Follow-up issues: Validate native 32-bit sanitizer execution in an environment that permits the binaries to start, and finish the remaining declared FUTURE configurations.
