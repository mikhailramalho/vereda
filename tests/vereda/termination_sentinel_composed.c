// RUN: --unwind 1 --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern int __VERIFIER_nondet_int(void);
static int forward(char *p) {
  long n = 0;
  while (p[n] && p[n] != 'x') { ++n; }
  return n;
}
static int again(char *p) {
  int n = 0;
  while (*p) { ++p; ++n; }
  return n;
}
int main(void) {
  int size = __VERIFIER_nondet_int();
  if (size < 8) size = 8;
  char a[size];
  for (int i = 0; i < size; ++i) a[i] = 1;
  a[size - 1] = 0;
  int n = forward(a);
  return again(a) != n;
}
