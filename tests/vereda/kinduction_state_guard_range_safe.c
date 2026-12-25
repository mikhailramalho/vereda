// RUN: -m32 --k-induction --property-file %S/properties/unreach-call.prp
// RUN: -m64 --k-induction --property-file %S/properties/unreach-call.prp
// EXPECT: Finite loop state closure excludes all error calls
// EXPECT: ^TRUE$
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);
static int x, y;
static __attribute__((noinline)) int invalid(void) {
  return x > 100 || y < 1 || y == 2 || y > 3;
}
int main(void) {
  for (int n = 0; n < 1000; ++n) {
    int input = __VERIFIER_nondet_int();
    if (input != 1 && input != 3) return 0;
    y = input;
    if (x < 100) ++x;
    else x = 0;
    if (invalid()) reach_error();
  }
  return 0;
}
