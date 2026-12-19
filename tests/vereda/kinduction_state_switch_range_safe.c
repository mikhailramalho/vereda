// RUN: -m32 --k-induction --property-file %S/properties/unreach-call.prp
// RUN: -m64 --k-induction --property-file %S/properties/unreach-call.prp
// EXPECT: ^TRUE$
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);
static int x, y;
static __attribute__((noinline)) int invalid(int saved) {
  return saved < 1 || saved > 4 || x > 3 || (y != 3 && y != 9);
}
int main(void) {
  for (int n = 0; n < 4; ++n) {
    x = __VERIFIER_nondet_int();
    if (x < 0 || x > 7) return 0;
    int saved = x + 1;
    switch (saved) {
    case 1: y = 3; break;
    case 2: y = 9; break;
    case 3: y = 3; break;
    case 4: y = 9; break;
    default: return 0;
    }
    if (invalid(saved)) reach_error();
  }
  return 0;
}
