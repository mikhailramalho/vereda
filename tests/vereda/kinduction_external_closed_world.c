// RUN: --k-induction --property-file %S/properties/unreach-call.prp -D CASE=1 --no-scalar-reachability
// RUN: --k-induction --property-file %S/properties/unreach-call.prp -D CASE=2 --no-scalar-reachability
// RUN: --k-induction --property-file %S/properties/unreach-call.prp -D CASE=3 --no-scalar-reachability
// RUN: --k-induction --property-file %S/properties/unreach-call.prp -D CASE=4 --no-scalar-reachability
// RUN: --k-induction --property-file %S/properties/unreach-call.prp -D CASE=5 --no-scalar-reachability
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A call to a function with no body returns any value and writes only memory
// its pointer arguments reach, in BMC as in the inductive step. It is assumed
// not to write the program's globals (1), memory whose address it gets as an
// integer (2, and 5 through a handle kept from an earlier call), memory a
// program global points to (4), or to call the program back (3). Linked with
// definitions that do those things, each program reaches reach_error. #1526
// tracks a model without these assumptions.
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
extern void tick(void);
extern void tickl(long);
extern void regl(long);
extern void reg_cb(void (*)(void));
int g, *gp;
static int h;
static void setter(void) { h = 1; }
int main(void) {
  int x = 0;
#if CASE == 1
  while (__VERIFIER_nondet_uint()) { tick(); if (g != 0) reach_error(); }
#elif CASE == 2
  while (__VERIFIER_nondet_uint()) { tickl((long)&x); if (x != 0) reach_error(); }
#elif CASE == 3
  reg_cb(setter);
  while (__VERIFIER_nondet_uint()) { tick(); if (h != 0) reach_error(); }
#elif CASE == 4
  gp = &x;
  while (__VERIFIER_nondet_uint()) { tick(); if (x != 0) reach_error(); }
#else
  regl((long)&x);
  while (__VERIFIER_nondet_uint()) { tick(); if (x != 0) reach_error(); }
#endif
  return 0;
}
