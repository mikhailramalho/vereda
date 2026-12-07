// RUN: --unwind 3
// RUN: --unwind 3 -DOP=1
// RUN: --unwind 3 -DOP=2
// RUN: --unwind 3 -DOP=3
// EXPECT: ^VERIFICATION SUCCESSFUL$

// A symbolic length memset, memcpy, memmove or nondet fill can encode as a
// range write, so the walk asks the solver nothing about it and keeps the
// impossible path; the solve still finds it impossible (#949).
#include "infeasible_size_query.c"
