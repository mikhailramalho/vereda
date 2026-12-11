// Models of <stdio.h> streams (C17 7.21) and of the POSIX calls on file
// descriptors. A bodyless call gives the objects it gets pointers to nondet
// contents, so a stream must be an object of its own: a pointer from a
// bodyless fopen could point anywhere, and such a call refuses it. fmemopen
// and open_memstream keep the memory their streams write to in the stream,
// so that the bodyless calls on it write there (see below).
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <sys/mman.h>
#include <sys/uio.h>
#include <unistd.h>
#include <wchar.h>

int __VERIFIER_nondet_int(void);
long __VERIFIER_nondet_long(void);
unsigned long __VERIFIER_nondet_ulong(void);
void __VERIFIER_assume(int);
void *malloc(size_t);
void free(void *);
char __VERIFIER_nondet_char(void);
// Gives the whole object p points into nondet contents (the walker does).
void __vereda_havoc(void *p);
// A stream operation may also write the user buffer its FILE points to.
void __vereda_havoc_stream(FILE *s);
// fflush retains the wider fallback for all streams and external state.
void __vereda_flush_stream(FILE *s);

// The bytes from p to the end of its object; the walker computes it.
size_t __vereda_object_size(const void *p);
// A failed check: pclose of a stream popen did not open.
void __vereda_pclose_not_popen(void);
// The C library keeps a pointer to the stream p (glibc's list of open
// streams), so valid-memtrack counts it tracked until it is closed.
void __vereda_library_held(const void *p);

// The standard streams are declared, not defined, so their contents are
// unknown: zeroed ones would put their bytes in memory as stores that a
// read of a stream pointer has to walk past.
extern FILE __vereda_stdin, __vereda_stdout, __vereda_stderr;
FILE *stdin = &__vereda_stdin, *stdout = &__vereda_stdout, *stderr = &__vereda_stderr;

// The most recent open_memstream stream, its ptr and size arguments and its
// buffer. They are globals, not fields of the FILE, because a bodyless call
// that gets the stream rewrites every field. A later open_memstream
// replaces them (with nulls where it fails), and the earlier stream's
// buffer then never moves.
static FILE *memstream;
static char **memstream_ptr;
static size_t *memstream_size;
static char *memstream_buf;

// A buffer for an open_memstream stream, or null: glibc's always holds the
// terminating NUL, so it has at least a byte.
static char *memstream_alloc(void) {
  size_t n = __VERIFIER_nondet_ulong();
  __VERIFIER_assume(n >= 1);
  return malloc(n);
}

// glibc's _IO_mem_sync on s, the memstream: where the buffer is full, it
// grows, which moves it (unless the allocation fails), then *ptr and *size
// are updated (#409). The new buffer goes into s, the stream fflush got,
// not through memstream: a pointer loaded from a global that was null on
// other paths has no single object, and a store through it makes the
// stream's pointers unknown to the bodyless calls on it, which would then
// write every object the program exposed (#809).
static void memstream_sync(FILE *s) {
  if (__VERIFIER_nondet_int()) {
    char *b = memstream_alloc();
    if (b) {
      free(memstream_buf);
      memstream_buf = b;
      s->_IO_buf_base = b;
    }
  }
  *memstream_ptr = memstream_buf;
  *memstream_size = __VERIFIER_nondet_ulong();
}

// glibc's _IO_mem_finish: *ptr = realloc(buffer, length + 1), which keeps
// the block, moves it (freeing the old one), or fails, where *ptr is null
// and _IO_str_finish frees the old buffer (#409).
static void memstream_finish(void) {
  char *old = memstream_buf;
  char *b = __VERIFIER_nondet_int() ? old : memstream_alloc();
  if (b != old)
    free(old);
  *memstream_ptr = b;
  if (b)
    *memstream_size = __VERIFIER_nondet_ulong();
  memstream = NULL;
  memstream_ptr = NULL;
  memstream_size = NULL;
  memstream_buf = NULL;
}

// Each stream opened is a new object, or null when opening fails.
static FILE *stream(void) {
  FILE *s = __VERIFIER_nondet_int() ? malloc(sizeof(FILE)) : NULL;
  if (s) {
    __vereda_havoc(s);
    __vereda_library_held(s);
  }
  return s;
}
FILE *fopen(const char *path, const char *mode) { return stream(); }
FILE *fdopen(int fd, const char *mode) { return stream(); }
FILE *tmpfile(void) { return stream(); }
// A popen stream is one byte larger than the others, which tells pclose
// apart from them: a stream's contents change at every bodyless call that
// gets it, its size does not.
FILE *popen(const char *command, const char *mode) {
  FILE *s = __VERIFIER_nondet_int() ? malloc(sizeof(FILE) + 1) : NULL;
  if (s) {
    __vereda_havoc(s);
    __vereda_library_held(s);
  }
  return s;
}
FILE *freopen(const char *path, const char *mode, FILE *s) {
  return __VERIFIER_nondet_int() ? s : NULL;
}

