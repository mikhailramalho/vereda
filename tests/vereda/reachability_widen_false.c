// Joins that keep growing reach every value.
// RUN: -m32 --incremental-bmc --k-induction --property unreach-call
// RUN: -m64 --incremental-bmc --k-induction --property unreach-call
// EXPECT-NOT: error calls$
// EXPECT: ^VERIFICATION FAILED$
extern void reach_error(void);
static unsigned s;
int main(void) {
  while (1) {
    if (s == 40)
      reach_error();
    s++;
  }
}