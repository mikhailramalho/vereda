// RUN: -m32 --k-induction --max-k-step 5
// RUN: -m64 --k-induction --max-k-step 5
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assert(int);
int status;
void set(void) { status = 1; }
void loop(void) {
  while (__VERIFIER_nondet_int()) {
    if (status < 2) ++status;
    __VERIFIER_assert(status < 3);
  }
}
int main(void) { set(); loop(); return 0; }
