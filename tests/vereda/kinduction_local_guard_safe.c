// RUN: --property-file %S/properties/unreach-call.prp -m32 --k-induction --max-k-step 2
// RUN: --property-file %S/properties/unreach-call.prp -m64 --k-induction --max-k-step 2
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);

static void step(int index) {
  unsigned table[6];
  if ((unsigned)index >= 6) return;
  unsigned *p = (unsigned *)((unsigned long)table + (long)index * sizeof(unsigned));
  *p = 7;
  if (table[index] != 7) reach_error();
}

int main(void) {
  while (__VERIFIER_nondet_uint())
    step(__VERIFIER_nondet_uint());
  return 0;
}
