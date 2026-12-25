// Stage ir: loads bitcode or textual IR and prepares it for the walker.
#pragma once
#include <llvm/IR/Module.h>
#include <llvm/Support/Error.h>
#include <functional>
#include <memory>
#include <set>
#include <string>

namespace vereda::ir {

struct WitnessBits;

// Each checked search starts from fresh IR. The ordinary search keeps
// heap objects and calls, so a specialized search cannot hide a cycle.
enum class LassoSearch { Ordinary, Heap, Dispatch };

// Cap the scalar state and select chain added per runtime-sized array.
inline constexpr unsigned recurrentArrayLimit = 8;

// Select thread lowering and the matching walk, including main's key cleanup.
bool needsThreadModel(const llvm::Module &module);

// Promote the marked copy's locals and fold short-circuit diamonds.
llvm::Expected<std::unique_ptr<llvm::Module>> loadMarkers(llvm::StringRef path,
                                                         llvm::LLVMContext &ctx);

// Rejects mustprogress, strips the flags, attributes and metadata that let
// LLVM assume no undefined behaviour, and runs the short pass list from the
// plan (section 4.1): mem2reg, SROA, InstCombine, loop-simplify, LCSSA.
// Indirect calls become tests of the pointer and direct calls, and direct
// calls to a function of another type convert their arguments.
// setjmp and longjmp become control flow. Then links in the library models
// (models-<pointer bits>.bc in models, a directory; none when empty or
// missing) for the functions the module still calls without defining.
// With divByZeroCheck, preserves integer divisor checks before optimisation.
// With countZeroCheck, checks poison-on-zero count intrinsics before optimisation.
// With floatCastOverflowCheck, checks out-of-range fptosi/fptoui before optimisation.
// With alignmentCheck, preserves typed memory alignment checks before InstCombine.
// With uninitCheck, keeps uninitialised locals in memory for read checking.
// With derefCheck, preserves a not-null check of each access's pointer
// before optimisation, and checks arguments declared nonnull (including
// Clang's recoverable nonnull-attribute checks).
// With errorLabel, reaching a C label of that name fails a check.
// The clang sanitizer traps of the kinds in uncheckedSanitizers (as
// -fsanitize= names them) are left out.
// With pointerRelationCheck, keeps a check that the pointers of each relational
// comparison in C point into one object, before optimisation.
// With multiProperty, keeps continuations after failed sanitizer checks.
// With recurrentStates, audits the entry for register-cycle proofs, records
// closed object targets for termination, and marks whether checked arithmetic
// alone would make the graph admissible; the walker keeps its original lowering.
// With witnessLocals, retains integer source locals at loop entries through
// optimisation for witness candidate binding, without adding checks or assumptions.
// With endOverflows, replaces scalar no-wrap add/sub/mul with checked arithmetic
// and abort edges before any pass, for FALSE-only termination proofs.
// A private lasso search may also promote heap cells or exclude blocks
// containing calls outside the entry block. The original graph is unchanged.
// With memtrack, a global pointer stays a global, which valid-memtrack counts
// as keeping its object tracked at the end, where a local would not.
// beforeCombine observes promoted IR before the first InstCombine. The
// callback must not keep scalar Value pointers across the remaining passes.
llvm::Expected<std::unique_ptr<llvm::Module>> load(llvm::StringRef path, llvm::LLVMContext &ctx,
                                                   llvm::StringRef models = "",
                                                   llvm::StringRef entry = "",
                                                   bool divByZeroCheck = true,
                                                   bool countZeroCheck = false,
                                                   bool floatCastOverflowCheck = false,
                                                   bool alignmentCheck = false,
                                                   bool uninitCheck = false,
                                                   bool derefCheck = false,
                                                   llvm::StringRef errorLabel = "",
                                                   const std::set<std::string>
                                                       &uncheckedSanitizers = {},
                                                   bool memtrack = false,
                                                   bool pointerRelationCheck = false,
                                                   bool multiProperty = false,
                                                   bool recurrentStates = false,
                                                   bool endOverflows = false,
                                                   WitnessBits *bits = nullptr,
                                                   bool witnessLocals = false,
                                                   std::function<void(llvm::Module &)> beforeCombine = {},
                                                   LassoSearch search = LassoSearch::Ordinary,
                                                   bool *inputHasOverflowChecks = nullptr);

// Checks visible to the no-overflow property. The optional load output
// records this result on the parsed module before any transformation.
bool hasOverflowChecks(const llvm::Module &m);

// End sequential entry paths that have only check-free loops left.
// Requires a single no-overflow property and no concurrent observers.
void pruneOverflowSuffix(llvm::Function &entry);

// Give multiply entered outer loops separate headers per call path before
// building either the base case or the inductive steps. Acyclic direct calls
// outside loops only; unsupported shapes retain the walker's refusal.
// Under unreach-call, share identical register-only integer calls in a block.
llvm::Error separateInductionCalls(llvm::Function &entry, bool unreachCall);

// This appending list retains definitions for the compiler. Neither a
// linker retention list nor a list with users is private metadata.
inline bool compilerRetentionList(const llvm::GlobalVariable &g) {
  return g.getName() == "llvm.compiler.used" && g.hasAppendingLinkage() &&
         g.getSection() == "llvm.metadata" && g.use_empty();
}

// Whether the loader runs code g names, outside the entry's calls: a
// constructor or destructor list, a global placed in one of their sections,
// or an ifunc, whose resolver runs.
bool runsAtLoad(const llvm::GlobalValue &g);

} // namespace vereda::ir
