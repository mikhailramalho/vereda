// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_MEMTRACK$
// Identical address bytes in two slots, but different facts at distinct returns.
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
extern int __VERIFIER_nondet_int(void);
extern unsigned long __VERIFIER_nondet_ulong(void);
extern void __VERIFIER_assume(int);
static int anchor;
static volatile int ticks_a, ticks_b;
static struct { int *anchor; void *p, *q; } root;
__attribute__((noinline)) static void checkpoint_a(void) { ++ticks_a; }
__attribute__((noinline)) static void checkpoint_b(void) { ++ticks_b; }
__attribute__((noinline)) static void prepare(void) {
  void *p = malloc(8);
  __VERIFIER_assume((uintptr_t)p == 0x10000000u);
  uintptr_t address = __VERIFIER_nondet_ulong();
  root.anchor = &anchor;
  memcpy(&root.p, &address, sizeof address);
  memcpy(&root.q, &address, sizeof address);
  p = 0;
  if (__VERIFIER_nondet_int()) {
    __VERIFIER_assume(address == 0x10000000u);
    checkpoint_a();
  } else {
    __VERIFIER_assume(address == 0x10000009u);
    checkpoint_b();
  }
}
int main(void) { prepare(); abort(); }
