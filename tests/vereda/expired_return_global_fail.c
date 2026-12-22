// RUN: -m64 --runtime-checks=false --sanitizer-checks=false --memory-event-checks --memory-leak-check --no-reachable-memory-leak --no-abnormal-memory-leak --prune-const-writes
// RUN: -m32 --runtime-checks=false --sanitizer-checks=false --memory-event-checks --memory-leak-check --no-reachable-memory-leak --no-abnormal-memory-leak --prune-const-writes
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: dereference failure: accessed expired variable pointer

static unsigned char *saved;
extern int __VERIFIER_nondet_int(void);
__attribute__((noinline)) static void save(int choose) {
  unsigned char a, b;
  if (choose) { saved = &a; return; }
  saved = &b;
}
int main(void) {
  save(__VERIFIER_nondet_int());
  return *(volatile unsigned char *)saved;
}
