// RUN: -m32 --property-file %S/properties/unreach-call.prp --max-k-step 16
// RUN: -m32 --k-induction --property-file %S/properties/unreach-call.prp --max-k-step 16
// RUN: -m64 --property-file %S/properties/unreach-call.prp --max-k-step 16
// RUN: -m64 --k-induction --property-file %S/properties/unreach-call.prp --max-k-step 16
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: VERIFICATION FAILED
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
extern void reach_error(void);
static int observed;
int main(void) {
 unsigned n=__VERIFIER_nondet_uint();
 __VERIFIER_assume(n>8 && n<12);
 for(unsigned i=0;i<n;++i) {
  if(i==6) __asm__ volatile("movl $1, %0" : "=m"(observed) : : "memory");
  __VERIFIER_assume(observed==0 || observed==1);
 }
 if(!(observed==0 || observed==1)) reach_error();
 return 0;
}
#ifdef VEREDA_NATIVE
unsigned __VERIFIER_nondet_uint(void) { return 10; }
void __VERIFIER_assume(int x) { if(!x) __builtin_trap(); }
void reach_error(void) { __builtin_trap(); }
#endif
