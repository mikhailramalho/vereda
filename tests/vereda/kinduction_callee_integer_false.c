// RUN: --property-file %S/properties/unreach-call.prp -m32 --k-induction --max-k-step 8
// RUN: --property-file %S/properties/unreach-call.prp -m64 --k-induction --max-k-step 8
// The integer-addressed local is private, but a later iteration is unsafe.
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// EXPECT-NOT: Inductive step unavailable
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
unsigned char state = 3;
unsigned turn;
void step(void) {
  unsigned char buf[4] = {1, 1, 1, 1};
  unsigned i = __VERIFIER_nondet_uint() & 3;
  unsigned long addr = (unsigned long)buf;
  unsigned char *p = (unsigned char *)(addr + i);
  *p = 2;
  state = *p + buf[(i + 1) & 3];
  if (++turn == 6)
    reach_error();
}
int main(void) {
  while (__VERIFIER_nondet_uint()) {
    step();
    if (state != 3)
      reach_error();
  }
}
