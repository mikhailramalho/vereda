// RUN: -m32 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 8
// RUN: -m64 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 8
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT: Inductive step unavailable: unsupported: .*foreign callee pointer
// EXPECT-NOT: VERIFICATION SUCCESSFUL
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
unsigned char a[8], b[8];
unsigned char *s;
void init(void) { s = a; }
unsigned char *snapshot(void) { return s; }
void flip(void) { s = b; }
void update(unsigned char *p) { ++*p; }
void forward(unsigned char *x, unsigned char *y, unsigned n) {
  unsigned char *p;
  if (n) { p = x; n = __VERIFIER_nondet_uint(); }
  else { p = y; n = __VERIFIER_nondet_uint(); }
  update(p);
}
int main(void) {
  init();
  unsigned char *q = snapshot();
  flip();
  while (__VERIFIER_nondet_uint()) {
    forward(q, q, __VERIFIER_nondet_uint());
    if (a[0] == 200) reach_error();
  }
  return 0;
}
