# A zero in the last byte ends every string in the object

A library call that reads a string (`puts`, `fputs`, `perror`, a `%s` of
`printf`, the paths and names of the bodyless calls) must find the zero byte
before the object ends. The walker checks this by searching the bytes from the
pointer on. It gave up, and the run ended `VERIFICATION UNKNOWN`, in two
cases:

- the pointer may name one of many objects (`a string read through a pointer
  into one of many objects`): there is no one object to search;
- no zero turns up in the first 32 bytes searched at a symbolic offset or
  size, or the first 4096 otherwise (`a string read with no end in the
  first N bytes searched`).

In the nightly run of 2026-12-24 these two messages appear in 21 logs, all
under valid-memsafety, and are the verdict of 11.

## The fact used

If the last byte of an object is zero, every string that starts inside the
object ends inside it. This needs no search: one byte is loaded at
`size - 1`, and the path solver is asked whether the read can be reached in
bounds with that byte not zero. If it cannot, there is nothing to refuse.

The byte comes from the memory at the read, so a zero written on only some
paths counts on those paths only, and bytes nothing wrote (a fresh `malloc`,
an uninitialised local, memory from outside the program) are not known to be
zero. The offset is below the size on every path asked about, so
`size - offset - 1` does not wrap; an empty object has no such path. The load
is made for the query alone and adds no check.

What the fact does not cover stays where it was. A freed object, a local
whose life ended, a null pointer, or a read that starts at or past the end
fails at the first byte, which the walker or the call's model reads. A
precision (`%.5s`) is ignored by the query, which only makes it ask for more
than needed. Under `--ub-uninit-check` the bytes before the zero need their
own checks, so the query is not made. In a program with threads the memory
at the read lacks the other threads' writes, so the query is not made there
either. Wide strings never reach this check.
`strlen`, `strcmp`, `strcpy` and the like are walked through their models and
are not affected.

For valid-memsafety this is enough: the property is about reads outside live
objects, not about reading bytes nothing wrote.

## Checks

Twenty-four pairs of programs, safe and violating, cover: one object without the
zero, a freed object, a local past its scope, a null pointer, a pointer one
past the end, an empty object, an object of nondet size, a zero written on
some paths only, a write after an earlier read, a precision, a zero in the
middle only, a nondet offset, `argv`, `getenv`, a wide string, `realloc`, a
buffer larger than the search, and the same for one object at a nondet
offset. Each ran for 32 and 64 bits with the default checks,
`valid-memsafety` and `unreach-call`, with `puts`, `printf` and `fputs`, and
under `--ub-uninit-check`; the expected answers come from runs under
AddressSanitizer and UBSan. Of 480 runs, 126 went from UNKNOWN to
SUCCESSFUL, all on safe twins, and no other verdict changed.

A generator then wrote 300 programs: two to four buffers of different sizes,
global or allocated in a loop, each with a zero in its last byte, in the
middle, or nowhere; one sometimes freed; a pointer to one of them and an
offset, both nondet; and one read through it by `puts`, `fputs`, `printf`
with and without a precision, `strlen`, `strcpy`, `strcmp` or `strchr`, the
last four with an assertion on the result. The expected answer is a run
under the sanitizers for every index and offset. Over 900 runs (default
checks, `valid-memsafety`, `unreach-call`) the change gives the answer main
gives wherever main gives one. Of the runs main leaves UNKNOWN, 69 are now
SUCCESSFUL, 4 FAILED and 3 time out; all 73 verdicts are right.

These runs also showed gaps that main has too and this change does not
touch: `argv[k]` for `k` above 8 is reported as a null dereference (#632);
`fputws` of a wide string with no end is not reported (#833 is about the
wide output calls); `puts(getenv(..) + 200)` is not reported; and an
overrun in `strlen(s) == 0` is lost, because the pass list turns the
comparison into a test of the first byte (#2676).

## Measurements

Every task whose nightly log has one of the two messages, 60 s each, with
`--incremental-bmc --k-induction`:

| task | before | after |
|---|---|---|
| radare2Fixed | UNKNOWN, 54 s | **TRUE**, 46 s |
| gpac_16Found | **FALSE**, 1 s | timeout |
| liblouis, libredwg_1Fixed, sofia-sipFixed, readlink-2, instrumented_cksum_comb, instrumented_interval_cksum_comb | UNKNOWN, 3 to 57 s | timeout |
| json-c, stb, zstdFixed | UNKNOWN | UNKNOWN |
| MojoJson, gpac_7, jq, libredwg_1, sofia-sip | FALSE | FALSE |
| NanoNNG, NanoNNGFixed, gpac_16Fixed, krb5Fixed, realpath-1 | timeout | timeout |

radare2Fixed is labelled true. Its read is `printf("%s", obj->data)` where
`obj->type == TYPE_INT`; such an object comes only from `get_int_object`,
which allocates `length + 1` bytes and fills them with `snprintf(data,
length + 1, "%d", i)`, so the last byte is the zero. The pointer may name
the `strdup` copies of the other object kinds as well, which is why the
walker could not search.

gpac_16Found is labelled false, and the change loses it, with 900 s as with
60. The violation needs bound 8. On main the read stops the inductive step
(`Inductive step unavailable`), so only the base case runs and it reaches
bound 8 in a second. With the read proved the step runs at every bound first.

Part of its cost was the string read itself. The search for the zero left its
loads and its end check in the formula: at k = 1 the solver does not finish
that check alone in 60 s, while each check that fails takes a few seconds. At a
term offset or size the last byte is therefore asked about before the search,
which then does not run. Time to solve the step:

| k | search first | last byte first |
|---|---|---|
| 2 | 51 s | 5 to 7 s |
| 3 | not done after 60 s | 16 to 18 s |
| 4 | | 210 s |
| 5 | | 549 s |
| 6 | | not done at 900 s in all |

What is left is the program's own: each step unrolls a loop in a loop, so the
formula holds about k * k copies of a body with two allocations and two copies
of symbolic length (34 objects at k = 2, 170 at k = 6), and the step fails at
every one of these bounds.

The six tasks that now time out no longer stop at the read: they go on to
deeper bounds (liblouis reaches k = 131 in 180 s, where it stopped at 33)
and reach no verdict. With 180 s the eleven UNKNOWN tasks give the same
picture: radare2Fixed proved, six timeouts, three unchanged.

On 115 tasks with string reads that main solves (55 MemSafety, 60
ReachSafety) no verdict changed; the total time went from 501 s to 474 s.
One task at the limit, softsign_w16_r3_case_0_safe, took 57 s before and
ran out of time after; run again side by side it took 72 s before and 61 s
after, so that is load on the machine.

Follow-up issues: #2676