// Under _FILE_OFFSET_BITS=64 glibc's <stdio.h> renames the three above to
// their 64 names. It renames fseeko, ftello, fgetpos and fsetpos too, which
// have no model either way.
FILE *fopen64(const char *path, const char *mode) { return stream(); }
FILE *tmpfile64(void) { return stream(); }
FILE *freopen64(const char *path, const char *mode, FILE *s) {
  return __VERIFIER_nondet_int() ? s : NULL;
}

// getdelim and getline (POSIX): a line of len characters and a NUL in
// *lineptr, which is allocated when null (glibc starts with 120 bytes) and
// grows when it holds no more than len bytes. The characters are not
// modelled: the object gets nondet contents before it grows, as glibc fills
// it first. It grows as models/stdlib.c's realloc does, into a new object
// with the old one freed, but without the copy, since the contents are
// nondet either way. A read that finds the end of the stream or an error
// first returns -1. errno may change at any call (POSIX 2.3).
ssize_t getdelim(char **lineptr, size_t *n, int delim, FILE *stream) {
  errno = __VERIFIER_nondet_int();
  if (!*lineptr || !*n) {
    *n = 120;
    if (!(*lineptr = malloc(*n)))
      return -1;
  }
  size_t len = __VERIFIER_nondet_ulong();
  if (!len)
    return -1;
  __vereda_havoc(*lineptr);
  if (len >= *n) {
    size_t m = __VERIFIER_nondet_ulong();
    __VERIFIER_assume(m > len);
    char *p = malloc(m);
    if (!p)
      return -1;
    free(*lineptr);
    *lineptr = p;
    *n = m;
  }
  (*lineptr)[len] = 0;
  return len;
}

ssize_t getline(char **lineptr, size_t *n, FILE *stream) {
  return getdelim(lineptr, n, '\n', stream);
}

// fgets (C17 7.21.7.2): at most n - 1 characters and a NUL in s, or a null
// pointer at the end of the stream or on an error, with s unchanged (after
// an error its contents are indeterminate, unchanged among them). The
// characters are not modelled: s's object gets nondet contents, and the NUL
// is written at a nondet length below n, which checks that s holds n bytes.
// glibc returns a null pointer for n <= 0. errno may change (POSIX 2.3).
char *fgets(char *s, int n, FILE *stream) {
  errno = __VERIFIER_nondet_int();
  if (n <= 0 || __VERIFIER_nondet_int())
    return NULL;
  int len = __VERIFIER_nondet_int();
  __VERIFIER_assume(len >= 0 && len < n);
  __vereda_havoc(s);
  s[len] = 0;
  return s;
}

// readv (POSIX): reads into the buffers of iov in turn. The bytes are not
// modelled: each buffer's object gets nondet contents, and its last byte
// is written when the input may fill it, so that a buffer smaller than its
// length is a write past its end. Linux refuses more than UIO_MAXIOV
// buffers, which also bounds the loop.
ssize_t readv(int fd, const struct iovec *iov, int iovcnt) {
  errno = __VERIFIER_nondet_int();
  if (iovcnt < 0 || iovcnt > UIO_MAXIOV)
    return -1;
  for (int i = 0; i < iovcnt; ++i) {
    __vereda_havoc(iov[i].iov_base);
    if (iov[i].iov_len && __VERIFIER_nondet_int())
      ((char *)iov[i].iov_base)[iov[i].iov_len - 1] = __VERIFIER_nondet_char();
  }
  ssize_t r = __VERIFIER_nondet_long();
  __VERIFIER_assume(r >= -1);
  return r;
}

// open (POSIX): a descriptor, or -1 with errno set. Under
// _FILE_OFFSET_BITS=64 glibc's <fcntl.h> renames open to open64.
static int opened(void) {
  errno = __VERIFIER_nondet_int();
  int r = __VERIFIER_nondet_int();
  __VERIFIER_assume(r >= -1);
  return r;
}
int open(const char *path, int flags, ...) { return opened(); }
int open64(const char *path, int flags, ...) { return opened(); }

