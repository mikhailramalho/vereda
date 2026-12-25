// RUN: -m32 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 12
// RUN: -m64 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 12
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The second function's loop runs after the first function's loop, whose
// cut bounds its count at a small bound. It must keep its step until the
// first loop is finished. The false twin fails in its sixth iteration.
extern int __VERIFIER_nondet_int(void);
extern void abort(void);
void reach_error(void) { abort(); }
unsigned n;
static void grow(void) {
  while (n < 8 && __VERIFIER_nondet_int())
    n++;
}
static void run(void) {
  for (unsigned i = 0; i < n; i++)
    if (i == 9)
      reach_error();
}
int main(void) {
  grow();
  run();
  return 0;
}
