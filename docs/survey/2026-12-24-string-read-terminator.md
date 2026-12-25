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
either. Nor is it made for a wide string, which one zero byte does not end
(the last byte of `L'a'` is zero), for a string the call converts to the other
width, whose characters decide what the call certainly reaches afterwards, or
where a conversion before it may have ended the call. An inductive step does
not ask either; see "The inductive step".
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

Every task whose nightly log has one of the two messages, with
`--incremental-bmc --k-induction` and 60 s of processor time each, against
main of 2026-12-25 (times are processor time):

| task | before | after |
|---|---|---|
| radare2Fixed | UNKNOWN, 42 s | **TRUE**, 42 to 57 s |
| gpac_16Found | FALSE, 0.5 s | FALSE, 0.5 s |
| liblouis, libredwg_1Fixed, sofia-sipFixed, readlink-2, instrumented_cksum_comb, instrumented_interval_cksum_comb | UNKNOWN, 2 to 53 s | timeout |
| stb, zstdFixed | UNKNOWN | UNKNOWN |
| MojoJson, gpac_7, jq, libredwg_1, sofia-sip | FALSE | FALSE |
| NanoNNG, NanoNNGFixed, gpac_16Fixed, json-c, krb5Fixed, realpath-1 | timeout | timeout |

radare2Fixed is close to the limit; its three runs retired the same 146
billion instructions, so the spread is load.

radare2Fixed is labelled true. Its read is `printf("%s", obj->data)` where
`obj->type == TYPE_INT`; such an object comes only from `get_int_object`,
which allocates `length + 1` bytes and fills them with `snprintf(data,
length + 1, "%d", i)`, so the last byte is the zero. The pointer may name
the `strdup` copies of the other object kinds as well, which is why the
walker could not search.

## The inductive step

gpac_16Found is labelled false, and its violation needs bound 8. On main the
read stops the inductive step (`Inductive step unavailable`), so only the base
case runs and it gets to bound 8 in under a second. While the step used the
last byte too, it ran at every bound first and the violation was lost, with
900 s as with 60.

The step was not made cheaper. These are the seconds its solver takes at each
bound, on main of 2026-12-25 with its known bits, table reads and array sums:

| k | whole step | the failing claim alone |
|---|---|---|
| 2 | 3.8 | 2.0 |
| 3 | 13.5 to 18.7 | 4.3 |
| 4 | 172 | 25 |
| 5 | | 96 |

The step proves two bounds checks on the loop's reads and then finds that a
third fails, the same one at every bound. The time goes to SAT search over
the program's own indices: each is a sum of bytes read at earlier such sums,
over about 2 * k * k copies of the loop body. What was tried:

- Reusing at k + 1 what was proved at k. The second column is the most this
  could give, and it still grows too fast.
- One query for any failing claim, as #2662 does in the base case: 54 s at
  k = 3.
- Leaving out the integers a leak check decodes as addresses (they made most
  of the formula's terms, each compared with every object): the walks took a
  quarter of the time, the solver no less. This was unsound and only a
  measurement.
- Fixing the paths of the earlier iterations, as a counterexample carried over
  from bound k would: 39 s at k = 4.

So the step does not ask about the last byte and refuses the read, as on main.
A refusal in a step proves nothing and claims nothing, so this is sound. It
costs the proofs that would need the fact in a step; none of the 21 tasks has
one. radare2Fixed is proved by the base case, whose loops end at bound 3.

The six tasks that now time out no longer stop at the read: they go on to
deeper bounds (liblouis reaches k = 131 in 180 s, where it stopped at 33)
and reach no verdict. With 180 s, on an earlier main, the eleven UNKNOWN tasks gave the same
picture: radare2Fixed proved, six timeouts, the rest unchanged.

Before steps stopped asking, on 115 tasks with string reads that main solves (55 MemSafety, 60
ReachSafety) no verdict changed; the total time went from 501 s to 474 s.
One task at the limit, softsign_w16_r3_case_0_safe, took 57 s before and
ran out of time after; run again side by side it took 72 s before and 61 s
after, so that is load on the machine.

Follow-up issues: #2676
