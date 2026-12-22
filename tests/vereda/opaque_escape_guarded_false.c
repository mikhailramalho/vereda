// Feasible twin of opaque_escape_guarded_safe.c: ext2(d) can run when x == 2,
// so the later ext() call may rewrite d->fast (#2245).
// RUN: -m32 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// RUN: -m64 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
extern void reach_error(void);
extern long __VERIFIER_nondet_long(void);
extern void *malloc(unsigned long);
extern int ext(void);
extern int ext2(void *);

struct dev {
  void *driver;
  _Bool fast;
};

int main(void) {
  struct dev *d = malloc(sizeof *d);
  if (!d)
    return 0;
  d->fast = __VERIFIER_nondet_long();
  _Bool before = d->fast;
  unsigned long x = __VERIFIER_nondet_long();
  if (x * x == 4)
    ext2(d);
  ext();
  if (before != d->fast)
    reach_error();
  return 0;
}
