cmake_minimum_required(VERSION 3.24)

option(DOWNLOAD_DEPENDENCIES
       "Use installed LLVM 23 and a rustc on LLVM 23, else download them; download camada and mimalloc"
       OFF)
# Before project(): it chooses the compiler and linker (LLVM's own clang and
# lld).
include(cmake/Dependencies.cmake)

project(vereda VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE RelWithDebInfo CACHE STRING "Build type" FORCE)
endif()

find_package(LLVM CONFIG REQUIRED)
# A build directory configured for an older LLVM keeps it in its cache, and
# its compiler with it: such a directory has to be configured afresh.
if(NOT LLVM_VERSION_MAJOR EQUAL 23)
  message(FATAL_ERROR "LLVM ${LLVM_PACKAGE_VERSION} found at ${LLVM_DIR}; Vereda needs LLVM 23. "
                      "Set LLVM_DIR to an LLVM 23, or configure a new build directory.")
endif()
message(STATUS "Using LLVM ${LLVM_PACKAGE_VERSION} from ${LLVM_DIR}")
file(WRITE "${CMAKE_BINARY_DIR}/clang-path.txt" "${LLVM_TOOLS_BINARY_DIR}/clang\n")
find_package(camada CONFIG REQUIRED)
message(STATUS "Using camada from ${camada_DIR}")
include(cmake/Rust.cmake)

llvm_map_components_to_libnames(llvm_libs core irreader support passes linker)

# One static library for every stage; the driver and the unit tests link it.
add_library(libvereda STATIC
  src/analysis/differences.cpp
  src/analysis/source_invariant.cpp
  src/analysis/andersen.cpp
  src/analysis/pointer_bytes.cpp
  src/analysis/global_pointer_slots.cpp
  src/analysis/candidates.cpp
  src/analysis/intervals.cpp
  src/analysis/numerical.cpp
  src/analysis/affine.cpp
  src/analysis/octagons.cpp
  src/analysis/loops.cpp
  src/analysis/path_equalities.cpp
  src/analysis/recurrences.cpp
  src/analysis/reachability.cpp
  src/analysis/state_closure.cpp
  src/analysis/index_range.cpp
  src/analysis/race.cpp
  src/analysis/thread_modular.cpp
  src/analysis/thread_invariant.cpp
  src/analysis/termination.cpp
  src/analysis/cycle_inputs.cpp
  src/analysis/writes.cpp
  src/ir/load.cpp
  src/ir/loop_split.cpp
  src/ir/low_bits.cpp
  src/ir/recurrent.cpp
  src/ir/source.cpp
  src/ir/threads.cpp
  src/encode/pdr.cpp
  src/encode/encoder.cpp
  src/encode/backward.cpp
  src/encode/terms.cpp
  src/concurrency/sc.cpp
  src/memory/memory.cpp
  src/memory/table.cpp
  src/walker/ranking.cpp
  src/walker/synthesis.cpp
  src/walker/walker.cpp
  src/solver/float_boxes.cpp
  src/solver/solver.cpp
  src/witness/counterexample.cpp
  src/witness/witness.cpp)
set_target_properties(libvereda PROPERTIES OUTPUT_NAME vereda)
target_include_directories(libvereda PUBLIC src)
target_include_directories(libvereda SYSTEM PUBLIC ${LLVM_INCLUDE_DIRS})
separate_arguments(llvm_definitions NATIVE_COMMAND "${LLVM_DEFINITIONS}")
target_compile_definitions(libvereda PUBLIC ${llvm_definitions}
  VEREDA_VERSION="${PROJECT_VERSION}" VEREDA_CAMADA_VERSION="${camada_VERSION}")
if(NOT LLVM_ENABLE_RTTI)
  target_compile_options(libvereda PUBLIC -fno-rtti)
endif()
# libstdc++'s std::find_if asks for #pragma GCC unroll, which clang cannot
# always honour; its pass-failed note is about the library, not Vereda.
target_compile_options(libvereda PUBLIC $<$<CXX_COMPILER_ID:Clang>:-Wno-pass-failed>)
target_link_libraries(libvereda PUBLIC ${llvm_libs} camada::camada)

