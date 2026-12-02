// open, write, close, perror and munmap have models (#719): each returns a
// result in its valid range and writes nothing the program can see, so the
// buffer and a global stay as they were, and no call is bodyless.
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: no body for function
#include <fcntl.h>
#include <stdio.h>
#include <sys/mman.h>
#include <unistd.h>
extern void __VERIFIER_assert(int);

int g = 5;

int main(void) {
  char buf[4] = "abc";
  int fd = open("out", O_WRONLY | O_CREAT, 0644);
  __VERIFIER_assert(fd >= -1);
  if (fd < 0) {
    perror("open");
    perror(0);
  } else {
    ssize_t n = write(fd, buf, 3);
    __VERIFIER_assert(n >= -1 && n <= 3);
    int c = close(fd);
    __VERIFIER_assert(c == 0 || c == -1);
  }
  int m = munmap(buf, sizeof buf);
  __VERIFIER_assert(m == 0 || m == -1);
  __VERIFIER_assert(g == 5 && buf[0] == 'a' && buf[3] == 0);
  return 0;
}
