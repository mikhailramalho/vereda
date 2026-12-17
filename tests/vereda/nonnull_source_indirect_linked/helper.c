typedef void (*callback)(void *);
static void use(void *p __attribute__((nonnull))) {}
callback target(void) { return use; }