# Reuse CaDiCaL only where the selected camada package supplies its public
# C API. No separate SAT solver installation is required.
include(CheckCXXSourceCompiles)
include(CMakePushCheckState)
get_target_property(camada_links camada::camada INTERFACE_LINK_LIBRARIES)
foreach(lib IN LISTS camada_links)
  if(lib MATCHES "/libcadical[.]a$" AND EXISTS "${lib}")
    cmake_push_check_state(RESET)
    set(CMAKE_REQUIRED_INCLUDES "${CMAKE_CURRENT_SOURCE_DIR}/src")
    set(CMAKE_REQUIRED_LIBRARIES "${lib}")
    unset(VEREDA_CADICAL_API CACHE)
    check_cxx_source_compiles([[
      #include "encode/cadical.h"
      int main() {
        auto *s = ccadical_init();
        ccadical_add(s, 0);
        ccadical_assume(s, 1);
        ccadical_constrain(s, 0);
        ccadical_set_terminate(s, nullptr, nullptr);
        int result = ccadical_solve(s) + ccadical_val(s, 1);
        ccadical_release(s);
        return result;
      }
    ]] VEREDA_CADICAL_API)
    cmake_pop_check_state()
    if(VEREDA_CADICAL_API)
      set(VEREDA_PDR ON)
      set_source_files_properties(src/encode/pdr.cpp PROPERTIES COMPILE_DEFINITIONS VEREDA_CADICAL)
      target_link_libraries(libvereda PRIVATE "${lib}")
    endif()
    break()
  endif()
endforeach()

add_executable(vereda-bin src/driver/main.cpp)
target_link_libraries(vereda-bin PRIVATE libvereda)
# Recheck HEAD on each build, rewriting the header only when it changes.
add_custom_target(vereda-version
  COMMAND "${CMAKE_COMMAND}" "-DSOURCE_DIR=${CMAKE_SOURCE_DIR}"
          "-DOUTPUT=${CMAKE_BINARY_DIR}/generated/vereda-version.h"
          -P "${CMAKE_SOURCE_DIR}/cmake/Version.cmake"
  BYPRODUCTS "${CMAKE_BINARY_DIR}/generated/vereda-version.h"
  VERBATIM)
add_dependencies(vereda-bin vereda-version)
target_include_directories(vereda-bin PRIVATE "${CMAKE_BINARY_DIR}/generated")
# ld.bfd's default script gathers the static constructors (.text.startup)
# in one place; lld leaves each with its object, so the 1,789 of Z3, cvc5
# and LLVM run from 921 separate 64 KiB windows of .text, and the kernel
# maps each window whole: 79 MB resident on --version instead of 34 MB
# (docs/survey/2026-11-24-lld-startup-memory.md). With
# -z keep-text-section-prefix lld gathers them too. CMake before 3.29 does
# not say which linker it uses, and the link stays as it was.
if(CMAKE_CXX_COMPILER_LINKER_ID STREQUAL "LLD")
  target_link_options(vereda-bin PRIVATE LINKER:-z,keep-text-section-prefix)
endif()

# mimalloc in place of glibc's malloc and operator new, for all of the
# binary (LLVM, the solvers): it cuts the walk and solve times by up to a
# third (docs/survey/2026-11-23-mimalloc.md). Linked as ESBMC links it: its
# object file, since with MI_USE_CXX the archive fails to link, and
# MI_USE_CXX so that operator new throws std::bad_alloc instead of aborting.
# The tests cap address space (RLIMIT_AS), and mimalloc keeps the address
# space of what it frees, so two defaults change, both built in because
# LLVM's static constructors allocate before main() could set them. Arenas
# start at 64 MiB instead of 1 GiB, as in ESBMC. Objects over 32 MiB get
# their own mapping, unmapped when freed, as glibc does, instead of an arena
# of their own that outlives them: on esbmc-cstd/scanf-false-3, CaDiCaL
# growing a vector to 512 MiB ran out of address space at 2.4 GB resident.
# The driver registers mimalloc's error hook, so that an allocation that
# fails outside operator new (Bitwuzla's calloc) ends the run as out of
# memory too. Without a MIMALLOC_SOURCE_DIR (DOWNLOAD_DEPENDENCIES sets one),
# glibc's malloc stays.
if(MIMALLOC_SOURCE_DIR)
  set(MI_BUILD_SHARED OFF CACHE BOOL "" FORCE)
  set(MI_BUILD_STATIC OFF CACHE BOOL "" FORCE)
  set(MI_BUILD_TESTS OFF CACHE BOOL "" FORCE)
  set(MI_USE_CXX ON CACHE STRING "" FORCE)
  add_subdirectory("${MIMALLOC_SOURCE_DIR}" mimalloc EXCLUDE_FROM_ALL)
  target_compile_definitions(mimalloc-obj PRIVATE # KiB
    MI_DEFAULT_ARENA_RESERVE=65536 MI_DEFAULT_ARENA_MAX_OBJECT_SIZE=32768)
  # Its malloc_usable_size alias differs from glibc's by a const and noexcept.
  target_compile_options(mimalloc-obj PRIVATE $<$<CXX_COMPILER_ID:Clang>:-Wno-attribute-alias>)
  target_sources(vereda-bin PRIVATE $<TARGET_OBJECTS:mimalloc-obj>)
  target_include_directories(vereda-bin PRIVATE "${MIMALLOC_SOURCE_DIR}/include")
  target_compile_definitions(vereda-bin PRIVATE VEREDA_MIMALLOC)
