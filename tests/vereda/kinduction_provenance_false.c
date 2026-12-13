// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 4
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 4
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: Proved by k-induction
// EXPECT-NOT: Inductive step unavailable
#include <stdlib.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);

struct record { volatile unsigned count; unsigned *link; };
static unsigned target;
static struct record global = {0, &target};

__attribute__((noinline)) static void advance(struct record *p) {
  if (p->count <= 3) ++p->count;
}

int main(void) {
  struct record *p = malloc(sizeof *p);
  if (!p) return 0;
  p->link = &target;
  p->count = 0;
  while (__VERIFIER_nondet_uint()) {
    advance(p);
    if (global.count < 3) ++global.count;
    if (p->count > 3 || global.count > 3) reach_error();
  }
  *p->link = *global.link;
  free(p);
}

#ifdef VEREDA_NATIVE
unsigned __VERIFIER_nondet_uint(void) {
  static unsigned n;
  return n++ < 10;
}
void reach_error(void) { exit(1); }
#endif
