// Through a pointer, a call returning void does not run a function returning
// int (#775): c->done points at memory nothing initialised, and probe, the
// only address-taken function, must not be taken for it.
// RUN: --unwind 3 --ub-pointer-check=false
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern void __VERIFIER_assert(int);
struct cmd { void (*done)(struct cmd *); };
int spin;
int probe(void *link) {
  __VERIFIER_assert(!spin);
  return 0;
}
struct driver { int (*probe)(void *); } drv = {probe};
void intr(void *dev_id) {
  struct cmd *c = *(struct cmd **)dev_id;
  spin = 1;
  c->done(c);
  spin = 0;
}
int main(void) {
  void *dev;
  intr(dev);
  return drv.probe != 0 ? 0 : 1;
}
