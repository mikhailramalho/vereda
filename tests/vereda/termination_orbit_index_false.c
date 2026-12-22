// RUN: -m32 --max-k-step 1 --termination --prune-const-writes
// RUN: -m64 --max-k-step 1 --termination --prune-const-writes
// EXPECT: ^(FAILED CHECK: non-termination|(?:VERIFICATION UNKNOWN.*|FAILED CHECK: unwinding))$
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
static void scan(char *s) {
  unsigned long i = 0;
  while (s[i])
    i = (i + 2) & 3;
}
int main(void) {
  char a[4];
  a[0] = a[2] = 1;
  a[3] = 0;
  scan(a);
}
