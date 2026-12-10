// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Nested pointer choices retain exact bounds, including unequal object sizes.
#include <assert.h>
#include <stdint.h>
extern unsigned __VERIFIER_nondet_uint(void);
int g0[2] = { 0, 1 };
int g1[2] = { 1, 2 };
int g2[2] = { 2, 3 };
int g3[2] = { 3, 4 };
int g4[2] = { 4, 5 };
int g5[2] = { 5, 6 };
int g6[2] = { 6, 7 };
int g7[2] = { 7, 8 };
int g8[2] = { 8, 9 };
int g9[2] = { 9, 10 };
int g10[2] = { 10, 11 };
int g11[2] = { 11, 12 };
int g12[2] = { 12, 13 };
int g13[2] = { 13, 14 };
int g14[2] = { 14, 15 };
int g15[2] = { 15, 16 };
int *tab[16] = {g0,g1,g2,g3,g4,g5,g6,g7,g8,g9,g10,g11,g12,g13,g14,g15};
int main(void) {
  unsigned k = __VERIFIER_nondet_uint() & 15;
  uintptr_t a = (uintptr_t)tab[k];
  int *p = (int *)a;
  assert(p[1] == (int)k + 1);
  return 0;
}
