// RUN: --k-induction --max-k-step 256 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
extern unsigned char __VERIFIER_nondet_uchar(void);
extern _Bool __VERIFIER_nondet_bool(void);
extern void reach_error(void);
int main(void) { unsigned long long x=0; unsigned char c=0; while(__VERIFIER_nondet_bool()){ x += 1ULL<<40; c++; if((x >> 40) == 130 && c == 130) reach_error(); } return 0; }
