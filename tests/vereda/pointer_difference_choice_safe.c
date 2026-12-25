// RUN: --property unreach-call -m64
// RUN: --property unreach-call -m32
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Whichever array p names, end names the same one.
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
struct range { char *begin, *end; };
char a[16], b[16];
int main(void) {
  struct range r;
  r.begin = __VERIFIER_nondet_int() ? a : b;
  unsigned n = __VERIFIER_nondet_int();
  r.end = r.begin + n % 17;
  if (r.end - r.begin > 16) reach_error();
  return 0;
}
