# String reads through choices and symbolic sizes (#1504)

A library call that reads a string (puts, fputs, perror, printf's %s, and the
string operands ir::stringOperands names for other bodyless calls) used to
check the byte past the end only when the object, its size and the offset
were constants. A pointer that was a choice of objects, or one into an object
of symbolic size or at a symbolic offset, got no end check, so an
unterminated buffer printed through either was reported SUCCESSFUL.

## What the walker does now

stringRead splits a pointer that is a choice of objects (its offset taken
from the same choice, or simplified under the condition) and reads each side
under its guard, up to 64 leaves. A choice of offsets in one object is not
split: it is read as one symbolic offset, as json-c's print of a pointer a
loop moved made a leaf per step. Each leaf searches the bytes from the
pointer for a zero and checks the read of the byte one past the object where
none of the bytes searched before it can be zero, with the same property and
message as the constant case (array bounds, heap array bounds, freed or
expired object). With a precision, the check needs the end to come before
that many bytes. Calls whose models do not read the first byte (every
bodyless call but puts, fputs and perror) now also get the first byte's
checks, so a freed string passed to fopen or opendir fails.

## Bytes searched

Each byte searched is a load term. Refuting the end check at a symbolic
offset or size takes the solver time about quadratic in the bytes searched
(one print: 0.09 s for 64 bytes, 0.43 s for 256, 9.4 s for 1024, over 99 s
for 4096), and a program that prints in a loop makes one such check per
step and bound. On memsafety-cve (30 s per task, base answers in 7 to 23 s):

| symbolic cap | json-c | stb    | rizin |
|--------------|--------|--------|-------|
| 4            | 27 s   | 44 s   |       |
| 16           | 29 s   | 50 s   |       |
| 32           | 33 s   | 92 s   |       |
| 64           | 79 s   | >120 s | 6 s   |
| 256          | 79 s   | >120 s | 12 s  |

So a leaf whose object, size and offset are constants searches up to 4096
bytes, as before, and any other leaf 32. stb, whose violation is a heap
overflow found at bound 13, stays slower at any cap: each bound adds prints
of strings in heap objects of symbolic size.

A string literal or an object defined const with a definitive initialiser is
searched through it: the read compares the offset with where its zero bytes
are instead of loading. A write into such an object fails a check of its own,
or is assumed away where that check does not count. Without this 27_exStbFb
(printing literal error names) went from 10 s to over 100 s, as the literal
bytes in memory were choices of every write through an unknown pointer, and
26_exStbKey (printing names out of a 164-entry table of literals) went past
its timeout.

main's argv[1] no longer has an arm for an entry past the argv object: argc
is at least 1, so it is either an argument or the null after them. That arm,
an unknown pointer into any object, made github_1533's fopen(argv[1]) search
every object and its solve under Z3 hang.

## What is left unchecked

Where the string may go on past the bytes searched, or the pointer is into
one of more objects than the leaf budget, the walk cannot make the check
exactly. It does not skip it: it records why (walker Options::incomplete),
and a run that then finds no violation ends `VERIFICATION UNKNOWN:
incomplete: ...` instead of SUCCESSFUL. A violation found elsewhere is still
FAILED. Without the option (the k-induction step), the walker throws
Unsupported. Once the run is incomplete, the walk skips the solver queries
that only decide whether it is (a pruned side of a choice of many objects,
a string going on past the bytes searched).

An exact formulation (a quantified "some byte before the end is zero", or a
strlen-style symbolic index) was not adopted: the bounded search keeps the
checks within what the incremental walk already builds and solves.
