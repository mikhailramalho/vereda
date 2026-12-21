# Forward pointer fragments before the first spawn

A loop that copies a pointer through unsigned char loads used to introduce
fresh symbolic data on every read. The SC solver had to recover the value
from the read-from rules while proving that the worker could dereference
the copy. On data_race_bytes_bytecopy_safe the expensive query was the
shared storage admission check during the walk.

The prefix scan and the walker now recognize integer loads narrower in
storage than a pointer from a global or alloca holding a pointer. The IR
root is a cheap demand test. Correctness still depends on the existing
agreement mark for the actual memory object, main running before any
worker, and the absence of a prior operation that invalidates forwarding.
An unresolved shadow write clears the marks, joins intersect them, and
an atomic read-modify-write ends forwarding. Every access still records
the SC events, clocks, lifetime checks and race checks.

The walker uses the normal memory load and gives the SC solver a guarded
equality for each observed byte, including its provenance. This keeps
a single name for the observation in the read-from choices. It also
preserves address order using the same event bytes as pointer loads.
Vereda already rejects big-endian targets.

## Choice of encoding

For the 32-bit safe byte copy, substituting the shadow directly into the
ledger increased retired user instructions from 3.375 to 3.671 billion.
Keeping fresh ledger symbols but forwarding the loaded value reduced this
to 2.620 billion. Also giving the solver the equality reduced it to 2.013
billion. Extending forwarding to whole-word integer copies in the original
probe made the 32-bit intcopy_safe and mutexsel_false controls slower.
The final change leaves their formulas byte-identical at both widths.

## Paired runs

Release build against c5bdd0a9f with LLVM 23.1.6 and camada 0.27. Run each
test's two RUN lines through vereda.py with each binary, pinned to CPU 25,
30 seconds per invocation, in main, change, change, main order. Values
are means of the two Total time readings in seconds and perf stat
instructions:u in billions. Other tests ran on separate CPUs. Names omit
the data_race_bytes_ prefix. Each verdict matched main and its expectation.

| Test | Bits | Main s | Change s | Main B | Change B |
| --- | ---: | ---: | ---: | ---: | ---: |
| bytecopy_safe | 32 | 0.834 | 0.535 | 3.375 | 2.013 |
| bytecopy_false | 32 | 0.615 | 0.413 | 2.602 | 1.909 |
| bytecopy_safe | 64 | 2.973 | 1.371 | 11.196 | 5.226 |
| bytecopy_false | 64 | 1.878 | 0.773 | 7.531 | 3.014 |
| intcopy_safe | 32 | 0.421 | 0.425 | 1.968 | 1.968 |
| mutexsel_false | 32 | 1.072 | 1.057 | 3.902 | 3.902 |
| intcopy_safe | 64 | 1.070 | 1.170 | 4.309 | 4.308 |
| mutexsel_false | 64 | 3.815 | 3.789 | 13.237 | 13.236 |

The two sc_prefix_pointer_bytes tests cover an aliasing write before the
copy, a worker reading the saved bytes in order, and a worker replacing the
pointer before main rereads its bytes after joining. Both verdicts also
matched main when replayed with 16-bit may_alias fragments and adjusted
loop bounds. The two tests took 0.018 to 0.164 seconds across both builds
and widths. All 1,070 selected checks passed with the following CTest
selection.

```
ctest -R '^vereda/(sc_|thread|data_race|pthread|mutex|atomic|cond_|key|memcpy|byval)' -E '^vereda/sc_native$' -j8
```

The separate vereda/sc_native sanitizer replay passed in 198.43 seconds.

Follow-up issues: none
