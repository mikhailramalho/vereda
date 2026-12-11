// RUN: -m32 --property termination --max-k-step 4
// RUN: -m64 --property termination --max-k-step 4
// EXPECT: VERIFICATION (UNKNOWN|FAILED)
// EXPECT-NOT: ^TRUE$
// The byte updates wrap, and this sequence repeats after 256 iterations.
// C promotes x before multiplying, so this does not exercise weighted ranking.
// tests/weighted_ranking.cpp multiplies the narrow header phi directly.
int main(void) {
  unsigned char x = 200, y = 200;
  while (3u*x + y > 5) { --x; y += 2; }
}
