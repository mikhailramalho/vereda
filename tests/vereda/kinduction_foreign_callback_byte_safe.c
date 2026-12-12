// RUN: -m32 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 8
// RUN: -m64 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 8
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdint.h>

extern void *__VERIFIER_nondet_pointer(void);
extern void reach_error(void);

unsigned char first[11], second[11];

void update(void *usage) {
  unsigned char *type = (unsigned char *)((uintptr_t)usage + 10);
  ++*type;
}

int main(void) {
  void *usage = __VERIFIER_nondet_pointer();
  if (usage != first && usage != second)
    return 0;
  for (unsigned i = 0; i < 3; ++i) {
    update(usage);
    if (second[10] > 3)
      reach_error();
  }
  return 0;
}
