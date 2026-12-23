// RUN: -m32 --property unreach-call --max-k-step 10
// RUN: -m64 --property unreach-call --max-k-step 10
// EXPECT: ^VERIFICATION FAILED$
extern void reach_error(void);
unsigned a[8], b[8];
int main(void) {
  for (unsigned i = 1; i < 8; ++i) {
    a[i] = b[i - 1];
    b[i] = i;
  }
  if (a[7] != 0)
    reach_error();
}
