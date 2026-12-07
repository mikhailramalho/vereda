# Loop havoc through a pointer loaded inside the loop (#916)

`Walk::anyIteration` havocs what a loop may write so that one iteration
stands for any. A write through a pointer root was accepted only when the
root was bound outside the loop. A loop that loads the pointer from an
invariant slot on every iteration (`while (...) { int *p = s->buf; p[k] = ...; }`)
was refused, so its termination stayed UNKNOWN.

## The change

A simple pointer load inside the loop is now a root when its slot is a
global, an argument, or an instruction bound before the loop in the same
frame, and the slot lies in a known nonzero object. The pointer is read on a
copy of the state and used to find the objects to havoc. After the havoc is
planned, the slot is read again from the havocked state and must equal the
first read, provenance included; the slot's own object may not be planned at
all. Only then does the havoc reach the real state, so a refusal leaves it
untouched. The iteration itself still performs its load and checks.
Volatile and atomic loads, varying slots, pointer copies and the existing
allocation, lifetime and initialisation fallbacks still refuse.

## Measurements

The four new safe configurations (stack and heap slot, `-m32` and `-m64`)
go from UNKNOWN at bound 3 to TRUE; the false and volatile controls stay
as they were. On 415 SV-COMP termination tasks with loops (319 expecting
true), two paired 5 s runs gave no task gained, lost or changed, and the
same CPU (1,006 s against 1,005 s). A 30 s audit of 128 expected-true tasks
still UNKNOWN on main found one stopped by a write refusal
(`antirez_redis_fastjson_tract`, a timeout on both) and 31 by pointer phis
(#376), so the cases this slice covers are rare in the corpus today.

Remaining #916 work: invariant addresses computed inside the loop, symbolic
slot objects, pointer chains and loads in callees. Pointer-bearing havoc is
#377.
