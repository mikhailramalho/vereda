// RUN: -m32 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 8
// RUN: -m64 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 8
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT: Inductive step unavailable: unsupported: .*copying or storing pointers through an unplaced root
// EXPECT-NOT: VERIFICATION SUCCESSFUL
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
unsigned char a[8], b[8];
unsigned char *s;
void init(void) { s = a; }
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
  unsigned char *q = s;
  while (__VERIFIER_nondet_uint()) {
    flip();
    forward(s, s, __VERIFIER_nondet_uint());
    if (b[0] == 200) reach_error();
  }
  return 0;
}
