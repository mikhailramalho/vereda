// RUN: --k-induction --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
extern void abort(void);
extern void reach_error(void);
extern void __VERIFIER_assume(int);
extern unsigned char __VERIFIER_nondet_uchar(void);
extern char __VERIFIER_nondet_char(void);
extern _Bool __VERIFIER_nondet_bool(void);
#define ERR reach_error()
#define ERRP reach_error()
#define ERRX reach_error()
#define BREAK break
#define RETURN return 0
#define RETURNP return 0
#define ABORT abort()
#define ASSUME(c) __VERIFIER_assume(c)
#define ASSUMEP(c) __VERIFIER_assume(c)
#define CHK
static void check(int c) { if (!c) reach_error(); }

static unsigned char h0(unsigned char a, unsigned char b) { if (a > b) return a - b; return (unsigned char)(a ^ (b + 1)); }
static int h1(int a, int b) { int c = a & 15; if (c == (b & 15)) return c + 1; return b - a; }

int main(void) {
  unsigned char p = __VERIFIER_nondet_uchar();
  short v0;
  unsigned char v1;

  v0 = p; v1 = ((short)(((-128 ^ 1) - ((unsigned short)(128)))));
  if (((((short)(16)) - (205 - p)) >= h0(2, (p / 2)))) while (1) {
    unsigned char x0 = __VERIFIER_nondet_uchar();
    if (((x0 | x0) < v1) && (0 >= 7)) ABORT; if (((((100 > 256) && (x0 <= 256)) ? ((_Bool)(127)) : (3 ^ x0)) >= 255)) ERR; if ((((3 - 256) * v0) < 12)) ERR; v0 = 15; v1 = (v1 + v1) & 15; v0 = x0;
  }
  if ((((256 ^ v1) - v1) > 100)) ERRX;
  return 0;
}
