// RUN: --unwind 4
// EXPECT: dereference failure: accessed expired variable pointer
// EXPECT: ^VERIFICATION FAILED$
// The inner variable-length array read after its block ended, inside the outer one's block.
int main(void) {
  volatile int n = 2;
  int r;
  {
    int a[n];
    int *q;
    a[0] = 1;
    {
      int b[n];
      b[0] = 1;
      q = b;
    }
    r = a[0] - *q;
  }
  return r;
}
