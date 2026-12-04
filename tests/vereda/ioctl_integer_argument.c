// EXPECT: ^VERIFICATION SUCCESSFUL$
// FICLONE passes a descriptor, and an _IO request nothing: no pointer to check.
#include <linux/fs.h>
#include <sys/ioctl.h>
int main(void) {
  ioctl(1, FICLONE, 0);
  ioctl(1, _IO('D', 0));
}
