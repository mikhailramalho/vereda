// RUN: -m32 --property termination --unwind 8
// RUN: -m64 --property termination --unwind 8
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^UNKNOWN$
// EXPECT-NOT: ^TRUE$
// After one step the short circuit skips every remaining access.
int main(void) {
  char text[] = "abcde";
  char *p = text;
  unsigned n = 4;
  while (!n || *p++)
    n = 0;
  return 0;
}
