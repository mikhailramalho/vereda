// RUN: --unwind 4
// EXPECT: dereference failure: accessed expired variable pointer
// EXPECT: ^VERIFICATION FAILED$
// A local written after its block ended, through a pointer kept in a global (#2633).
int *keep;
int main(void) {
  {
    int l = 1;
    keep = &l;
    *keep = 2;
  }
  *keep = 3;
  return 0;
}
