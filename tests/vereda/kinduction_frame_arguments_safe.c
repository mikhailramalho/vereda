// RUN: -m32 --k-induction --max-k-step 3 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// RUN: -m64 --k-induction --max-k-step 3 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
struct pair { void *first, *second; };
unsigned state = 2;

void ignore(void *ptr, ...) {}
void link_pair(struct pair *p) {
  p->first = p;
  *(void **)((unsigned long)p + sizeof(void *)) = p;
}
void submit(unsigned *value) {
  struct pair link, args;
  link_pair(&link);
  args.first = value;
  ignore(link.second, &args);
}
void step(void) {
  unsigned value = 2;
  submit(&value);
  state = value;
}
int main(void) {
  while (__VERIFIER_nondet_uint()) {
    step();
    if (state != 2) reach_error();
  }
}
