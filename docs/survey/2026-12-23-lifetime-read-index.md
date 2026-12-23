# Keep the shared object index for unresolved lifetime reads

A Release build of main 09aa64c87 took 1.22 seconds on
vereda/lib_getaddrinfo_false. With only the size envelope changes this
took 1.18 seconds and generated identical SMT. With only the lifetime
changes the same query took 3.14 seconds, matching the 3.17 seconds
with both changes. The single changed SMT definition replaced the
object index shared with other pointer reads by a constant index into
the dead array.

Still discard candidates proved live and reuse a common predicate when
the concrete reads simplify. If the common result remains an array select,
read at the original pointer index to retain sharing. The resulting SMT
matches main byte for byte. Three alternating pairs gave median verifier
times of 1.445 seconds on main and 1.446 after this change. Both reported
the same double free.

Follow-up issues: none.
