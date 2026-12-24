// RUN: --unwind 4
// EXPECT: dereference failure: accessed expired variable pointer
// EXPECT: ^VERIFICATION FAILED$
// A variable-length array read after its block ended (C17 6.2.4p7, #2633).
int main(void) {
  volatile int n = 2;
  int *q = 0;
  {
    int l[n];
    l[0] = 1;
    q = l;
  }
  return *q - 1;
}
