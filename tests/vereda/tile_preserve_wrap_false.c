// RUN: -m32 --unwind 1 --property unreach-call
// EXPECT: Summarised 1 array loop
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: unwinding assertion loop
extern void reach_error(void);
unsigned a[3];
int main(void) {
  // 2^30 elements span the address space. The last iteration writes
  // cell zero back unchanged, preserving the first iteration's update.
  for (unsigned i = 0; i <= (1u << 30) / 3; ++i) {
    a[3*i] = i + 42;
    a[3*i+1] = a[3*i+1];
    a[3*i+2] = a[3*i+2];
  }
  if (a[0] != 0) reach_error();
}
