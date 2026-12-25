// RUN: --unwind 4
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A local read inside its block, where nothing uses the value read.
int main(void) {
  int s = 0;
  int *p = 0;
  {
    int l = 1;
    p = &l;
    s += *p;
  }
  return s - s;
}
