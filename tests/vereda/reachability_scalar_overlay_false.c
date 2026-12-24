// RUN: -m32 --property unreach-call --incremental-bmc --max-k-step 1
// RUN: -m64 --property unreach-call --incremental-bmc --max-k-step 1
// EXPECT-NOT: exclude all error calls
// EXPECT: ^VERIFICATION FAILED$
// A later call grows the joined input and the nested return. The earlier
// caller's range must not hide the new value.
extern void reach_error(void);
static unsigned char a;
static short b;
static int c;
static long long keep;
static void inner(void) { b = keep; }
static void outer(void) {
  a = 2;
  inner();
  c = 5;
}
int main(void) {
  keep = 11;
  outer();
  if (b != 11)
    reach_error();
  keep = 13;
  outer();
  if (a == 2 && b == 13 && c == 5)
    reach_error();
}
