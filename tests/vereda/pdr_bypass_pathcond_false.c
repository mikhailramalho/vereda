// RUN: --k-induction --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
extern unsigned char __VERIFIER_nondet_uchar(void);
extern _Bool __VERIFIER_nondet_bool(void);
extern void reach_error(void);
/* FALSE via bypass (p=50); loop entry needs p(p+1) odd: impossible */
int main(void){ unsigned char p=__VERIFIER_nondet_uchar(); unsigned char x=0;
 if ((unsigned char)(p*p+p) & 1) { while (__VERIFIER_nondet_bool()) { x=(x+1)&15; } }
 if (p == 50 && x == 0) reach_error(); return 0; }
