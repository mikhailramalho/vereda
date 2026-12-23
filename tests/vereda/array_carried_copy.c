// RUN: -m32 --incremental-bmc --k-induction --max-k-step 1 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 1 --property-file %S/properties/unreach-call.prp
// EXPECT: Summarised 2 array loop
// EXPECT: ^VERIFICATION SUCCESSFUL$
void reach_error(void) { __builtin_trap(); }

int main(void) {
  int a[2048], b[2048];
  for (int i = 0; i < 2048; ++i)
    a[i] = i ? a[i - 1] : 1;
  for (int i = 0; i < 2048; ++i)
    b[i] = a[i];
  if (b[1024] != a[1024])
    reach_error();
}
