// RUN: -m32 --max-k-step 3 --termination --prune-const-writes
// RUN: -m64 --max-k-step 3 --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: A linear ranking bounds every continuing iteration
// Relative to the pointer origin the counter spans offsets -2,-1,0,1.
void drain(unsigned char *p) {
  unsigned *x = (unsigned *)(p - 2);
  while (*x > 1) {
    --*x;
    p[2] = 1;
  }
}
int main(void) {
  unsigned a[2] = {65538, 0};
  drain((unsigned char *)&a + 2);
  return 0;
}
