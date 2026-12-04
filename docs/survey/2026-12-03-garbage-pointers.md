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

The bytes nothing wrote now have a provenance of their own (garbage) in
place of the integer one: malloc gives the new object arrays of its own
whose provenance is garbage, and so does own() for a local it gives arrays
to. A pointer loaded from garbage bytes of a heap or stack object that is
not null points into a garbage pseudo-object; anywhere else (object 0, a
global, an extern global's unknown contents, a local without arrays of its
own) the bytes read as an integer's, as before. The dereference checks
(`__vereda_check_deref`, and the stores a bodyless call makes) flag a
pointer into it as ESBMC's `invalid-pointer-dereference` ("dereference
failure: invalid pointer"), which gives FALSE_DEREF. Comparing, copying or
storing such a pointer is not a failure; writing integers over the bytes
ends the garbage. Such a pointer has its bits for an address, as one made
from an integer has, and compares by address like one: the bytes may hold
any object's address, even one allocated later (ESBMC's
github_7855-reread-later-object failed until it did).

A first version flagged every pointer made from an integer outside the
program: it gave tree-2 the right verdict but failed `deref_null_argv`,
`deref_null_loop` and `mem_lazy_layout_fromaddress` (envp, a bodyless call's
result, a nondet address), which are valid to read through.

The three Juliet tasks #770 also lists already give FALSE_DEREF on main
(expired-pointer-dereference).

Results: tree-2 gives FALSE_DEREF at line 585 in 3 s (`inspect`, where ASan
stops). Vereda's suite (1,508) and the 1,123 imported ESBMC tests that
allocate, free or copy memory keep their verdicts (the first version also
passed all 6,537). New tests: `deref_garbage.c` (FALSE_DEREF, UNKNOWN on
main, which keeps following pointers outside the program up to the bound)
and `deref_garbage_null.c` (TRUE).

Cost. A first version filled the shared arrays with garbage too, so every
object started as garbage. CI's bench then showed 26_exStbKey's solve going
from 1.6 to 15.9 s, 32_floppy's from 28 to 47 s (1.5 to 3.0 GB), and
csmith04's from 3.7 to 6.7 s. Three changes brought that back. The
dereference check asked whether a loaded pointer's object is the garbage id,
which made the solver go through every provenance store before the load; the
load now records where its pointer is garbage, and the check asks that
(26_exStbKey 20.5 to 1.8 s). The load no longer wraps its pointer in a
choice of the garbage pointer; the garbage case goes through the same
`ptr(obj, bits - base(obj))` as any other object, base(garbage) being
object 0's. And
the shared arrays start with the integer provenance again, with only heap
objects marked garbage at malloc: with garbage there, a global's integer
initializers left one provenance store each where they used to fold away
(csmith04 5.8 to 2.4 s). Giving every local such arrays as well cost far
more (csmith04 11 to 132 s), so a local gets them only where own() does.

Marking a heap object at malloc gave it arrays of its own, which exposed a
bug main has too: a copy of a symbolic length through a pointer that may be
null wrapped the object's arrays and the shared ones in lambdas of one name,
which are one symbol (#806, fixed here as well).

Side by side with main at 5408b408, each on its own core (wall time, solve
time, peak memory):

| Test | main | this branch |
| --- | --- | --- |
| csmith04 | 11.3 s, 6.7 s, 478 MB | 10.9 s, 6.5 s, 475 MB |
| 26_exStbKey | 3.8 s, 2.8 s, 231 MB | 5.2 s, 4.1 s, 280 MB |
| 32_floppy | 76.0 s, 37.2 s, 1.49 GB | 71.7 s, 43.3 s, 1.84 GB |
| memsafety-cve/stb | 16.7 s, 15.2 s, 356 MB | 12.2 s, 10.7 s, 302 MB |
| heap-manipulation/tree-2 | FALSE_FREE, 7.8 s | FALSE_DEREF, 6.6 s |

26_exStbKey and 32_floppy still pay for the heap objects' own arrays.

The first version's sweep, on the 461 SV-COMP memory-safety tasks
(`--incremental-bmc`, 30 s, 20 at a time, against main with #800, which this
needs: without it radare2Fixed gave a false FALSE_FREE), two verdicts
changed, both timeouts on one side; rerun three times each at 120 s, every
verdict matched. The 297 tasks both binaries solved took 289 s against 279
s. Nearly all of that is memsafety-cve/stb (19-23 s against 37-38 s, all of
it in the solver) and memsafety-ext2/length_test03-2. Experiments on stb put
the cost on the provenance of integer stores: over an array filled with the
integer provenance, `store(prov, i, int)` folds away, but over one filled
with garbage it stays, one store per integer written. Removing the fast
paths, the `wild` term or the extra `ite` changed nothing; filling with the
integer provenance (or storing garbage provenance for integers, which is
wrong) gave the old time back, which is what the shared arrays now do.

Only the dereference checks read garbage, so it is tracked only when they
are on (no property file, or valid-memsafety). Under unreach-call or
no-overflow malloc marks nothing and loads build no garbage terms, so
ReachSafety keeps today's cost.

## Review: 27_exStbFb

CI's bench put esbmc-unix2/27_exStbFb at 1.7 to 1.8 times main's time
(main 113 to 142 s, this branch 200 to 225 s, one core of the shared main
machine each, side by side). The branch raised 93 checks against main's 70.
The 23 extra were invalid-pointer checks from strcmp and atoi on `argv[i]`,
and from the YUV buffer pointers, and none folded: `garbage()` split only a
choice between two constant objects, so a pointer moved past atoi's blanks
and sign, whose object is an extract of a pointer choice, stayed an
`object == garbage` comparison, 2,010 of them on that task. argv also took
the stack's default: its entries past the nine modelled ones started as
garbage, though the runtime wrote them.

`garbage()` now follows every choice, under the pointer's bits too, with a
worklist as `isNullMemo`'s. argv and its strings are static objects, and a
static object's (or its field partition's) bytes nothing wrote read as an
integer's, as before this branch. The task walks 70 checks again and takes
127.7 s. `deref_garbage_argv.c` and `deref_garbage_sign.c` raise an
invalid-pointer check on the branch before this change and none after.
Under `-m32` main and this branch both report a false array-bounds failure
on `argv[i]` (#632), which the argv test therefore leaves out.

A static argv is also a root at exit, as a global is: a block stored into
`argv[1]` is now tracked (`argv_memtrack.c`: TRUE where main said
FALSE_MEMTRACK) and still not cleaned up (FALSE_MEMCLEANUP).
LeakSanitizer reports no leak for it.

Follow-up issues: #632.
