// RUN: --unwind 4
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A local written inside its block through a pointer kept in a global.
int *keep;
int main(void) {
  {
    int l = 1;
    keep = &l;
    *keep = 2;
    *keep = 3;
  }
  return 0;
}
