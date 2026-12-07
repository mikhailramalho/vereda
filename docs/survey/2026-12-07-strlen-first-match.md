# strlen as one first-zero term (#202)

The strlen model walks one character per loop iteration, and the walker
unrolls each, so strlen on a buffer of unknown content costs one iteration
(and one feasibility query) per byte, and incremental BMC needs a bound as
long as the buffer. On a 512-byte symbolic buffer with a final zero, main
gives UNKNOWN after all 384 bounds.

`Walk::strlenFunction` now handles strlen on a pointer with a constant
object, size and offset whose object is surely live (not freed, expired or
garbage) and whose remaining bytes are not all constant: it builds the
index of the first zero byte as one chain of `ite`s over the remaining
bytes, as C17 7.24.6.3 defines the result. If no byte may be zero, the
one-past-object read is checked at the call with the ordinary bounds check.
When the property does not count that read, the solver must prove a
terminator exists, or the C model runs as before. Concrete strings,
`--uninit-check`, and symbolic objects, sizes or offsets keep the model.
There is no loop left, so no strlen unwinding assertion.

A quantified first-zero specification was also tried in a standalone
probe: Bitwuzla took about 75 times longer on its satisfiable queries than
with finite terms, so finite terms are used.

## Measurements

Two runs per binary in opposite orders, 30 s: the 512-byte buffer goes from
UNKNOWN to SUCCESSFUL under incremental BMC; under `--no-incremental-bmc`,
512 bytes take 0.013 s instead of 1.7 s and 1,024 bytes 0.026 s instead of
7.0 s. The 344 existing string and C-library test configurations, scanf-false-3,
loops/n.c24 and busybox yes-1/yes-2 (timeouts on both) keep their verdicts.

Follow-ups: symbolic sizes and offsets, uninitialised-read checks inside
the reduction, and strcspn/strchr, which need their own access checks.
