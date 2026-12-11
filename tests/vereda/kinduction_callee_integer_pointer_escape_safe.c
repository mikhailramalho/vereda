// RUN: --property-file %S/properties/unreach-call.prp -m32 --k-induction --max-k-step 8
// RUN: --property-file %S/properties/unreach-call.prp -m64 --k-induction --max-k-step 8
// A bounded inttoptr result must itself pass capture tracking.
// EXPECT: k-induction with allocation in the loop or its calls
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT-NOT: VERIFICATION SUCCESSFUL
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
unsigned char state = 3;
unsigned char *saved;
void step(void) {
  unsigned char buf[4] = {1, 1, 1, 1};
  unsigned i = __VERIFIER_nondet_uint() & 3;
  unsigned long addr = (unsigned long)buf;
  unsigned char *p = (unsigned char *)(addr + i);
  saved = p;
  *p = 2;
  state = *p + buf[(i + 1) & 3];
}
int main(void) {
  while (__VERIFIER_nondet_uint()) {
    step();
    if (state != 3)
      reach_error();
  }
}
