# Decimal argument scans in threaded programs

The three program families in #2156 scan two command-line arguments
with `%d` into shared thread counts. An argument can be up to 4096 bytes.
The ordinary parser selects bytes at a symbolic cursor, and enumerating
the entire argument domain for each scan would exceed its symbolic limit.

When all uses of the vector and the strings are fixed slot loads,
instrumentation checks and decimal scans, the spelling of a string is
unobservable. The argument vector stays private to main. For a slot
proved below argc, cache one result and one int per slot. Empty input,
a nonmatching character and a representable integer realize every possible
outcome. A repeated scan of the same string must agree on the result and
the value. Reject escapes, modified input and scans without an in-range
proof. Constant strings use the existing integer parser.

Only a successful conversion writes. A shared destination gets a guarded
SC store, so a concurrent load can race and a failed match preserves the
previous value. Private destinations use the ordinary checked store.
The format and literal input bytes use the same read events as output.

The 191 selected thread, pthread, data race, sscanf and argv regression
runs passed. These include ILP32 and LP64 checks of repeated argument
scans. On top of 511150681, all 18 ILP32 k-induction pairs in #2156
advanced past sscanf and remained UNKNOWN. The 12 reorder cases stopped
at variable-length stack allocation and the six twostage cases stopped
at mutex identity resolution.
