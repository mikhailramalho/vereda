// RUN: -m32 --property termination --k-induction --max-k-step 32
// RUN: -m64 --property termination --k-induction --max-k-step 32
// EXPECT: ^TRUE$
// Initialization is possible only once. Every later choice counts down.
extern int __VERIFIER_nondet_int(void);
int ready, g;
void init(void) {
  ready = 1;
  g = 3;
}

int main(void) {
  while (1) {
    int x = __VERIFIER_nondet_int();
    if (x && !ready)
      init();
    else if (ready) {
      if (--g <= 0)
        return 0;
    } else
      return 0;
  }
}
