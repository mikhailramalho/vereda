// RUN: -m32 --property unreach-call --max-k-step 1
// RUN: -m64 --property unreach-call --max-k-step 1
// EXPECT: Summarised 1 array loop
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern void reach_error(void);
unsigned a[42], b[42], c[42];
int main(void) {
  a[0] = a[41] = b[0] = b[41] = c[3] = 1;
  a[7] = b[7] = c[7] = 2;
  for (unsigned i = 1; i < 41; ++i) {
    a[i] = 0;
    b[i] = 0;
    if (i != 3)
      c[i] = 0;
  }
  if (a[0] != 1 || a[41] != 1 || b[0] != 1 || b[41] != 1 ||
      c[3] != 1 || a[7] || b[7] || c[7])
    reach_error();
}
