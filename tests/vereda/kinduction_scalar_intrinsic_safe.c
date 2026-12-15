// RUN: -m32 --k-induction --max-k-step 3 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --k-induction --max-k-step 3 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Proved by k-induction
// EXPECT-NOT: Inductive step unavailable
#include <stdio.h>
#include <string.h>
extern void *__VERIFIER_nondet_pointer(void);
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
static unsigned long long state;
static __attribute__((noinline)) void record(unsigned long long value) { state = value; }
int main(void) {
  void (*callback)(int *) = (void (*)(int *))__VERIFIER_nondet_pointer();
  int observed = 0;
  unsigned iteration = 0;
  while (__VERIFIER_nondet_uint()) {
    if (iteration == 0) callback(&observed);
    if (iteration == 0) printf("x%n", &observed);
    if (iteration == 0) record(__builtin_bswap32(__VERIFIER_nondet_uint()) & 1u);
    if (state > 1) reach_error();
    ++iteration;
  }
  return 0;
}
#ifdef VEREDA_NATIVE
#include <stdlib.h>
void reach_error(void) { exit(1); }
static void native_callback(int *p) { *p = 1; }
void *__VERIFIER_nondet_pointer(void) { return (void *)native_callback; }
unsigned __VERIFIER_nondet_uint(void) {
  static unsigned calls;
  return calls++ < 32;
}
#endif
