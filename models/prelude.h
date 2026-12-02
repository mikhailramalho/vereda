// Stage models: included before every C library model (CMakeLists.txt, with
// -include). The models include glibc's headers for its types and for the
// names it redirects calls to, but must not take over the attributes those
// prototypes give the real functions: on a model's definition, nonnull
// tells LLVM an argument is never null, so the dereference check makes no
// null claim on it (#698), and pure, const or malloc tell it a call has no
// side effects, so an unused call, with the model's checks, may be deleted.
// glibc's <sys/cdefs.h> defines them all, most without an #ifndef, so each is
// undone after it; its include guard keeps later headers from redefining
// them.
#include <sys/cdefs.h>

#undef __nonnull
#define __nonnull(params)
#undef __attribute_nonnull__
#define __attribute_nonnull__(params)
#undef __returns_nonnull
#define __returns_nonnull
#undef __attribute_pure__
#define __attribute_pure__
#undef __attribute_const__
#define __attribute_const__
#undef __attribute_malloc__
#define __attribute_malloc__
#undef __attribute_alloc_size__
#define __attribute_alloc_size__(params)
#undef __attribute_alloc_align__
#define __attribute_alloc_align__(param)
#undef __attr_access
#define __attr_access(x)
#undef __attr_access_none
#define __attr_access_none(argno)
#undef __attr_dealloc
#define __attr_dealloc(dealloc, argno)
#undef __attr_dealloc_free
#define __attr_dealloc_free
