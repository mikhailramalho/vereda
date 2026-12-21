// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 4
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 4
// EXPECT: ^VERIFICATION FAILED$
#include <stdlib.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
extern void (*ext_cb)(void *);

struct box {
  int *ptr;
};

int main(void) {
  struct box *prev = 0;
  while (__VERIFIER_nondet_uint()) {
    int local = 0;
    struct box *cur = calloc(1, sizeof *cur);
    if (!cur)
      break;
    if (ext_cb && prev) {
      prev->ptr = &local;
      ext_cb(prev);
    }
    if (local != 0)
      reach_error();
    prev = cur;
  }
  return 0;
}
