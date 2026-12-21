// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 4
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 4
// EXPECT: ^VERIFICATION FAILED$
#include <stdlib.h>
#include <string.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);

struct item {
  void (*cb)(int *);
};

static void good(int *ok) { *ok = 1; }
static void bad(int *ok) { *ok = 0; }

int main(void) {
  struct item *prev = 0;
  struct item src = { bad };
  int ok = 1;
  while (__VERIFIER_nondet_uint()) {
    struct item *cur = calloc(1, sizeof *cur);
    if (!cur)
      break;
    if (__VERIFIER_nondet_uint() & 1u)
      cur->cb = good;
    else
      memcpy(cur, &src, sizeof *cur);
    if (prev && prev->cb)
      prev->cb(&ok);
    if (!ok)
      reach_error();
    prev = cur;
  }
  return 0;
}
