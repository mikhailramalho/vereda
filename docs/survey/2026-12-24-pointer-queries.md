# Queries on the object of a pointer

A contract such as Kani's `can_dereference` or `same_allocation` speaks of the
object a pointer names, which no C or Rust expression can compute. Three
functions now do:

| function | value |
|---|---|
| `__VERIFIER_is_allocated(p, n)` | whether `n` bytes at `p` lie in one live object |
| `__VERIFIER_pointer_object(p)` | the number of the object `p` names, 0 for null |
| `__VERIFIER_pointer_offset(p)` | the distance of `p` from that object's start, modulo the pointer width |

`n` may be zero, and `p` may then be one past the end.

## Soundness

They read Vereda's own object, offset, size and lifetime terms, assume nothing
and write no memory. A program that does not call them keeps its formulas.
Before, a call to one had no body and gave any value.

`__VERIFIER_is_allocated` is true where the bytes lie in an object Vereda
examined: one the pointer may name, with a known size, that is live. It is
false only for null, an invalid address and an object it examined. Elsewhere it
gives either answer: memory from outside the program, an object whose size the
program does not state, a function, and an object the pointer may reach only
through an integer loaded from memory. The last could be examined too, at a
cost for every loaded pointer. Vereda does not follow the end of a
variable-length array, so once the stack was restored in a function, the answer
for the bytes of its arrays is either as well.

Earlier versions gave wrong passes. The first two said no too often, so an
assumption that such a pointer is allocated ended every path and passed what
followed: the first for memory from outside the program, the second for a live
object reached through an integer. A length of a type wider than a pointer was
cut to its low bits. It is now compared in full, and an object number or an
offset asked for in a type too narrow to hold it is refused.

The last fault was a yes for a local whose block had ended. Vereda keeps the
end of a local, and the mark of an address that names no object, only where
accesses are checked, so not under `--property unreach-call` or `no-overflow`,
nor with `--ub-pointer-check=false`. A program that calls one of the three
functions now has both under every property. Two passes also lost the end of a
local. A pointer kept in a global was replaced by the local itself, whose
address then no longer seemed to escape, and the pass that settles overflow
checks erased the markers of a block that holds nothing else. Both now keep
them for such a program. Frees were followed under every property already.

The object of a pointer from outside the program or of a literal address is
unknown as well, so the other two functions give any value for it. A first
version gave the number 0 to all of them, and two unrelated pointers from
outside then always shared one object.

The object number holds within one run of the verifier. A program may compare
two numbers and must not give them another meaning. The number of a freed
object is not used again, so a new block at the same address has another number.
Under k-induction the havocked state may name objects the walk did not make,
so a call there ends in `VERIFICATION UNKNOWN`. So does a program with threads
that calls one of the three.

## Gain

Of 27 harnesses sampled from the Rust standard library, 11 pass with the
queries and 5 without. The six call Kani's pointer predicates, which had any
value before. Three more now reach a real answer, `VERIFICATION FAILED`: their
contracts add to an address as a signed integer, which overflows for an object
that spans 2^63. They need `--user-addresses`. The other 13 run out of time or
memory.

Follow-up issues: none
