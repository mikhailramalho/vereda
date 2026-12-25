// RUN: --unwind 4
// EXPECT: dereference failure: accessed expired variable pointer
// EXPECT: ^VERIFICATION FAILED$
// The second iteration reads the first one's variable-length array.
int main(void) {
  volatile int n = 2;
  int *q = 0;
  int s = 0;
  for (int i = 0; i < 2; i++) {
    int l[n];
    if (i)
      s += *q;
    l[0] = i;
    q = l;
  }
  return s;
}
