// RUN: -m32 --property termination --max-k-step 1
// RUN: -m64 --property termination --max-k-step 1
// RUN: -m32 -DROTATE --property termination --max-k-step 1
// RUN: -m64 -DROTATE --property termination --max-k-step 1
// RUN: -m32 -DREVERSE --property termination --max-k-step 1
// RUN: -m64 -DREVERSE --property termination --max-k-step 1
// EXPECT: ^TRUE$
extern int __VERIFIER_nondet_int(void);
int main(void) {
  int x = __VERIFIER_nondet_int();
#ifdef ROTATE
  int a = 3, b = 4;
  while (x >= 0) {
    x -= a;
    int save = a;
    a = b + 1;
    b = save + 1;
  }
#else
  int d = __VERIFIER_nondet_int();
  while (x >= 0) {
#ifdef REVERSE
    x += d;
    --d;
#else
    x -= d;
    ++d;
#endif
  }
#endif
}
