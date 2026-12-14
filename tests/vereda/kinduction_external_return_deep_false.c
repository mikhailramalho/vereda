// A callback's return passes through a helper and is compared with the one
// recorded on the previous iteration; the callback may change its answer
// after 45 calls, so the error is too deep for the base case at these bounds
// and the step must not prove it (each call's return is fresh).
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 8 --property-file %S/properties/unreach-call.prp
// RUN: -m32 --incremental-bmc --k-induction --max-k-step 8 --property-file %S/properties/unreach-call.prp
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// EXPECT-NOT: Proved by k-induction
extern void *__VERIFIER_nondet_pointer(void);
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
typedef unsigned (*cb_t)(void);
static unsigned prev;
static __attribute__((noinline)) void record(unsigned v) { prev = v; }
static __attribute__((noinline)) unsigned twice(cb_t cb) { return cb() & 7; }
int main(void) {
  cb_t cb = (cb_t)__VERIFIER_nondet_pointer();
  if (!cb) return 0;
  unsigned cnt = 0;
  record(twice(cb));
  while (__VERIFIER_nondet_uint()) {
    unsigned r = twice(cb);
    if (cnt > 40 && r != prev) reach_error();
    if (cnt < 100) cnt++;
    record(r);
  }
}
