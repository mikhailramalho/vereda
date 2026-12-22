// RUN: -m32 --max-k-step 4 --termination --prune-const-writes
// RUN: -m64 --max-k-step 4 --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: FAILED CHECK: non-termination
int main(void) {
  int *p = __builtin_alloca(sizeof(int));
  *p = 0;
  while (*p < 3)
    ++*p;
}
