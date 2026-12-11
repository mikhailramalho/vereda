# External scalar arguments in k-induction (#1408)

The base case returns fresh values for bodyless calls. Subject to LLVM memory
attributes it havocs whole pointer-argument objects, transitively reachable
objects, declared but undefined globals, outside memory and errno. Readonly
arguments still contribute reachable objects. Generic calls can change locale.
This is the existing abstract external-call semantics, including the fallback
left by function-pointer lowering; it does not interpret an unavailable body.

That call-time havoc alone is insufficient for induction. The step begins at
an arbitrary header, so effects retained from *any number* of earlier calls
must already be possible before the next iteration executes. In particular,
a conditional call in the first iteration can change an object whose value
is checked much later. Leaving its entry contents intact is unsound.

The extension uses the existing extended transition validation. Every argument
root must resolve to fixed, known objects whose initial provenance is scalar;
loaded pointer slots must survive the entire header havoc unchanged. Varying,
unplaced, garbage or pointer-bearing roots remain refused. Callee formals use
the existing complete call-site mapping. Null arguments and constant data
strings contribute no mutable reachable object. Readonly calls need no writes.
Readonly arguments of writing calls are conservatively included as writable.

The arbitrary header first havocs validated scalar objects, then invokes one
combined havocCall on the argument roots, external globals and outside memory.
This second operation matters: byte havoc with integer provenance alone would
lose pointer edges that previous calls could have established. For arbitrary headers, provenance selectors are independent for each byte
and object: separate earlier calls can leave different retained pointers.
The existing lambda arrays and provenance reachability metadata represent
these choices. Reachability metadata includes every available destination,
without imposing the byte selector of a different write. Compressed element
objects, which cannot hold per-byte provenance, remain refused on this path.
The ordinary call-time summary keeps its existing policy.
The combined summary allows each written object to contain pointers to any captured root
or initially externally reachable object. These form a closed set: initial
argument objects contain no pointers; loop stores cannot introduce provenance;
external calls can retain or redistribute only pointers in that set. Repeating
the summary therefore adds no destination outside the represented set. The
ordinary bodyless summary still executes at each actual call, over-approximating
every iteration, including paths where the call is skipped. Locale is unknown
at the header. Existing uninitialized-byte checking refusal remains necessary:
call havoc initializes bytes, whereas a conditional call may leave them unset.

This deliberately does not admit general pointer-bearing argument graphs or
changing pointer roots. Those require a new arbitrary-header closure mechanism.
It also retains refusal of malloc, calloc, realloc and free, including calls
through defined allocation wrappers. Supporting them needs an unbounded or
summarized object population, fresh identities, allocation failures and sizes,
and liveness transitions. Realloc additionally preserves a prefix and may move
or fail; free invalidates aliases. Byte/provenance havoc of fixed live objects
cannot represent those effects (#1108, #1440).

Regression probes use verifier builtins, reach_error under unreach-call.prp,
and a nondeterministic function pointer lowered to the bodyless fallback.
Native-only harnesses supply a real callback and a terminating schedule.
The safe probe protects independent scalar state; its false twin checks the
havocked object. The delayed probe uses a bound smaller than its concrete
failure depth and must remain UNKNOWN rather than prove the broken invariant.
The existing delayed pointer regression now requires an available step.
Native ASan and UBSan runs exercise all these callbacks.

Follow-up issues: #1408 (general pointer-bearing argument closure and conditional initialization flags); #1108 and #1440 (allocation, reallocation and release in the induction step).
