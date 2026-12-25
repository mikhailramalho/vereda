# Test the path to an unsupported buffered conversion

Nightly run 51510907550 stopped eight tasks at the printf model's fallback
for unsupported conversions. Five came from BusyBox stty and three from the
hwmon drivers. Each stopped again on the local 2ce74a95 binary using
the nightly wrapper flags. The stty tasks stopped at k = 1 and the drivers
at k = 3.

## Why the marker can be unreachable

The model parses a string byte by byte. After a choice of formats, the
conversion byte can remain symbolic even when all feasible conversions
are supported. In the reduced example the program selects one format for
multiples of three and another for the rest. It calls snprintf only for
multiples of nine. The walker previously refused the second conversion
before solving its guard.

Use the walker's existing unreachable query for this marker before the
termination callback check. Only UNSAT discards that path. A feasible or
undecided marker still stops the walk. The formatter runs unchanged on the
other paths, including its argument reads, output stores, and %n writes.
A program-defined function with the same name retains its own body.

The first trial also solved these guards inside speculative induction
steps. Both widths of kinduction_heap_format then exhausted retained
induction storage before reaching the proof at k = 3. The final version
keeps the earlier refusal inside induction, where the parser may start
with arbitrary storage. It adds no time limit or new exploration bound.

## Measurements

With the change on de6100ef6, I repeated the eight tasks at 64 bits with
the wrapper, incremental BMC, k-induction and an external 90-second limit.
BusyBox stty-3.i returned the expected FALSE_DEREF at k = 1 in 6.4 seconds.
Its display_speed still advances the format pointer by nine after the
benchmark removes the second string. The trace reaches vsnprintf in wrapf
at line 4195. The witness writer requires a reach_error target and emitted
no violation witness for this memory error.

The other four stty tasks (stty-1 overflow, stty-2 overflow, memory safety
and reachability) and all three drivers (two abituguru3 and one ibmpex)
reached the base walk at k = 3 and ran out of measurement time there. The
driver refusals were themselves at k = 3, so these runs do not establish
that all three driver guards are infeasible.

All 405 Vereda formatting, printf and termination callback tests passed.
The new tests exercise both pointer widths and check the formatted bytes,
the count store, an actual assertion failure and a reachable unsupported
conversion.

Follow-up issues: none
