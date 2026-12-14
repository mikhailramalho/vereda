// RUN: -m32 --property-file %S/properties/termination.prp --unwind 1
// RUN: -m64 --property-file %S/properties/termination.prp --unwind 1
// EXPECT: ^TRUE$
#include <stdlib.h>
extern int __VERIFIER_nondet_int(void);
int main(void) {
 int n=__VERIFIER_nondet_int(); if(n<1) return 0;
 char *a=malloc(n); if(!a) return 0;
 for(int j=0;j<n;j++) a[j]=1;
 a[n-1]=0;
 unsigned i=0; while(a[i]) i++;
 free(a); return 0;
}
// Vereda: unmet EXPECT: ^TRUE$
// MODE: FUTURE
// Vereda: verdict FAILED