// close (POSIX): 0, or -1 with errno set.
int close(int fd) {
  errno = __VERIFIER_nondet_int();
  return __VERIFIER_nondet_int() ? -1 : 0;
}

// write (POSIX) reads the n bytes of buf, checked by reading the first and
// the last: the first is not null nor freed, and the last is in the same
// object, so all n are, without a loop to unroll. It returns the count
// written, at most n, or -1 with errno set.
ssize_t write(int fd, const void *buf, size_t n) {
  if (n) {
    (void)*(const volatile char *)buf;
    (void)((const volatile char *)buf)[n - 1];
  }
  errno = __VERIFIER_nondet_int();
  ssize_t r = __VERIFIER_nondet_long();
  __VERIFIER_assume(r >= -1 && r <= (ssize_t)n);
  return r;
}

// munmap (POSIX): 0, or -1 with errno set. What unmapping does to the
// memory is not modelled.
int munmap(void *addr, size_t len) {
  errno = __VERIFIER_nondet_int();
  return __VERIFIER_nondet_int() ? -1 : 0;
}

// fmemopen (POSIX) makes a stream that writes to the program's buf, which
// gets nondet contents at the open, as for a bodyless call. The stream is
// an object of its own that keeps buf, so that the bodyless calls writing
// to it change buf too, and fclose frees it.
FILE *fmemopen(void *buf, size_t size, const char *mode) {
  if (buf)
    __vereda_havoc(buf);
  FILE *s = stream();
  if (s)
    s->_IO_buf_base = buf;
  return s;
}

// open_memstream (POSIX) writes into a buffer it allocates, which the
// program frees after fclose, and keeps *ptr and *size up to date at each
// flush. The buffer, of a nondet size, is allocated at the open, and *ptr
// gets it there. The stream keeps it and size, so that the bodyless calls
// writing to the stream change its contents and *size. glibc moves it at a
// full fflush and at every fclose (memstream_sync, memstream_finish), so a
// pointer kept from before may point to freed memory.
FILE *open_memstream(char **ptr, size_t *size) {
  // Where the open fails, the record is null, not the earlier stream's: a
  // pointer loaded from it is then this stream's or null, which a store
  // through it resolves, never a choice of two objects (#809).
  memstream = NULL;
  memstream_ptr = NULL;
  memstream_size = NULL;
  memstream_buf = NULL;
  FILE *s = stream();
  if (!s)
    return NULL;
  char *b = memstream_alloc();
  if (!b) {
    free(s);
    return NULL;
  }
  *ptr = b;
  *size = __VERIFIER_nondet_ulong();
  s->_IO_buf_base = b;
  s->_IO_buf_end = (char *)size;
  memstream = s;
  memstream_ptr = ptr;
  memstream_size = size;
  memstream_buf = b;
  return s;
}

// open_wmemstream (POSIX): the same with a buffer of wide characters, which
// *size counts.
FILE *open_wmemstream(wchar_t **ptr, size_t *size) {
  return open_memstream((char **)ptr, size);
}

// tempnam (POSIX): a new object holding a file name of len characters and a
// NUL, as glibc allocates it, or null where no name can be made. The
// characters are not modelled, and errno may change at any call (POSIX 2.3).
char *tempnam(const char *dir, const char *pfx) {
  errno = __VERIFIER_nondet_int();
  size_t len = __VERIFIER_nondet_ulong();
  if (!len || len >= FILENAME_MAX)
    return NULL;
  char *s = malloc(len + 1);
  if (!s)
    return NULL;
  __vereda_havoc(s);
  s[len] = 0;
  return s;
}

// C17 7.21.5.2: fflush returns 0 or EOF. It writes nothing the program sees
// but the buffer of an fmemopen or open_memstream stream, which the shared
// stream havoc writes. The unlocked entry calls this same model.
// fflush(NULL) flushes the memstream too (glibc flushes all streams).
int fflush(FILE *s) {
  if (memstream && (!s || s == memstream))
    memstream_sync(s ? s : memstream);
  // NULL still has the external-state effect: it flushes all open streams.
  __vereda_flush_stream(s);
  return __VERIFIER_nondet_int() ? EOF : 0;
}

int fflush_unlocked(FILE *s) { return fflush(s); }

