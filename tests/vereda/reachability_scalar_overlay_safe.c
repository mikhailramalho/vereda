// RUN: -m32 --property unreach-call --incremental-bmc --max-k-step 1
// RUN: -m64 --property unreach-call --incremental-bmc --max-k-step 1
// EXPECT: Invariant global loads exclude all error calls
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The two calls share the callee input, but each keeps its own untouched
// global. The inner call writes one of the three transitive outputs.
extern void reach_error(void);
static unsigned char a;
static short b;
static int c;
static long long keep;
static void begin(void) { keep = 11; }
static void inner(void) { b = -7; }
static void outer(void) {
  a = 2;
  inner();
  c = 5;
}
int main(void) {
  begin();
  outer();
  if (keep != 11 || a != 2 || b != -7 || c != 5)
    reach_error();
  keep = 13;
  outer();
  if (keep != 13 || a != 2 || b != -7 || c != 5)
    reach_error();
}
