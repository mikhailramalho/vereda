// RUN: -m32 --property termination --unwind 8
// RUN: -m64 --property termination --unwind 8
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^UNKNOWN$
// EXPECT-NOT: ^TRUE$
// A reset after a match can repeat the same inner scan forever.
int main(void) {
  char text[] = "abaac";
  char *p = text;
  do {
    do {
      if (!*p++)
        return 0;
    } while (p[-1] != 'a');
    if (*p == 'b')
      p = text;
  } while (*p != 'c');
  return 0;
}