// C17 7.21.5.1: fclose flushes the stream and closes it whether or not that
// succeeds, so the object of an opened stream is freed and a second fclose
// is a double free. The standard streams are no allocation and stay.
int fclose(FILE *s) {
  fflush(s);
  if (memstream && s == memstream)
    memstream_finish();
  if (s != &__vereda_stdin && s != &__vereda_stdout && s != &__vereda_stderr)
    free(s);
  return __VERIFIER_nondet_int() ? EOF : 0;
}

// POSIX pclose closes a popen stream and returns its command's exit status,
// or -1. A popen stream is an allocation as fopen's is, so fclose frees it
// too (POSIX leaves that unspecified), and closing it twice, by either, is a
// double free. pclose of any other stream is undefined, and reported.
int pclose(FILE *s) {
  if (__vereda_object_size(s) != sizeof(FILE) + 1)
    __vereda_pclose_not_popen();
  free(s);
  return __VERIFIER_nondet_int();
}

// C17 7.21.7.9: puts writes a string and a newline to stdout, returning a
// nonnegative value or EOF.  A volatile read of the first byte is enough to
// check that s is not null and not freed; reading further costs an unwinding
// bound in every program that calls puts.
int puts(const char *s) {
  (void)*(const volatile char *)s;
  int r = __VERIFIER_nondet_int();
  __VERIFIER_assume(r >= 0 || r == EOF);
  return r;
}

// C17 7.21.7.4: fputs writes a string to a stream, returning a nonnegative
// value or EOF.  It reads the first byte of s the same way puts does, and
// may write the buffer the stream reaches.
static void read_stream(FILE *s);
int fputs(const char *s, FILE *stream) {
  (void)*(const volatile char *)s;
  read_stream(stream);
  __vereda_havoc_stream(stream);
  int r = __VERIFIER_nondet_int();
  __VERIFIER_assume(r >= 0 || r == EOF);
  return r;
}

int fputs_unlocked(const char *s, FILE *stream) { return fputs(s, stream); }

// These queries read a FILE but do not rewrite it or any of the program's
// buffers. FILE contents and descriptor/offset state remain abstract: the
// result ranges include every valid stream state, not just a newly opened
// file. The reads retain null, expired and short-object checks.
static void read_stream(FILE *s) {
  (void)((const volatile FILE *)s)->_flags;
  (void)((const volatile unsigned char *)s)[sizeof(FILE) - 1];
}

int ferror(FILE *s) {
  read_stream(s);
  int r = __VERIFIER_nondet_int();
  __VERIFIER_assume(r >= 0);
  return r;
}

int ferror_unlocked(FILE *s) { return ferror(s); }

int fileno(FILE *s) {
  read_stream(s);
  errno = __VERIFIER_nondet_int();
  int r = __VERIFIER_nondet_int();
  __VERIFIER_assume(r >= -1);
  return r;
}

int __freading(FILE *s) {
  read_stream(s);
  return __VERIFIER_nondet_int() != 0;
}

size_t __fpending(FILE *s) {
  read_stream(s);
  return __VERIFIER_nondet_ulong();
}

// Seeks leave descriptor offsets abstract. In particular, do not assume a
// successful lseek offset is nonnegative for every kind of device.
off_t lseek(int fd, off_t offset, int whence) {
  (void)offset;
  (void)whence;
  if (fd < 0) {
    errno = EBADF;
    return -1;
  }
  errno = __VERIFIER_nondet_int();
  return __VERIFIER_nondet_long();
}

long long __VERIFIER_nondet_longlong(void);
__off64_t lseek64(int fd, __off64_t offset, int whence) {
  (void)offset;
  (void)whence;
  if (fd < 0) {
    errno = EBADF;
    return -1;
  }
  errno = __VERIFIER_nondet_int();
  return __VERIFIER_nondet_longlong();
}

// A FILE seek may flush its output buffer. Preserve reachable buffer
// writes with the narrow stream hook rather than the fflush fallback.
int fseeko(FILE *s, off_t offset, int whence) {
  (void)offset;
  (void)whence;
  read_stream(s);
  __vereda_havoc_stream(s);
  errno = __VERIFIER_nondet_int();
  return __VERIFIER_nondet_int() ? -1 : 0;
}

int fseeko64(FILE *s, __off64_t offset, int whence) {
  (void)offset;
  (void)whence;
  read_stream(s);
  __vereda_havoc_stream(s);
  errno = __VERIFIER_nondet_int();
  return __VERIFIER_nondet_int() ? -1 : 0;
}

// C17 7.21.10.4: perror writes s, when not null, and errno's message to
// stderr. It reads the first byte of s the way puts does.
void perror(const char *s) {
  if (s)
    (void)*(const volatile char *)s;
}
