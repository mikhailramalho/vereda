// RUN: -m32 --property unreach-call --max-k-step 1
// RUN: -m64 --property unreach-call --max-k-step 1
// EXPECT: ^VERIFICATION FAILED$
extern void reach_error(void);
unsigned a[500], b[500];
int main(void) {
  for (unsigned i = 0; i < 500; ++i) {
    a[i] = i;
    b[i] = a[i] + 1;
    if (b[i] == 317)
      reach_error();
  }
}
