// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
#include <stdint.h>
extern unsigned __VERIFIER_nondet_uint(void);
void reach_error(void) { __builtin_abort(); }

// Distinct globals keep the 128 object bases of the survey probe.
#define TWO(F, p) F(p##0) F(p##1)
#define FOUR(F, p) TWO(F, p##0) TWO(F, p##1)
#define EIGHT(F, p) FOUR(F, p##0) FOUR(F, p##1)
#define SIXTEEN(F, p) EIGHT(F, p##0) EIGHT(F, p##1)
#define BLOCK(F, p) SIXTEEN(F, p##0) SIXTEEN(F, p##1)
#define HALF(F, p) BLOCK(F, p##0) BLOCK(F, p##1)
#define OBJECTS(F) HALF(F, g0) HALF(F, g1)
#define DECLARE(g) static unsigned g;
OBJECTS(DECLARE)

int main(void) {
  unsigned *table[128];
  unsigned i = 0, sum = 0;
#define INIT(g) g = __VERIFIER_nondet_uint(); table[i++] = &g;
  OBJECTS(INIT)
#define READ() sum += *(unsigned *)(uintptr_t)table[__VERIFIER_nondet_uint() % 128];
  READ() READ() READ() READ() READ() READ() READ() READ()
  if (sum == 123456789 && !__VERIFIER_nondet_uint())
    reach_error();
}
