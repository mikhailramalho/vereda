// RUN: --unwind 4
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A variable-length array read inside its block.
int main(void) {
  volatile int n = 2;
  int *q = 0;
  int r;
  {
    int l[n];
    l[0] = 1;
    q = l;
    r = *q - 1;
  }
  return r;
}
