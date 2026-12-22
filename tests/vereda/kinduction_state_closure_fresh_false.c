// RUN: -m32 --k-induction --property-file %S/properties/unreach-call.prp
// RUN: -m64 --k-induction --property-file %S/properties/unreach-call.prp
// EXPECT-NOT: Finite loop state closure
// EXPECT: Replaying candidate inputs from finite state closure
// EXPECT: Candidate input replay diverged
// EXPECT: Checking bound k = 1
// EXPECT: ^FALSE_REACH$
// The same call site may produce different values on successive trips.
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);
int previous, valid;

static __attribute__((noinline)) void save(int next) {
  previous = next;
  valid = 1;
}

int main(void) {
  for (;;) {
    int next = __VERIFIER_nondet_int();
    if (valid && next != previous)
      reach_error();
    save(next);
  }
}
