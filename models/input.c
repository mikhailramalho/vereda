// Models of byte input through unknown file descriptors, and of ioctl. A
// socket receive can copy a bad-checksum datagram before retrying and
// returning a shorter message, zero or an error. Without descriptor state,
// preserve the bytes beyond the request, but do not promise a suffix
// untouched past the result.
#include <errno.h>
#include <limits.h>
#include <linux/fb.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <unistd.h>

long __VERIFIER_nondet_long(void);
unsigned long __VERIFIER_nondet_ulong(void);
unsigned char __VERIFIER_nondet_uchar(void);
int __VERIFIER_nondet_int(void);
unsigned int __VERIFIER_nondet_uint(void);
void __VERIFIER_assume(int);
void __vereda_input_memory(void *, size_t);
void __vereda_input_unsupported(void);

static void input_bytes(void *buf, size_t n) {
  if (n)
    __vereda_input_memory(buf, n);
}

static ssize_t input(void *buf, size_t n) {
  errno = __VERIFIER_nondet_int();
  ssize_t r = __VERIFIER_nondet_long();
  // The unsigned comparison preserves counts above SSIZE_MAX. A signed
  // cast of n would instead erase successful reads of those counts.
  __VERIFIER_assume(r >= -1 && (r == -1 || (size_t)r <= n));
  // Small requests need only a byte of nondeterminism. Larger requests
  // retain the full unsigned range, including counts above SSIZE_MAX.
  size_t copied = n <= UCHAR_MAX ? __VERIFIER_nondet_uchar()
                                : __VERIFIER_nondet_ulong();
  // Successful input supplies at least r bytes, but checksum-on-copy
  // retries may already have modified a longer prefix of this request.
  __VERIFIER_assume(copied <= n && (r < 0 || copied >= (size_t)r));
  input_bytes(buf, copied);
  return r;
}

ssize_t read(int fd, void *buf, size_t n) { return input(buf, n); }

ssize_t recv(int fd, void *buf, size_t n, int flags) {
  // MSG_TRUNC can return more than n on datagrams and discard stream
  // bytes without writing them. Socket state and these flags are not yet
  // modelled, so do not silently apply the ordinary receive contract.
  if (flags & ~(MSG_PEEK | MSG_DONTWAIT | MSG_WAITALL | MSG_OOB))
    __vereda_input_unsupported();
  return input(buf, n);
}

ssize_t recvfrom(int fd, void *buf, size_t n, int flags,
                 struct sockaddr *address, socklen_t *address_len) {
  if (flags & ~(MSG_PEEK | MSG_DONTWAIT | MSG_WAITALL | MSG_OOB))
    __vereda_input_unsupported();
  ssize_t r = input(buf, n);
  if (address && (r >= 0 || __VERIFIER_nondet_int())) {
    socklen_t capacity = *address_len;
    socklen_t actual = __VERIFIER_nondet_uint();
    size_t copied = capacity < actual ? capacity : actual;
    if (r < 0) {
      // A failure may precede address copying, or follow a partial copy.
      // The payload may already have been copied before this error.
      copied = __VERIFIER_nondet_ulong();
      __VERIFIER_assume(copied <= capacity);
      if (__VERIFIER_nondet_int())
        *address_len = actual;
    } else {
      // The length describes the untruncated address, even if the buffer
      // holds fewer bytes. Linux writes it before copying the address.
      *address_len = actual;
    }
    input_bytes(address, copied);
  }
  return r;
}

// ioctl (Linux), for the calls whose third argument is a pointer: ir sends
// them here, and leaves those passing an integer, or nothing, to the
// bodyless ioctl. What the call accesses through arg comes from the
// request: its _IOC direction and size bits (bits 30 to 31 and 16 to 29),
// or a small table of requests whose arguments hold no pointers. The
// kernel writes the size's bytes of a request that reads (into the
// program), as input does, with a store's checks, and reads those of one
// that only writes, checked by touching the first and the last, as write
// does. For an unknown request, or one of size 0, only the first byte is
// read, to check that arg is not null, freed nor garbage. Only the table's
// requests write no more than that; the others also call the bodyless
// ioctl, which may write all of arg's object and what pointers in it point
// to, as before: a request decoded from its bits may
// hold such pointers (DRM's), or write more than its size (FS_IOC_FIEMAP).
// The result is -1 or not negative.
int __vereda_ioctl(int fd, unsigned long request, void *arg) {
  // The kernel takes the request as an unsigned int.
  unsigned cmd = request, dir = _IOC_DIR(cmd), size = _IOC_SIZE(cmd);
  int known = 1;
  switch (cmd) {
  case TCGETS: // the kernel's struct termios, 36 bytes, not glibc's 60
    dir = _IOC_READ;
    size = 36;
    break;
  case TCSETS:
  case TCSETSW:
  case TCSETSF:
    dir = _IOC_WRITE;
    size = 36;
    break;
  case TIOCGWINSZ:
    dir = _IOC_READ;
    size = sizeof(struct winsize);
    break;
  case TIOCSWINSZ:
    dir = _IOC_WRITE;
    size = sizeof(struct winsize);
    break;
  case FIONREAD:
    dir = _IOC_READ;
    size = sizeof(int);
    break;
  case FIONBIO:
    dir = _IOC_WRITE;
    size = sizeof(int);
    break;
  case FBIOGET_VSCREENINFO:
    dir = _IOC_READ;
    size = sizeof(struct fb_var_screeninfo);
    break;
  case FBIOGET_FSCREENINFO:
    dir = _IOC_READ;
    size = sizeof(struct fb_fix_screeninfo);
    break;
  default:
    known = 0;
  }
  // Before input_bytes, which would leave the pointers in arg nondet.
  int r = known ? __VERIFIER_nondet_int() : ioctl(fd, request, arg);
  if (dir == _IOC_NONE || !size) {
    (void)*(const volatile char *)arg;
  } else if (dir & _IOC_READ) {
    input_bytes(arg, size);
  } else {
    (void)*(const volatile char *)arg;
    (void)((const volatile char *)arg)[size - 1];
  }
  errno = __VERIFIER_nondet_int();
  __VERIFIER_assume(r >= -1);
  return r;
}
