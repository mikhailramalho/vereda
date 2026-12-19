// RUN: -m32 --k-induction --property-file %S/properties/unreach-call.prp
// RUN: -m64 --k-induction --property-file %S/properties/unreach-call.prp
// EXPECT: Finite loop state closure excludes all error calls
// EXPECT: ^TRUE$
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);
static int x, y;
static __attribute__((noinline)) int update(int a) {
  if (a == 1) { x = 3; y = 9; }
  else { x = 9; y = 3; }
  return x;
}
int main(void) {
  for (int n = 0; n < 4; ++n) {
    int input = __VERIFIER_nondet_int();
    if (input != 1 && input != 2) return 0;
    int saved = input == 1 ? 9 : 3;
    int result = update(input);
    if (saved != y || result != x || x == y) reach_error();
  }
  return 0;
}
