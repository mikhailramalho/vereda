// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The loaded pointer may be stored as a pointer or decoded from raw
// integer bytes. Both arms re-encode to the original bits, even at wrap.
#include <stdint.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern unsigned long __VERIFIER_nondet_ulong(void);
extern void __VERIFIER_assert(int);
static union { uintptr_t bits; unsigned char *p; } volatile slot[2048];
static unsigned char a[32];

__attribute__((noinline)) static uintptr_t read_address(unsigned i) {
  return (uintptr_t)slot[i].p;
}

__attribute__((noinline)) static unsigned char *as_pointer(uintptr_t bits) {
  return (unsigned char *)bits;
}

int main(void) {
  uintptr_t bits = __VERIFIER_nondet_ulong();
  unsigned i = __VERIFIER_nondet_uint() & 2047;
  slot[0].p = a;
  slot[1].bits = bits;
  uintptr_t value = read_address(i);
  __VERIFIER_assert(value == (i == 0 ? (uintptr_t)a : i == 1 ? bits : 0));
  __VERIFIER_assert((uintptr_t)as_pointer(value + 7) == value + 7);
}
