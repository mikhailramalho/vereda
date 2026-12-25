// RUN: --unwind 4 --overflow-check
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The same local read inside its block.
int main(void) {
  volatile int c = 1;
  int *q = 0;
  int r;
  {
    int l = 0;
    q = &l;
    c = c + 1;
    r = *q;
  }
  return r;
}
