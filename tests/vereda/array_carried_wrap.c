// RUN: -m32 --property unreach-call --unwind 1
// RUN: -m64 --property unreach-call --unwind 1
// EXPECT: Summarised 1 array loop
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern void reach_error(void);
static unsigned a[256];
int main(void) {
  a[0] = ~0u;
  for (unsigned i = 1; i < 256; ++i)
    a[i] = a[i - 1] + 2;
  if (a[255] != 509)
    reach_error();
}
