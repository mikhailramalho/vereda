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

A pointer from outside the program, or into an object whose size the program
does not state, has an extent Vereda does not know, and accesses through it
are accepted. `__VERIFIER_is_allocated` then gives either answer. A first
version gave 0, so an assumption that such a pointer is allocated ended every
path and passed what followed.

The object of a pointer from outside the program or of a literal address is
unknown as well, so the other two functions give any value for it. A first
version gave the number 0 to all of them, and two unrelated pointers from
outside then always shared one object.

The object number holds within one run of the verifier. A program may compare
two numbers and must not give them another meaning. The number of a freed
object is not used again, so a new block at the same address has another number.
Under k-induction the havocked state may name objects the walk did not make,
so a call there ends in `VERIFICATION UNKNOWN`.

## Gain

Of 27 harnesses sampled from the Rust standard library, 11 pass with the
queries and 5 without. The six call Kani's pointer predicates, which had any
value before. Three more now reach a real answer, `VERIFICATION FAILED`: their
contracts add to an address as a signed integer, which overflows for an object
that spans 2^63. They need `--user-addresses`. The other 13 run out of time or
memory.

Follow-up issues: none
