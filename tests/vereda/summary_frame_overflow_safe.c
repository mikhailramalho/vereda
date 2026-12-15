// RUN: -m32 --ub-signed-overflow-check --solver z3
// RUN: -m64 --ub-signed-overflow-check --solver z3
// EXPECT: Summarised 1 array loop
// EXPECT: Walk time: .*\(0 checks,
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Reduced from esbmc-nonz3/overflow_12_adpcm. The overflow check stays
// decidable from the stored values at a free index. Keep the summary.
static int a[6] = {1, 2, 3, 4, 5, 6};
__attribute__((noinline)) void scale(int *p) {
  for (int i = 0; i < 6; ++i)
    p[i] = p[i] * 255;
}
int main(void) {
  scale(a);
  scale(a);
  return 0;
}
