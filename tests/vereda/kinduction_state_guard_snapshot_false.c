// RUN: -m32 --k-induction --property-file %S/properties/unreach-call.prp
// RUN: -m64 --k-induction --property-file %S/properties/unreach-call.prp
// EXPECT: ^FALSE_REACH$
// EXPECT-NOT: ^TRUE$
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);
static int x, y;
static __attribute__((noinline)) int bad(int saved) {
  return saved <= 10 && x == 100 && y <= 9;
}
int main(void) {
  for (int n = 0; n < 4; ++n) {
    int input = __VERIFIER_nondet_int();
    if (input < 0 || input >= 10) return 0;
    y = input;
    x = input + 1;
    int saved = x;
    x = 100;
    if (bad(saved)) reach_error();
  }
  return 0;
}
