// RUN: --k-induction --max-k-step 1100 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
extern unsigned char __VERIFIER_nondet_uchar(void);
extern _Bool __VERIFIER_nondet_bool(void);
extern void reach_error(void);
int main(void) { unsigned char p=__VERIFIER_nondet_uchar(); unsigned short c=0; if(p > 3) return 0; while(__VERIFIER_nondet_bool()){ c++; } if(c == 1000) reach_error(); return 0; }
