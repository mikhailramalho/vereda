// RUN: -m32 --k-induction --property-file %S/properties/unreach-call.prp
// RUN: -m64 --k-induction --property-file %S/properties/unreach-call.prp
// EXPECT: Finite loop state closure excludes all error calls
// EXPECT: ^TRUE$
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);
static int x, y;
static __attribute__((noinline)) int invalid(void) {
  return x == 1500000 || (y != 0 && y != 3 && y != 9);
}
int main(void) {
  for (unsigned n = 0; n < 4000000; ++n) {
    if (invalid()) reach_error();
    int input = __VERIFIER_nondet_int();
    if (input != 1 && input != 2) return 0;
    y = input == 1 ? 3 : 9;
    if (x < 999999) ++x;
    else if (x == 999999) x = 2000000;
    else if (x < 2999999) ++x;
    else x = 0;
  }
  return 0;
}
