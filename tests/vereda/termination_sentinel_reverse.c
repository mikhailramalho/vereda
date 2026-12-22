// RUN: --unwind 1 --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern int __VERIFIER_nondet_int(void);
static int scan(char *p) {
  int n = 0;
  while (*p) { --p; ++n; }
  return n;
}
int main(void) {
  int size = __VERIFIER_nondet_int();
  if (size < 8) size = 8;
  char a[size];
  for (int i = 0; i < size; ++i) a[i] = 1;
  a[size / 2] = 0;
  return scan(a + size - 1) != size - 1 - size / 2;
}
