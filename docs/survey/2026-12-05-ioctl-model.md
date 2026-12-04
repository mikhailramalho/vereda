# A checked ioctl model

Issue #720. On main ioctl had no model: an unknown external, it could write
all of each object it got a pointer to and nothing was checked, so an
ioctl through a null or freed pointer verified. ESBMC has no ioctl model
either: its bodyless ioctl returns any int and writes nothing, so it checks
nothing and keeps every byte (it reports SUCCESSFUL on all the FAILED
tests below, and fails `ioctl_prefix.c` and `ioctl_unknown.c` only on a
result below -1).

## What changed

`models/input.c` gains `__vereda_ioctl(int, unsigned long, void *)`. The
request, cut to the kernel's 32-bit cmd, gives a direction and a size: its
`_IOC` bits (30 to 31, 16 to 29) or a table of requests whose arguments
hold no pointers: TCGETS (the kernel's 36-byte struct termios, not glibc's
60), TCSETS, TCSETSW, TCSETSF, TIOCGWINSZ, TIOCSWINSZ (busybox's stty and
ls call them, though their sv-benchmarks tasks define their own ioctl),
FIONREAD, FIONBIO, and FBIOGET_VSCREENINFO and FBIOGET_FSCREENINFO (the
framebuffer calls of `esbmc-unix2/27_exStbFb`, #625). The goblint
coreutils tasks use `_IOC`-encoded requests (FICLONE, MTIOCGET,
FS_IOC_FIEMAP).

A request the kernel writes into the program goes through
`__vereda_input_memory`, as read does: the store checks (null, garbage,
freed, bounds over the whole size, read-only) and nondet bytes over the
size. A request that only reads touches its first and last byte, as the
write model does. An unknown request, or one whose size is 0, reads the
first byte, which checks null, freed and garbage. For the table's
requests that is all: only the bytes they write become nondet. Every
other request, those decoded from their `_IOC` bits included, also calls
the bodyless ioctl, which keeps main's havoc of the object and of what
pointers stored in it point to (#114): a decoded request may pass a struct
holding a pointer the kernel writes through (DRM's `_IOWR` requests,
SG_IO), or write more than its size bits say (FS_IOC_FIEMAP writes its
extents after struct fiemap, and some drivers understate the direction).
That call comes before `__vereda_input_memory`, whose nondet bytes would
otherwise leave the struct's pointers pointing nowhere the program set.
The result is -1 or not negative, errno nondet.

## Why ir redirects the calls

ioctl is variadic, and a variadic model cannot see the type of its third
argument nor whether there is one. FICLONE passes a descriptor as an int
and `_IO` requests pass nothing (`esbmc-nonz3/29_exStbHwAcc`); reading
either as a pointer would give false invalid-pointer or bounds failures,
and on i386 a va_arg past the last argument reads outside the argument
area. So `redirectIoctl` in `src/ir/load.cpp`, just before linkModels,
sends only calls with exactly (i32, intptr, ptr) arguments to
`__vereda_ioctl`, and leaves the others on the bodyless ioctl, unchanged
from main. A program defining its own ioctl (busybox's tasks do) keeps it.

## Rejected

A non-variadic model named ioctl: lowerCalls converts an int third argument
to a pointer, and a single two-argument call makes `compatible` refuse the
model for the whole program. Checking the unknown request through
`__vereda_check_deref` directly, to avoid the one-byte bounds check:
it ties the model to ir's internal check protocol; a pointer one past the
end of an object, or into a zero-sized one, passed with an unknown request
is rare enough. Havocking the object for an unknown request with
`__vereda_havoc`: it adds a read-only check, a false failure where the
request only reads a constant.

## Open

Decoded requests are checked but not made precise: a decoded `_IOW` keeps
the havoc although the kernel only reads. A table entry makes one precise
once its argument is known to hold no pointers.

An unknown request through a null pointer fails, as #720 asks, though a
request that ignores its argument (TIOCNOTTY, TIOCEXCL) accepts null.
On Linux a bad pointer gives EFAULT, not a crash: these failures are
ESBMC-style memory-safety findings, which ASan reports only with
`handle_ioctl=1` on a device that accepts the request (a pty here: the
TIOCGWINSZ bounds, freed FIONREAD and `_IOW` bounds tests).

## Validation

On origin/main 51ac7722 and this branch, both Release builds with LLVM
23.1.6, on ten shared cores with a 4 GB address-space cap and 300 s each:
`ctest -L vereda` passes all 1674 tests (one skipped, as on main), and the
imported tests that mention ioctl (esbmc/31_cdaudio,
esbmc-nonz3/29_exStbHwAcc, esbmc-unix2/27_exStbFb pass; 11_scull is KNOWNBUG,
35_avinux and incremental-28 FUTURE) are unchanged. On main (0b4f9501, without the model) the eight new tests
that expect a check to fail verify, and ioctl_prefix, ioctl_prefix_m32,
ioctl_write_request and ioctl_unknown fail, on the whole object's havoc
or a result below -1. ioctl_decoded_pointer_false verified on the first
version of this model (32c7ef37), which wrote only the bytes of decoded
requests; the task comparison below was run on that version, whose
decoded requests havocked less than they do now.

Of the sv-benchmarks tasks, 22 LDV files contain `ioctl(`, all for a
driver's ioctl handlers; none declares libc's ioctl, so the redirect does
nothing there. synclink_gt (ldv-linux-3.0), vmw_vmci and synclinkmp
(ldv-linux-4.2-rc1), esas2r (ldv-linux-4.0-rc1-mav) and opl3
(ldv-commit-tester) give the same answer on both: out of memory, UNKNOWN on
inline asm, out of memory, timeout and FAILED. The goblint coreutils tasks
that call libc's ioctl (cp and dd for all three properties, dd_fail, mv
for valid-memsafety) also give the same answers: cp times out but for
no-overflow (TRUE), dd runs out of memory but for no-overflow (TRUE),
dd_fail is FALSE, mv runs out of memory.
