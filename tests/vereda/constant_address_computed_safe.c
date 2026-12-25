// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// As constant_address_computed_false.c, with the write put back.
#include <stdint.h>
extern void abort(void);
extern int __VERIFIER_nondet_int(void);
void reach_error(void) { abort(); }
static int private;
static int *slot;
static uintptr_t word;
int main(void) {
  slot = (int *)-1;
  slot = &private;
  word = (uintptr_t)slot ^ 0x5555;
  if (__VERIFIER_nondet_int()) {
    int *p = (int *)(word ^ 0x5555);
    *p = 1;
    *p = 0;
  }
  if (private)
    reach_error();
  return 0;
}
