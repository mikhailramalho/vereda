// RUN: --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 8
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Proved by k-induction
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
struct args { unsigned count; unsigned *pointer; };
unsigned state = 2;
unsigned *escaped;
// The container is passed to a body that never reads or captures it.
__attribute__((noinline)) static void consume(struct args *p) { (void)p; }
static void step(void) {
  unsigned value = 2;
  struct args args;
  args.count = 1;
  // Retain a memory slot through the same integer field addressing as CIL.
  *(unsigned **)((unsigned long)&args + __builtin_offsetof(struct args, pointer)) = &value;
  consume(&args);
  escaped = *(unsigned **)((unsigned long)&args + __builtin_offsetof(struct args, pointer));
  state = value;
}
int main(void) {
  while (__VERIFIER_nondet_uint()) {
    step();
    if (state != 2) reach_error();
  }
  return 0;
}
