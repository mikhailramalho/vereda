// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^TRUE$
// The same integer address must be reconsidered after allocating a new target.
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
extern void __VERIFIER_assume(int);
static int anchor;
static volatile int ticks;
static void *other;
static struct { int *anchor; void *p; } root;
__attribute__((noinline)) static void prepare(void) {
  other = malloc(8);
  __VERIFIER_assume((uintptr_t)other == 0x08000000u);
  uintptr_t address = 0x10000000u;
  memcpy(&root.p, &address, sizeof address);
}
__attribute__((noinline)) static void checkpoint(void) { ++ticks; }
__attribute__((noinline)) static void allocate(void) {
  void *p = malloc(8);
  __VERIFIER_assume((uintptr_t)p == 0x10000000u);
}
int main(void) {
  root.anchor = &anchor;
  prepare();
  checkpoint();
  allocate();
  free(root.p); free(other);
}
