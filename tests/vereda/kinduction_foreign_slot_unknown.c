// RUN: -m32 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 8
// RUN: -m64 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 8
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT: Inductive step unavailable: unsupported: .*writing a loaded pointer's slot
// EXPECT-NOT: VERIFICATION SUCCESSFUL
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
unsigned char a[8], b[8];
struct Slot { unsigned pad; unsigned char *target; };
struct Slot first = {0, a + 7}, second = {0, b + 7};
void update(unsigned char *p) { if (*p < 3) ++*p; }
void forward(struct Slot *s) { update(s->target); }
int main(void) {
  first.target = __VERIFIER_nondet_uint() ? a + 7 : b + 7;
  second.target = __VERIFIER_nondet_uint() ? a + 7 : b + 7;
  while (__VERIFIER_nondet_uint()) {
    *(volatile unsigned char *)&first.target = *(volatile unsigned char *)&first.target;
    forward(&first);
    forward(&second);
    if (a[7] > 3 || b[7] > 3) reach_error();
  }
  return 0;
}
