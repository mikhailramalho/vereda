// RUN: -m32 --property termination --max-k-step 3
// RUN: -m64 --property termination --max-k-step 3
// EXPECT: (repeated loop-header state|reachable closed recurrent set)
// EXPECT: ^FALSE_TERMINATION$
// Retaining an unread address as compiler metadata must not insert an
// executable pointer conversion before the recurrent-state audit.
extern int w __attribute__((weak));
static const __UINTPTR_TYPE__ address __attribute__((used)) = (__UINTPTR_TYPE__)&w;
extern int __VERIFIER_nondet_int(void);
int main(void) {
  while (__VERIFIER_nondet_int()) {
  }
}
