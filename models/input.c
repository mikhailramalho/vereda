// Models of byte input through unknown file descriptors. A socket receive
// can copy a bad-checksum datagram before retrying and returning a shorter
// message, zero or an error. Without descriptor state, preserve the bytes
// beyond the request, but do not promise a suffix untouched past the result.
#include <errno.h>
#include <limits.h>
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
