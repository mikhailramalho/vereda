// RUN: --property unreach-call -m32 --k-induction --max-k-step 3
// RUN: --property unreach-call -m64 --k-induction --max-k-step 3
// EXPECT: k-induction with allocation in the loop or its calls
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// Even part of a self-link can leave the frame through a second argument.
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
unsigned state = 2;
unsigned char saved;
void link_pair(void **p, unsigned char *bytes) {
  *p = p;
  saved = *bytes;
}
void step(void) {
  void *link;
  link_pair(&link, (unsigned char *)&link);
  state = (saved & 1) + 2;
}
int main(void) {
  while (__VERIFIER_nondet_uint()) {
    step();
    if (state > 3) reach_error();
  }
}
