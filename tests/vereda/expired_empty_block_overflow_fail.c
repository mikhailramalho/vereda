// RUN: --unwind 4 --overflow-check
// EXPECT: dereference failure: accessed expired variable pointer
// EXPECT: ^VERIFICATION FAILED$
// Nothing lies between the start and the end of the local's life, and the overflow checks run InstCombine once more (#2633).
int main(void) {
  volatile int c = 1;
  int *q = 0;
  {
    int l;
    q = &l;
  }
  c = c + 1;
  return *q;
}
