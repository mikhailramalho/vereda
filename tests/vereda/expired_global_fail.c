// RUN: --unwind 4
// EXPECT: dereference failure: accessed expired variable pointer
// EXPECT: ^VERIFICATION FAILED$
// A local read after its block ended, through a pointer kept in a global (#2633).
int *keep;
int main(void) {
  {
    int l = 1;
    keep = &l;
    *keep = 2;
  }
  return *keep - 2;
}
