// RUN: -m32 --property termination --max-k-step 4
// RUN: -m64 --property termination --max-k-step 4
// EXPECT: ^TRUE$
// EXPECT-NOT: FALSE_TERMINATION
int main(void) {
  int *p = __builtin_alloca(sizeof(int));
  *p = 0;
  while (*p < 3)
    ++*p;
}
