// RUN: --unwind 4
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A local read inside its block; a callee handed its address back through an out-parameter.
static void pass(int **out, int *p) { *out = p; }
int main(void) {
  int *q = 0;
  int r;
  {
    int l = 1;
    pass(&q, &l);
    r = *q - 1;
  }
  return r;
}
