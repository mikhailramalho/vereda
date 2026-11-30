// RUN: -m64 --unwind 3 --no-unwinding-assertions
// RUN: -m32 --unwind 3 --no-unwinding-assertions
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The pointer field of a nested choice of structs must keep every array it
// may name as a read candidate (#613).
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
