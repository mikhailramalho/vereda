// RUN: -m32 --max-k-step 1 --termination --prune-const-writes
// RUN: -m64 --max-k-step 1 --termination --prune-const-writes
// RUN: -m32 -DROTATE --max-k-step 1 --termination --prune-const-writes
// RUN: -m64 -DROTATE --max-k-step 1 --termination --prune-const-writes
// RUN: -m32 -DREVERSE --max-k-step 1 --termination --prune-const-writes
// RUN: -m64 -DREVERSE --max-k-step 1 --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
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
