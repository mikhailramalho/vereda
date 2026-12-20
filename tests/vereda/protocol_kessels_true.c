// RUN: --unwind 3 --property-file %S/properties/no-data-race.prp
// EXPECT: ^TRUE$
// EXPECT: Protocol invariant excludes every conflicting access pair
// This file is part of the SV-Benchmarks collection of verification tasks:
// https://gitlab.com/sosy-lab/benchmarking/sv-benchmarks
//
// SPDX-FileCopyrightText: 2026 The SV-Benchmarks Community
//
// SPDX-License-Identifier: Apache-2.0

// Kessels' variant of Peterson's algorithm, where every shared bit has a single
// writer; the counter in the critical section is therefore race-free.
// Correctness relies on an invariant relating b0, b1, t0, t1 over many rounds.

#include <pthread.h>
#include <stdatomic.h>

enum { ROUNDS = 50000 };
atomic_int b0, b1, t0, t1;
int total;

void *proc1(void *arg) {
  for (int i = 0; i < ROUNDS; i++) {
    atomic_store(&b1, 1);
    int local = !atomic_load(&t0);
    atomic_store(&t1, local);
    while (atomic_load(&b0) && local == (!atomic_load(&t0))) {}
    total = total + 2;
    atomic_store(&b1, 0);
  }
  return 0;
}
int main() {
  pthread_t t;
  pthread_create(&t, 0, proc1, 0);
  for (int i = 0; i < ROUNDS; i++) {
    atomic_store(&b0, 1);
    int local = atomic_load(&t1);
    atomic_store(&t0, local);
    while (atomic_load(&b1) && local == atomic_load(&t1)) {}
    total = total - 1;
    atomic_store(&b0, 0);
  }
  pthread_join(t, 0);
  return 0;
}
