# Normal shutdown after library diagnostics (#1607)

With a program definition of `warnx`, the loader left `errx` intact. On the
64-bit direct call in `err_program_shutdown_false.c`, this produced zero
checks and a successful verdict. The destructor should reach the error
after the registered handler sets the flag.

Both rounds of lowering now give the library diagnostic a fresh declaration.
LLVM can rename that declaration on collision. A function attribute records
which diagnostic supplies its format and string semantics. The loader strips
that attribute from input before lowering. The ordinary exit path then runs
handlers and destructors, including for calls resolved through pointers.

Follow-up issues: none
