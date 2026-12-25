// RUN: -m64 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 6
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT-NOT: finished by base case
// Calls past the recursion bound run the loop of add again, so no bound
// the base case reaches here finishes it. The error is in a deeper call.
extern int __VERIFIER_nondet_int(void);
extern void abort(void);
void reach_error(void) { abort(); }
unsigned x;
int y;
static void add(void) {
  for (int i = 0; i < 3; i++)
    x++;
}
static void second(void);
static void first(void) {
  add();
  if (__VERIFIER_nondet_int())
    second();
}
static void second(void) {
  add();
  if (x == 90)
    reach_error();
  if (__VERIFIER_nondet_int())
    first();
}
int main(void) {
  first();
  while (__VERIFIER_nondet_int())
    y = !y;
}
