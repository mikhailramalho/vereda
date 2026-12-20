// RUN: --property-file %S/properties/valid-memsafety.prp -m32 --k-induction --max-k-step 3
// RUN: --property-file %S/properties/valid-memsafety.prp -m64 --k-induction --max-k-step 3
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// Fresh physical storage cannot revive the old stack object's identity.
extern unsigned __VERIFIER_nondet_uint(void);
int *saved;
volatile int sink;
__attribute__((noinline)) void publish(void) {
  int local = 7;
  saved = &local;
}
int main(void) {
  while (__VERIFIER_nondet_uint()) {
    publish();
    sink = *saved;
  }
  return 0;
}
