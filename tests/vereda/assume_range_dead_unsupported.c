// RUN: --unwind 2
// EXPECT: ^VERIFICATION UNKNOWN: unsupported: loops in threaded programs
// This used to report the first loop's unwinding assertion under --unwind 2
// before reaching the create in the second loop (#120). The finite SC
// milestone excludes threaded programs with reached loops, including loops
// before the first create. Per-thread unwinding belongs to the next milestone.
// esbmc-unix2/23_picosat-846_01 has this shape, with option parsing in the
// second loop.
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
