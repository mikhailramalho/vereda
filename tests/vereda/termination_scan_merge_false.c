// RUN: -m32 --property termination --unwind 8
// RUN: -m64 --property termination --unwind 8
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^UNKNOWN$
// EXPECT-NOT: ^TRUE$
// The unchanged pointer reaches a backedge on a match.
int main(void) {
  char text[] = "abcde";
  char *p = text;
  while (*p) {
    char *q = p;
    if (*q == 'd')
      continue;
    p++;
  }
  return 0;
}
