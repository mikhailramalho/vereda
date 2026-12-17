// RUN: -m64 --k-induction --max-k-step 3 --property-file %S/properties/unreach-call.prp
// RUN: -m32 --k-induction --max-k-step 3 --property-file %S/properties/unreach-call.prp
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern void *__VERIFIER_nondet_pointer(void);
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
extern int scanf(const char *, ...);
int main(void) {
  volatile unsigned untouched = 7;
  int assigned = 0;
  void (*call)(int *) = (void (*)(int *))__VERIFIER_nondet_pointer();
  unsigned input;
  while (__VERIFIER_nondet_uint()) {
    assigned = scanf("%u", &input);
    call(&assigned);
    if (untouched != 7) reach_error();
  }
}
