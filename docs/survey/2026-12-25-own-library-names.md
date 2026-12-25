# A program's own function with a library name

A program that defines `int abs(int x) { c = c + 1; return c; }` and loops
`while (c < 3) abs(1);` got FALSE_TERMINATION. Two steps took the call for the
library's before the walk began. Clang folds a call to a name it knows and
marks the definition itself free of side effects; LLVM's passes then fold what
is left by name (`atoi`). The walker already runs the program's body, except
for `setjmp` and `longjmp`, which the lowering of jumps took by name.

C reserves these names (C17 7.1.3), so the behaviour is undefined, and
compilers do not agree on it. With each function returning a value the
library's would not, and counting its calls:

| Function | clang -O0 | gcc -O0 | either with -fno-builtin |
| --- | --- | --- | --- |
| malloc, calloc, free, atoi, printf, rand, strdup | own body | own body | own body |
| isdigit, floor, ffs, strcpy, realloc | own body | library's | own body |
| memset, memcpy (constant size) | library's | own body | own body |
| abs, labs, fabs, strcmp, strchr, memcmp, strlen of a literal | library's | library's | own body |

So compiled by either compiler without `-fno-builtin`, the loop above does not
end. The change follows the source, the reading of `-fno-builtin`, which is
also the only one under which all names act alike.

After compiling, the front end lists the functions the modules define, asks
clang which of them are builtins (`__has_builtin`), and if there are any
compiles again with `-fno-builtin-<name>` for each, in every unit. The loader
gives every function LLVM's attribute of the same meaning for each library
name the module defines, which covers names only LLVM knows and IR inputs. A
name given to a static function is left alone by clang and gets the attribute
too. The cost for a program without such names is one `llvm-nm` run on bitcode
and one preprocessor run, about 30 ms together.

## Measurements

A sweep defined each of 938 names that Vereda's sources and models mention
as a function of zero to four arguments that counts its calls and returns 7.
All run their own body, in a safe and a false program each. With null arguments under valid-memsafety, nine crashed the
loader, which read arguments the library function has and the program's lacks
(`memchr` with one); it now looks at declared functions only.

A sample of 24 sv-benchmarks tasks that define a builtin's name (strlcpy,
strdup, strlen, memcpy, strchr, strtol and others) gave the same verdict
before and after, with no wrong one: 15 decided, one UNKNOWN and eight timeouts
at 60 s.

Five imported ESBMC tests of programs that define fma, fabs, remainder or
nearbyint now give the answer they expect and run as CORE.

The search for a repeated state still declines a function with a library name,
so a loop that never ends because of one can be UNKNOWN.

Follow-up issues: none
