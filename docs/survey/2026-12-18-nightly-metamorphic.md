# Nightly metamorphic verdict comparisons

The scheduled job runs independently of the manual BenchExec launcher. At
03:37 UTC, or on manual dispatch, it builds Vereda and both C models and
runs the default four transforms across vereda, esbmc and esbmc-unix.
The metamorphic artifact retains the full JSON, including skips and
differences that do not fail the job.

The nightly command uses `--verdict-baseline tests/metamorphic-verdicts.txt`.
Only an exact diagnostic line matches, including the transform, run label
and both verdicts. A new verdict difference fails the job. So does running
zero comparisons for any requested transform. Expectation-only changes,
timeouts and memory limits stay visible in the report. Without this option
the runner continues to fail on any difference.

On 21970e900 the targeted replay reproduced all 23 verdict differences
from the [initial survey](2026-12-18-metamorphic-tests.md). The baseline
excludes the 17 termination and two split findings fixed by #2226 and
#2222. It retains three address placement findings and the intentional
effect of renaming `toascii`. Remove the corresponding lines when a fix
lands so the same divergence would fail a later run.

Follow-up issues: #2216
