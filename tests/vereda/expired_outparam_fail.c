// RUN: --unwind 4
// EXPECT: dereference failure: accessed expired variable pointer
// EXPECT: ^VERIFICATION FAILED$
// A local read after its block ended; a callee handed its address back through an out-parameter.
static void pass(int **out, int *p) { *out = p; }
int main(void) {
  int *q = 0;
  {
    int l = 1;
    pass(&q, &l);
  }
  return *q - 1;
}
