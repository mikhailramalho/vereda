// Arguments of a recursive entry function include the caller's.
// RUN: -m32 --incremental-bmc --k-induction --property unreach-call
// RUN: -m64 --incremental-bmc --k-induction --property unreach-call
// EXPECT-NOT: error calls$
// EXPECT: ^VERIFICATION FAILED$
extern void reach_error(void);
static int s;
int main(int c, char **v) {
  if (c == 0)
    reach_error();
  if (s == 0) {
    s = 1;
    return main(c - 1, v);
  }
  while (1)
    ;
}
