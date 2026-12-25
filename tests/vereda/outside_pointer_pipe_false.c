// RUN: --property unreach-call --incremental-bmc
// EXPECT: ^VERIFICATION FAILED$
// Written to a file descriptor and read back.
void reach_error(void);
long write(int, const void *, unsigned long);
long read(int, void *, unsigned long);
int pipe(int *);
static int secret = 256;
static int *p = &secret;
int main(void) {
  if (p != &secret)
    return 0;
  int fd[2];
  int *q = 0;
  if (pipe(fd) || write(fd[1], &p, sizeof p) != sizeof p || read(fd[0], &q, sizeof q) != sizeof q)
    return 0;
  if (q)
    *q = 1;
  if (secret != 256)
    reach_error();
  return 0;
}
