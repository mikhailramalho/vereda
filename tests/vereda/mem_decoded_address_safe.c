// RUN: -m64 --unwind 1 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdint.h>
#ifdef NATIVE_TEST
#include <stdlib.h>
static uintptr_t native_address;
uintptr_t __VERIFIER_nondet_ulong(void) { return native_address; }
void reach_error(void) { _Exit(1); }
#else
extern unsigned long __VERIFIER_nondet_ulong(void);
extern void reach_error(void);
#endif
#define OBJECT(n) static unsigned char g##n[64];
OBJECT(0) OBJECT(1) OBJECT(2) OBJECT(3)
OBJECT(4) OBJECT(5) OBJECT(6) OBJECT(7)
OBJECT(8) OBJECT(9) OBJECT(10) OBJECT(11)
OBJECT(12) OBJECT(13) OBJECT(14) OBJECT(15)
static unsigned char *volatile exposed[] = {
  g0, g1, g2, g3, g4, g5, g6, g7,
  g8, g9, g10, g11, g12, g13, g14, g15
};
// Keep the conversions across a call boundary, as in the driver callbacks;
// LLVM would cancel adjacent inttoptr/ptrtoint instructions in one function.
__attribute__((noinline)) static unsigned char *field(unsigned char *p, uintptr_t n) {
  return (unsigned char *)((uintptr_t)p + n);
}
int main(void) {
#ifdef NATIVE_TEST
  native_address = (uintptr_t)g1;
#endif
  // Keep the address opaque: a complete range decode has many exposed objects
  // and an outside arm, and each CIL-style field access encodes it again.
  uintptr_t start = __VERIFIER_nondet_ulong();
  unsigned char *p = field((unsigned char *)start, 7);
  p = field(p, 9);
  if ((uintptr_t)p != start + 16) reach_error();
  return exposed[0] == 0;
}
