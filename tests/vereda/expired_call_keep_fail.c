// RUN: --unwind 4
// EXPECT: dereference failure: accessed expired variable pointer
// EXPECT: ^VERIFICATION FAILED$
// A local read after its block ended; a callee kept its address.
static int *kept;
static void keep(int *p) { kept = p; }
int main(void) {
  {
    int l = 1;
    keep(&l);
  }
  return *kept - 1;
}
