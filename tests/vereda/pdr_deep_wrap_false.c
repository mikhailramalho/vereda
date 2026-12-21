// RUN: --k-induction --max-k-step 256 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
extern unsigned char __VERIFIER_nondet_uchar(void);
extern _Bool __VERIFIER_nondet_bool(void);
extern void reach_error(void);
int main(void) { unsigned char x=0,c=0; while(__VERIFIER_nondet_bool()){ x++; c++; if ((unsigned char)(x*x) == 0 && c > 200) reach_error(); } return 0; }
