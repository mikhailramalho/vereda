# Propagate conditional arithmetic bounds

The shortcut in `given` treated arithmetic-only division, remainder and
arithmetic shifts as independent of all guards. Include those operations
in its age check, since `assumed` can simplify all five. A signed bound on
a translation spanning zero can have a full unsigned hull. Translate the
signed endpoints too, leaving the signed hull alone when it wraps.
Use the unconditional bound on active bits in both slice paths and keep
the range walk depth guard active in release builds to avoid recursion.

Three alternating pairs on ccaf8b637 and this branch, Release builds at
2400 MT/s. A local Terms probe asserted 500 independent 32-bit
`(x <u 5 ? x /u 5 : 0) == 0` constraints with Bitwuzla. Construction
through solving took a median 2861 ms before and 7.1 ms after.
A second probe extracted each upper byte from 50,000 distinct
`x %u 5` terms. Construction took 522 versus 308 ms and folded 150,000
slices to zero versus none. These probes isolate the folds.

The local range, arithmetic, mask and bounds selection had 745 passes
and 11 skips after rebuilding nine absent or relinking test executables.
The extended range test covers 8, 32 and 64 bits and signed wrap.

Follow-up issues: none.
