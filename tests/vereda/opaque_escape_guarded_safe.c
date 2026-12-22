// An opaque call on an infeasible branch does not expose its argument to a
// later opaque call on the merged path (#2245).
// RUN: -m32 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// RUN: -m64 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: ^VERIFICATION FAILED$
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
  if (x * x == 2)
    ext2(d);
  ext();
  if (before != d->fast)
    reach_error();
  return 0;
}
