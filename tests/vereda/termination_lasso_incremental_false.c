// RUN: --property termination --incremental-bmc
// EXPECT: ^FALSE_TERMINATION$
// EXPECT-NOT: ^TRUE$
int main(void) {
  unsigned x = 1;
  while (x) x ^= 3u;
  return 0;
}
