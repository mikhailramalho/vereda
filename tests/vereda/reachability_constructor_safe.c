// A constructor writes before main.
// RUN: -m32 --incremental-bmc --k-induction --property unreach-call
// RUN: -m64 --incremental-bmc --k-induction --property unreach-call
// EXPECT: exclude all error calls
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern void reach_error(void);
static int s;
static void check(void) {
  if (s)
    reach_error();
}
__attribute__((constructor)) static void init(void) {
  s = 0;
}
int main(void) {
  while (1)
    check();
}