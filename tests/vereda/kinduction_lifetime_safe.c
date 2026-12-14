// RUN: -m32 --k-induction --max-k-step 4
// RUN: -m64 --k-induction --max-k-step 4
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern unsigned __VERIFIER_nondet_uint(void);
extern void *malloc(__SIZE_TYPE__);
extern void free(void *);
int main(void) {
  while (__VERIFIER_nondet_uint()) {
    void *p = malloc(4);
    free(p);
  }
}
