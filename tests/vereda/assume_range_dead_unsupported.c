// RUN: --unwind 2
// EXPECT: ^VERIFICATION UNKNOWN: incomplete:
// A sequential prefix may unwind before spawn, but cutting the bound is not
// a program violation and cannot certify a threaded program as safe.
extern void __VERIFIER_assume(int);
extern int pthread_create(void *, const void *, void *(*)(void *), void *);
void *run(void *p) { return p; }
int main(int argc, char **argv) {
  __VERIFIER_assume(argc >= 0 && argc < 8);
  for (int c = 0; c < argc; c++)
    __VERIFIER_assume(argv[c] != 0);
  for (int i = 1; i < argc; i++)
    pthread_create(0, 0, run, argv[i]);
  return 0;
}
