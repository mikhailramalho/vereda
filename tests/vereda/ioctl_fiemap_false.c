// EXPECT: ^VERIFICATION FAILED$
// FS_IOC_FIEMAP writes extents past the struct fiemap its size bits give,
// so it may write all of the object, as a request of unknown size.
#include <assert.h>
#include <linux/fiemap.h>
#include <linux/fs.h>
#include <sys/ioctl.h>
int main(void) {
  struct {
    struct fiemap f;
    struct fiemap_extent e[1];
  } m = {0};
  m.f.fm_extent_count = 1;
  ioctl(0, FS_IOC_FIEMAP, &m);
  assert(m.e[0].fe_length == 0);
}
