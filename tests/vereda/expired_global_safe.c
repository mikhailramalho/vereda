// RUN: --unwind 4
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A local read inside its block through a pointer kept in a global.
int *keep;
int main(void) {
  int r;
  {
    int l = 1;
    keep = &l;
    *keep = 2;
    r = *keep - 2;
  }
  return r;
}
