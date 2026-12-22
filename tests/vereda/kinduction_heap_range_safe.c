// RUN: --k-induction -m32 --max-k-step 5 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// RUN: --k-induction -m64 --max-k-step 5 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// EXPECT: Proved by k-induction at bound 1
// EXPECT: Inductive step walk time: .*\(0 checks
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdint.h>
#include <stdlib.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);

struct record {
  unsigned count;
  union {
    unsigned *ptr;
    uintptr_t bits;
  } target;
};
unsigned a, b;

static __attribute__((noinline)) void tick(struct record *r) {
  *r->target.ptr = ++r->count;
#ifdef OVERWRITE
  if (r->count == 2) r->target.bits = (uintptr_t)&b;
#endif
}

int main(void) {
  struct record *r = malloc(sizeof *r);
  if (!r) return 0;
  r->target.ptr = &a;
  r->count = 0;
  while (__VERIFIER_nondet_uint()) {
    tick(r);
    if (b || r->target.ptr != &a) reach_error();
  }
  free(r);
}
