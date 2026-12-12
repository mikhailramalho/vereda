// RUN: -m32 --incremental-bmc --k-induction --property-file %S/properties/unreach-call.prp
// RUN: -m64 --incremental-bmc --k-induction --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The first inner cut hides the outer back edge and the entire minimum loop.
void reach_error(void) { __builtin_trap(); }

int main(int argc, char **argv) {
  if (argc > 10)
    return 0;
  int x[4] = {1, 3, 5, 7}, y[3];
  for (int i = 0; i < 3; ++i) {
    y[i] = 0;
    for (int j = i; j < i + 2; ++j)
      y[i] += x[j];
    y[i] /= 2;
  }
  int min = x[0];
  for (int i = 1; i < 4; ++i)
    if (x[i] < min)
      min = x[i];
  if (y[2] < min)
    reach_error();
  return 0;
}
