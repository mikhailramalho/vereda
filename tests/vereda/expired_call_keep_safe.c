// RUN: --unwind 4
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A local read inside its block; a callee kept its address.
static int *kept;
static void keep(int *p) { kept = p; }
int main(void) {
  int r;
  {
    int l = 1;
    keep(&l);
    r = *kept - 1;
  }
  return r;
}
