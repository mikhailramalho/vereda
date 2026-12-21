// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 4
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 4
// EXPECT: ^VERIFICATION FAILED$
#include <stdlib.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);

struct item {
  int tag;
  void (*cb)(int *);
};

static void good_a(int *ok) { *ok = 1; }
static void bad(int *ok) { *ok = 0; }

int main(void) {
  struct item *prev = 0;
  int ok = 1;
  while (__VERIFIER_nondet_uint()) {
    struct item *cur = calloc(1, sizeof *cur);
    if (!cur)
      break;
    cur->tag = 7;
    cur->cb = (__VERIFIER_nondet_uint() & 1u) ? good_a : bad;
    if (prev && prev->tag == 7 && prev->cb)
      prev->cb(&ok);
    if (!ok)
      reach_error();
    prev = cur;
  }
  return 0;
}
