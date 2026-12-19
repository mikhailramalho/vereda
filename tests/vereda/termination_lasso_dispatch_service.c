// RUN: -m32 --property termination --max-k-step 9
// RUN: -m64 --property termination --max-k-step 9
// EXPECT: ^FALSE_TERMINATION$
// EXPECT: repeated loop-header state
extern int __VERIFIER_nondet_int(void);
struct request { int cmd; int value; };
extern int service(struct request *);
int main(void) {
  struct request r;
  while (1) {
    switch (__VERIFIER_nondet_int()) {
    case 0:
      return 0;
    case 1:
      r.cmd = __VERIFIER_nondet_int();
      if (service(&r))
        return 0;
      break;
    default:
      break;
    }
  }
}
