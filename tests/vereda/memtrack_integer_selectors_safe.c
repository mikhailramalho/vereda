// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^TRUE$
// Recover two heap roots from integer address choices without static/stack alternatives.
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int);
static int anchor;
static struct { int *anchor; void *p, *q; } root;
__attribute__((noinline)) static void prepare(void) {
  void *a = malloc(8), *b = malloc(8);
  __VERIFIER_assume((uintptr_t)a == 0x08000000u);
  __VERIFIER_assume((uintptr_t)b == 0x10000000u);
  int choose = __VERIFIER_nondet_int();
  uintptr_t first = choose ? 0x08000000u : 0x10000000u;
  uintptr_t second = choose ? 0x10000000u : 0x08000000u;
  root.anchor = &anchor;
  memcpy(&root.p, &first, sizeof first);
  memcpy(&root.q, &second, sizeof second);
}
int main(void) { prepare(); abort(); }
