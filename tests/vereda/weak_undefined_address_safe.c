// The address of an undefined weak symbol is null or not, but the same at
// every use, and a weak symbol the program or the C library defines has one.
// RUN: --incremental-bmc --k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <assert.h>
extern int __VERIFIER_nondet_int(void);
extern int w __attribute__((weak));
extern int a[4] __attribute__((weak));
extern int f(int) __attribute__((weak));
extern int optind __attribute__((weak));
extern void *malloc(__SIZE_TYPE__) __attribute__((weak));
extern int abs(int) __attribute__((weak));
int d __attribute__((weak)) = 3;
int g(void) __attribute__((weak));
int g(void) { return 1; }
static int *p = &w;
static const struct {
  int n;
  int (*call)(int);
} table[2] = {{1, f}, {2, 0}};
static int sees(void) { return &w != 0; }
int main(void) {
  int first = sees();
  while (__VERIFIER_nondet_int()) {
    assert(sees() == first);
    assert((p != 0) == first);
    assert(table[0].n == 1 && table[0].call == f && !table[1].call);
    if (&w) {
      w = 7;
      assert(*p == 7);
    }
    if (a)
      a[3] = 1;
    if (f)
      f(1);
    assert(&d && g && g() == 1);
    assert(&optind && malloc && abs);
  }
  return 0;
}
