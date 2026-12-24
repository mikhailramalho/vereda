// The result of a function without a body is any value.
// RUN: -m32 --incremental-bmc --k-induction --property unreach-call
// RUN: -m64 --incremental-bmc --k-induction --property unreach-call
// EXPECT-NOT: error calls$
// EXPECT: ^VERIFICATION FAILED$
extern void reach_error(void);
static int s;
extern int get(void);
int main(void) {
  while (1) {
    s = get();
    if (s)
      reach_error();
    s = 0;
  }
}
