// Reading d[d[k]] after the copy reads the copy again while its first read is
// still being built. With 44 reads before it, the nested read is the one that
// grows the table of source bytes, which AddressSanitizer reported as a use
// after free in Vereda.
// RUN: --unwind 100
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <assert.h>
#include <string.h>
#include <stdlib.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern unsigned char __VERIFIER_nondet_uchar(void);
#define N 44
#define SZ 2048
int main(){
  unsigned char *A=malloc(SZ),*B=malloc(SZ),*C=malloc(SZ),*S1=malloc(SZ),*S2=malloc(SZ);
  if(!A||!B||!C||!S1||!S2) return 0;
  for(int i=0;i<SZ;i++){S1[i]=0;S2[i]=0;}
  for(int i=0;i<8;i++){S1[i]=__VERIFIER_nondet_uchar()&7;S2[i]=__VERIFIER_nondet_uchar()&7;}
  unsigned char o1[8],o2[8]; for(int i=0;i<8;i++){o1[i]=S1[i];o2[i]=S2[i];}
  unsigned x=__VERIFIER_nondet_uint(), y=__VERIFIER_nondet_uint();
  unsigned char *d = y==0?A:y==1?B:C;
  unsigned char *s = x<5?S1:S2;
  memcpy(d,s,SZ);
  unsigned i=__VERIFIER_nondet_uint();
  if(i>=2000 || i<200) return 0;
  d[i]=77;
  unsigned t=0;
  for(int j=0;j<N;j++) t+=d[100+j];
  unsigned k=x<5?1:2;
  unsigned z=d[k];
  unsigned w=d[z];
  unsigned v=d[w];
  assert(t==0);
  unsigned char *o=x<5?o1:o2;
  assert(z==o[k]); assert(w==o[z]); assert(v==o[w]);
  return 0;
}
