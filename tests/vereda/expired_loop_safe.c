// RUN: --multi-property --unwind 4
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: accessed expired
// Each iteration's x, written through a pointer taken in that iteration and
// read in it (#676).
extern void __VERIFIER_assert(int);
void set(int *q, int v) { *q = v; }
int main(void) {
  int r = 0;
  for (int i = 0; i < 3; i++) {
    int x;
    set(&x, i);
    r += x;
  }
  __VERIFIER_assert(r == 3);
  return 0;
}