endif()

# The C library models (models/*.c) as one bitcode file per pointer width,
# next to the binary, already through the pass list ir runs; ir links in
# the functions a program still calls after its own passes. -fno-builtin
# keeps InstCombine from rewriting calls inside the models; -fno-math-errno
# makes __builtin_sqrt, __builtin_fmod and the like the intrinsic or frem
# the encoder computes, not a call to a library left without a body. No -g: without
# debug records a model's assignments stay out of counterexamples, as
# ESBMC's __ESBMC_HIDE label keeps its library's out (tests/vereda/
# lib_hidden.c). -ffp-contract=off, as in vereda, keeps each a * b + c
# two rounded operations, as fdlibm's error analysis assumes, not one fused
# llvm.fmuladd. models/prelude.h, included first, keeps the models from
# taking over the attributes glibc's prototypes give the real functions.
file(GLOB model_sources CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/models/*.c")
# tests/model_dead_reads.py compiles the models with these too.
set(model_cflags -O0 -Xclang -disable-O0-optnone -emit-llvm -c -fno-builtin -fno-math-errno
    -fno-finite-loops -ffp-contract=off)
set(model_early_passes "mem2reg,sroa")
file(MAKE_DIRECTORY "${CMAKE_BINARY_DIR}/models")
foreach(bits 32 64)
  set(model_bcs)
  foreach(src IN LISTS model_sources)
    get_filename_component(name "${src}" NAME_WE)
    set(bc "${CMAKE_BINARY_DIR}/models/${name}-${bits}.bc")
    add_custom_command(OUTPUT "${bc}"
      COMMAND "${LLVM_TOOLS_BINARY_DIR}/clang" ${model_cflags} -m${bits}
              -include "${CMAKE_SOURCE_DIR}/models/prelude.h" "${src}" -o "${bc}.raw"
      COMMAND "${LLVM_TOOLS_BINARY_DIR}/opt" "${bc}.raw" -o "${bc}"
              "-passes=function(${model_early_passes},instcombine<no-verify-fixpoint>,scalarizer<load-store;variable-insert-extract>,loop-simplify,lcssa)"
      DEPENDS "${src}" "${CMAKE_SOURCE_DIR}/models/prelude.h" VERBATIM)
    list(APPEND model_bcs "${bc}")
  endforeach()
  add_custom_command(OUTPUT "${CMAKE_BINARY_DIR}/models-${bits}.bc"
    COMMAND "${LLVM_TOOLS_BINARY_DIR}/llvm-link" ${model_bcs} -o "${CMAKE_BINARY_DIR}/models-${bits}.bc"
    DEPENDS ${model_bcs} VERBATIM)
  list(APPEND model_libs "${CMAKE_BINARY_DIR}/models-${bits}.bc")
endforeach()
add_custom_target(models ALL DEPENDS ${model_libs})

enable_testing()
add_subdirectory(tests)


install(TARGETS vereda-bin RUNTIME DESTINATION bin)
install(PROGRAMS vereda vereda-wrapper.py DESTINATION bin)
install(FILES "${CMAKE_BINARY_DIR}/models-32.bc" "${CMAKE_BINARY_DIR}/models-64.bc"
              "${CMAKE_BINARY_DIR}/rustc-path.txt" "${CMAKE_BINARY_DIR}/clang-path.txt"
        DESTINATION bin)
