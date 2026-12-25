// RUN: --unwind 4
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Each iteration reads its own variable-length array: every entry of the block makes a new one.
int main(void) {
  volatile int n = 2;
  int *q = 0;
  int s = 0;
  for (int i = 0; i < 2; i++) {
    int l[n];
    l[0] = i;
    q = l;
    s += *q;
  }
  return s - 1;
}
