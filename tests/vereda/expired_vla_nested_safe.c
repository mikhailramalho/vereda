// RUN: --unwind 4
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The outer variable-length array read after the inner one's block ended: restoring the stack ends only the inner one.
int main(void) {
  volatile int n = 2;
  int r;
  {
    int a[n];
    int *q = a;
    a[0] = 1;
    {
      int b[n];
      b[0] = 1;
      a[1] = b[0];
    }
    r = *q - a[1];
  }
  return r;
}
