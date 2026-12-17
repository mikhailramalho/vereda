# Automatic storage passed to pthread_create

A backward walk from spawn arguments finds candidate allocas through
pointer expressions and formal parameters. Classification before the
first store keeps initialization, worker updates and post-join reads in
one SC byte history. A missed candidate still fails publication admission.
Only the spawn argument can publish an automatic object. Storing that
pointer in shared memory remains outside the model.

Each activation gets its own allocation identity. A publication requires
live storage and a pointer within the object or one past it. Every worker
receiving the pointer must finish before a reached lifetime end, frame
return or pthread_exit of the owner. Join supplies the ordering through
the worker end event. A stopped prefix incurs no obligation to finish
workers while the owner keeps the object live.

The record layout gives each typed mutex field an opaque byte range and
an independent identity. Ordinary accesses must be disjoint from every
range, including through aliases. A lock attempt checks the observed
owner even if it blocks. A release with proven ownership already has
proof of initialization and needs no read.

Both ILP32 unreach-call cases in #2075 previously returned UNKNOWN.
At bound one, 28-race_reach_45-escape_racing returned FALSE_REACH in
0.060 s and race-2_3-container_of returned FALSE_REACH in 2.942 s.
The controls cover conditional aliases, repeated helper calls, nested
workers, interior pointers, raw mutex writes, expired frames and
publication through a global.

Follow-up issues: none
