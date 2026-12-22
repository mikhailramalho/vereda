// RUN: --unwind 1 --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern int __VERIFIER_nondet_int(void);
static int scalar(int x) { return x ^ 3; }
static int scan(char *p, int c) {
  int n = 0;
  while (*p && *p != c) { ++p; ++n; }
  while (*p) { ++p; ++n; }
  return n;
}
int main(void) {
  int size = __VERIFIER_nondet_int();
  if (size < 8) size = 8;
  char a[size];
  for (int i = 0; i < size; ++i) a[i] = 1;
  a[size - 1] = 0;
  int x = scalar(__VERIFIER_nondet_int());
  return scan(a, x) != size - 1;
}
