// RUN: -m32 --k-induction --property-file %S/properties/unreach-call.prp
// RUN: -m64 --k-induction --property-file %S/properties/unreach-call.prp
// EXPECT-NOT: Finite loop state closure
// EXPECT: Replaying candidate inputs from finite state closure
// EXPECT-NOT: Candidate input replay diverged
// EXPECT-NOT: Checking bound k = 1
// EXPECT: ^FALSE_REACH$
// Fixing nondeterministic calls leaves argc symbolic. Both successors
// of the last conditional are live. Let the solver choose the failing one.
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);
int previous, valid;

static __attribute__((noinline)) void save(int next) {
  previous = next;
  valid = 1;
}

int main(int argc, char **argv) {
  for (;;) {
    int next = __VERIFIER_nondet_int();
    if (valid && argc == 9)
      reach_error();
    save(next);
  }
}
