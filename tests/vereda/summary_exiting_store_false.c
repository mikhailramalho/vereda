// RUN: -m32 --property valid-memsafety --incremental-bmc --max-k-step 1
// RUN: -m64 --property valid-memsafety --incremental-bmc --max-k-step 1
// EXPECT: Summarised
// EXPECT: ^VERIFICATION FAILED$
// The one-past store is the last visit. Earlier writes are in bounds.
unsigned char a[10000];
int main(void) {
  unsigned char *p = a;
  unsigned n = 10001;
  do {
    *p++ = 7;
  } while (--n);
}
