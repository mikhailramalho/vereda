// Feasible twin of opaque_escape_indirect_safe.c: the unknown-target fallback
// can run when x == 2, letting outside code retain h and d across ext() calls
// and rewrite d->fast (#2245).
// RUN: -m32 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// RUN: -m64 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
extern void reach_error(void);
extern long __VERIFIER_nondet_long(void);
extern void *malloc(unsigned long);
extern int ext(void);

struct dev {
  _Bool fast;
};

struct holder {
  int (*notify)(struct holder *);
  struct dev *dev;
};

static int dummy(struct holder *h) {
  (void)h;
  return 0;
}

int main(void) {
  struct dev *d = malloc(sizeof *d);
  struct holder *h = malloc(sizeof *h);
  if (!d || !h)
    return 0;
  d->fast = __VERIFIER_nondet_long();
  _Bool before = d->fast;
  h->dev = d;
  h->notify = dummy;
  unsigned long x = __VERIFIER_nondet_long();
  if (x * x == 4)
    h->notify = (int (*)(struct holder *))0x1234;
  h->notify(h);
  ext();
  ext();
  if (before != d->fast)
    reach_error();
  return 0;
}
