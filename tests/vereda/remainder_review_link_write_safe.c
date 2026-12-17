// RUN: -m32 --max-k-step 16
// RUN: -m64 --max-k-step 16
// RUN: -m32 --k-induction --max-k-step 16
// RUN: -m64 --k-induction --max-k-step 16
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: VERIFICATION FAILED
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
extern void reach_error(void);
int main(void) {
 unsigned n=__VERIFIER_nondet_uint();
 __VERIFIER_assume(n>8 && n<12);
 struct node {struct node *next;}; struct node a,b; a.next=&b; b.next=&b; struct node *p=&a;
 for(unsigned i=0;i<n;++i) { if(i==6) { b.next=&a; a.next=&a; } p=p->next; }
 if(!(p==&a)) reach_error();
 return 0;
}
#ifdef VEREDA_NATIVE
unsigned __VERIFIER_nondet_uint(void) { return 10; }
void __VERIFIER_assume(int x) { if(!x) __builtin_trap(); }
void reach_error(void) { __builtin_trap(); }
#endif
