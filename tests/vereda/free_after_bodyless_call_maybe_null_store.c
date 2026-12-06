// RUN: -m32 --property-file %S/properties/valid-memsafety.prp --unwind 9 --no-unwinding-assertions
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: FAILED.*invalid pointer freed
// Reduced from SV-COMP memsafety-cve/stb (#962). comment_list is
// ite(length > 0, array, null), and the path knows length > 0 only through
// its facts. A store into comment_list[i] must not also land in object 0:
// havocCall's reach would take that for outside memory holding pointers, and
// each bodyless printf would then clobber comment_list, so the frees read a
// garbage pointer. At this bound the program has no violation; its real
// out-of-bounds write needs a longer stream (and LP64 reaches it sooner).
#include <stdlib.h>
#include <stdio.h>
#include <stdint.h>
extern int __VERIFIER_nondet_int(void);
extern unsigned char __VERIFIER_nondet_uchar(void);
void *safe_calloc(size_t num, size_t size) { void *p = calloc(num, size); if (p == 0) abort(); return p; }
void *safe_malloc(size_t size) { void *p = malloc(size); if (p == 0) abort(); return p; }
int getNumberInRange(int lo, int hi) { int v = __VERIFIER_nondet_int(); while (v < lo || v > hi) v = __VERIFIER_nondet_int(); return v; }
unsigned char *getRandomByteStream(int size) {
  unsigned char *r = (unsigned char *)safe_calloc(size, 1);
  for (int i = 0; i < size; i++) r[i] = __VERIFIER_nondet_uchar();
  return r;
}
typedef struct { unsigned char *stream; unsigned int stream_size; unsigned int pos; } vorb;
int get32_packet(vorb *f) {
  if (f->pos + 3 >= f->stream_size) return -1;
  uint32_t x;
  x = f->stream[f->pos++];
  x += f->stream[f->pos++] << 8;
  x += f->stream[f->pos++] << 16;
  x += (uint32_t)f->stream[f->pos++] << 24;
  return x;
}
void *setup_malloc(int sz) { sz = (sz + 7) & ~7; return sz ? safe_malloc(sz) : 0; }
void start_decoder(vorb *f) {
  int i = 0;
  char **comment_list = {0};
  int comment_list_length = get32_packet(f);
  if (comment_list_length == -1) return;
  if (comment_list_length > 0) {
    comment_list = (char **)setup_malloc(sizeof(char *) * comment_list_length);
    if (comment_list == 0) { return; }
  }
  for (i = 0; i < comment_list_length; ++i) {
    int len = get32_packet(f);
    if (len > 0xffff || f->pos + len - 1 >= f->stream_size) { goto cleanup; }
    comment_list[i] = (char *)setup_malloc(sizeof(char) * (len + 1));
    if (comment_list[i] == 0) { goto cleanup; }
    for (int j = 0; j < len; ++j) comment_list[i][j] = f->stream[f->pos++];
    comment_list[i][len] = (char)'\0';
  }
  for (int i = 0; i < comment_list_length; ++i) printf("Comment number [%d]\n", i);
cleanup:
  if (comment_list) {
    for (int i2 = 0; i2 < i; i2++) free(comment_list[i2]);
    free(comment_list);
  }
}
int main() {
  vorb f = {0};
  f.stream_size = getNumberInRange(5, 500);
  f.stream = getRandomByteStream(f.stream_size);
  f.pos = 0;
  start_decoder(&f);
  free(f.stream);
}
