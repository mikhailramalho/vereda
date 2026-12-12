# VLA parameter check locations

Issue #1535 follows the VLA-bound traps introduced by #1503
(commit 254ab021b). Clang gives parameter-bound traps no debug location,
although the checked bound expression retains one. The verdict was already
FAILED, but the diagnostic named an unknown file and line zero.

During IR sanitizer-check preparation, a locationless VLA-bound trap now
uses the bound expression location from its direct signed-positive guard.
For the reported example this matches the UBSan column 20. If that location
is unavailable, parameter debug declarations supply a line when they agree;
otherwise the function DISubprogram supplies its declaration line.
DILocalVariable has no column, so the declaration fallbacks use no column.
Existing trap locations and other sanitizer kinds are untouched. Attaching
the location before optimization also preserves it through check cloning.

The 32-bit and 64-bit C regressions pin the file, line and column and retain
the FAILED verdict. Native 64-bit clang with address and undefined behavior
sanitizers reports the same line and column. The nondeterministic builtin is
provided by a separate native-only definition returning zero. This failure
has no violation witness because it is not a call to reach_error; the tests
pin that diagnostic as well.

IR probes additionally remove the bound expression location and then the
parameter debug records: the diagnostic selects the parameter declaration
line and function declaration line respectively, retaining FAILED.

Follow-up issues: none.
