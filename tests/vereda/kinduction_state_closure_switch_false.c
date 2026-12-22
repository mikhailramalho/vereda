// RUN: -m32 --k-induction --property-file %S/properties/unreach-call.prp
// RUN: -m64 --k-induction --property-file %S/properties/unreach-call.prp
// EXPECT-NOT: Finite loop state closure
// EXPECT: Replaying candidate inputs from finite state closure
// EXPECT: Candidate input replay diverged
// EXPECT: Checking bound k = 1
// EXPECT: ^FALSE_REACH$
// The proposed zero goes to the default arm. Symbolic inputs can take all three cases.
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
unsigned left, right;

static __attribute__((noinline)) int ready(void) { return left && right; }

int main(void) {
  for (;;) {
    unsigned next = __VERIFIER_nondet_uint();
    switch (next & 7) {
    case 1: left = 1; break;
    case 2: right = 1; break;
    case 3: if (ready()) reach_error(); break;
    default: return 0;
    }
  }
}
