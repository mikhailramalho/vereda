# Dereferencing a pointer read from memory nothing wrote (#770)

SV-COMP's heap-manipulation/tree-2 (ILP32, expected FALSE(valid-deref)) gave
FALSE_FREE. `create_tree` never sets the `parent` of the last node it
allocates, and `inspect` follows it. Run with two nodes, MemorySanitizer stops
at the loop's `node != NULL` (use of an uninitialised value) and
AddressSanitizer one line later, at `node->left` (SEGV). SV-COMP's memory
safety has no uninitialised-read property: the malloc'd bytes are a
nondeterministic value, which may be null, so the first violation is the
dereference, where ASan stops.

Vereda read the unset `parent` as an integer converted to a pointer, which
points outside the program, as a pointer from a bodyless call, from envp, or
from a nondet address does. Those are valid to read through, so `inspect`
passed, and the first failure was `free_tree` freeing it (an integer's
pointer is an invalid free).

The bytes nothing wrote now have a provenance of their own (garbage) in place
of the integer one: the initial arrays, and an object's own arrays, are filled
with it. A pointer loaded from garbage bytes of a heap or stack object that
is not null points into a garbage pseudo-object; anywhere else (object 0, a
global, an extern global's unknown contents) the bytes read as an integer's,
as before. The dereference checks (`__vereda_check_deref`, and the stores a
bodyless call makes) flag a pointer into it as ESBMC's
`invalid-pointer-dereference` ("dereference failure: invalid pointer"),
which gives FALSE_DEREF. Comparing, copying or storing such a pointer is not
a failure; writing integers over the bytes ends the garbage. Such a pointer
has its bits for an address, as one made from an integer has, and compares
by address like one: the bytes may hold any object's address, even one
allocated later (ESBMC's github_7855-reread-later-object failed until it did).

A first version flagged every pointer made from an integer outside the
program: it gave tree-2 the right verdict but failed `deref_null_argv`,
`deref_null_loop` and `mem_lazy_layout_fromaddress` (envp, a bodyless call's
result, a nondet address), which are valid to read through.

The three Juliet tasks #770 also lists already give FALSE_DEREF on main
(expired-pointer-dereference).

Results: tree-2 gives FALSE_DEREF at line 585 in 3 s (`inspect`, where ASan
stops). Vereda's suite (1,508) and the 6,537 imported ESBMC tests keep their
verdicts. New tests: `deref_garbage.c` (FALSE_DEREF, UNKNOWN on main, which
keeps following pointers outside the program up to the bound) and
`deref_garbage_null.c` (TRUE).

Cost. On the 461 SV-COMP memory-safety tasks (`--incremental-bmc`, 30 s,
20 at a time, against main with #800, which this needs: without it
radare2Fixed gave a false FALSE_FREE), two verdicts changed, both timeouts on
one side; rerun three times each at 120 s, every verdict matched. The 297
tasks both binaries solved took 289 s against 279 s. Nearly all of that is
memsafety-cve/stb (19-23 s against 37-38 s, all of it in the solver) and
memsafety-ext2/length_test03-2. Experiments on stb put the cost on the
provenance of integer stores: over an array filled with the integer
provenance, `store(prov, i, int)` folds away, but over one filled with
garbage it stays, one store per integer written. Removing the fast paths,
the `wild` term or the extra `ite` changed nothing; filling with the integer
provenance (or storing garbage provenance for integers, which is wrong) gave
the old time back.

Only the dereference checks read garbage, so it is tracked only when they
are on (no property file, or valid-memsafety). Under unreach-call or
no-overflow the arrays are filled with the integer provenance as before and
loads build no garbage terms, so ReachSafety keeps today's cost.
