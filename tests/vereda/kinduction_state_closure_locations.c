// RUN: -m32 --k-induction --property-file %S/properties/unreach-call.prp
// RUN: -m64 --k-induction --property-file %S/properties/unreach-call.prp
// EXPECT: Finite loop state closure excludes all error calls
// EXPECT: ^TRUE$
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);
unsigned x, y;

static __attribute__((noinline)) int mismatch(void) { return x != y + 1; }

int main(void) {
  if (__VERIFIER_nondet_int()) {
    for (;;) {
      x = y = __VERIFIER_nondet_int();
      ++x;
      if (mismatch())
        reach_error();
    }
  }
  for (;;) {
    switch (__VERIFIER_nondet_int()) {
    case 1: x = 1; y = 2; break;
    case 2: x = 2; y = 1; break;
    default: return 0;
    }
    if (x == y)
      reach_error();
  }
}
