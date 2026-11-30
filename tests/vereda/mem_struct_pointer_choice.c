// RUN: -m64 --unwind 5
// RUN: -m32 --unwind 5
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern unsigned char __VERIFIER_nondet_uchar(void);
extern void __VERIFIER_assert(int);
struct s { unsigned char *p; long n; };
int main(void) {
  unsigned char a[2] = {1, 1}, b[2] = {1, 1}, c[2] = {1, 1};
  unsigned g = __VERIFIER_nondet_uchar() & 1, h = __VERIFIER_nondet_uchar() & 1, i = __VERIFIER_nondet_uchar() & 1;
  struct s x = {a, __VERIFIER_nondet_uchar()}, y = {b, __VERIFIER_nondet_uchar()}, z = {c, __VERIFIER_nondet_uchar()};
  struct s w = g ? x : h ? y : z;
  __VERIFIER_assert(w.p[i] == 1);
}
