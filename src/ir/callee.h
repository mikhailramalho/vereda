// Stage ir: identifies direct callees independently of the call's function type.
#pragma once
#include <llvm/ADT/StringExtras.h>
#include <llvm/IR/Function.h>
#include <llvm/IR/InlineAsm.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/Metadata.h>
#include <llvm/IR/Module.h>

namespace vereda::ir {

// Old-style declarations and calls across modules can disagree on their
// function types. Resolving their target does not validate their signature.
inline llvm::Function *calledFunction(const llvm::CallBase &call) {
  return llvm::dyn_cast<llvm::Function>(call.getCalledOperand()->stripPointerCasts());
}

// A loader proof excludes this arm of an indirect dispatch. Only termination
// uses this certificate; the ordinary walker retains every arm and fallback.
inline bool terminationExcludes(const llvm::CallBase &call) {
  llvm::MDNode *closed = call.getMetadata("vereda.closed.targets");
  llvm::Function *callee = calledFunction(call);
  if (!closed || !callee)
    return false;
  for (const llvm::MDOperand &operand : closed->operands())
    if (auto *v = llvm::dyn_cast_or_null<llvm::ValueAsMetadata>(operand.get());
        v && v->getValue() == callee)
      return false;
  return true;
}

// The ordinary walk models these calls by fresh register outputs and no
// program-memory writes. Labels and exceptional control flow are not calls.
inline bool registerOnlyAsm(const llvm::CallBase &call) {
  auto *ia = llvm::dyn_cast<llvm::InlineAsm>(call.getCalledOperand());
  if (!ia || !llvm::isa<llvm::CallInst>(call))
    return false;
  for (const llvm::InlineAsm::ConstraintInfo &ci : ia->ParseConstraints())
    if ((ci.Type == llvm::InlineAsm::isOutput && ci.isIndirect) ||
        (ci.Type == llvm::InlineAsm::isClobber && ci.Codes[0] == "{memory}") ||
        ci.Type == llvm::InlineAsm::isLabel)
      return false;
  return true;
}

// A formal without an actual of the same type has no known value. Extra
// actuals do not bind any formal.
inline llvm::Value *calledArgument(const llvm::CallBase &call,
                                  const llvm::Argument &formal) {
  unsigned index = formal.getArgNo();
  if (index >= call.arg_size())
    return nullptr;
  llvm::Value *actual = call.getArgOperand(index);
  return actual->getType() == formal.getType() ? actual : nullptr;
}

// The global an asm's text means by a name: the one of that name, or the one
// clang names with a leading \1 for void f(void) asm("\1name") (#1444).
inline llvm::GlobalValue *asmSymbol(const llvm::Module &m, llvm::StringRef name) {
  llvm::GlobalValue *g = m.getNamedValue(name);
  return g ? g : m.getNamedValue(("\1" + name).str());
}

// The names in an asm's text, which is where it refers to a symbol.
inline void asmNames(llvm::StringRef text, llvm::SmallVectorImpl<llvm::StringRef> &names) {
  llvm::SplitString(text, names, " \t\n\r;,()*$%+-:{}@=");
}

// The symbols an asm's text may define, which another asm can call or jump to
// by name: a named label, and every name in an assignment or in a directive
// other than the section and data ones the kernel's idioms use. A numeric
// label (1:) has no name to call.
inline void asmDefinedSymbols(llvm::StringRef text, llvm::SmallVectorImpl<llvm::StringRef> &names) {
  llvm::SmallVector<llvm::StringRef, 8> statements;
  llvm::SplitString(text, statements, "\n\r;");
  for (llvm::StringRef statement : statements) {
    llvm::SmallVector<llvm::StringRef, 4> words;
    llvm::SplitString(statement, words, " \t");
    bool all = statement.contains('=');
    for (size_t i = 0; i < words.size() && !all; ++i) {
      llvm::StringRef word = words[i];
      // A label, which an instruction may follow; blanks may precede its colon.
      bool spaced = i + 1 < words.size() && words[i + 1].starts_with(":");
      if (word.contains(':') || spaced) {
        llvm::StringRef name = word.take_until([](char ch) { return ch == ':'; });
        if (!name.empty() && !llvm::all_of(name, llvm::isDigit))
          names.push_back(name);
        all = !spaced && !word.ends_with(":"); // a:b, or what follows the colon
        continue;
      }
      all = word.starts_with(".") &&
            !llvm::is_contained<llvm::StringRef>(
                {".section", ".pushsection", ".popsection", ".previous", ".text", ".balign",
                 ".align", ".p2align", ".byte", ".word", ".short", ".int", ".long", ".quad",
                 ".skip", ".org"},
                word);
      break;
    }
    if (all)
      asmNames(statement, names);
  }
}

// Macro names can shadow even an instruction or directive that lowering
// otherwise recognizes. Unlike labels and visibility directives, they change
// what the mnemonic itself executes.
inline void asmDefinedMacros(llvm::StringRef text,
                             llvm::SmallVectorImpl<llvm::StringRef> &names) {
  llvm::SmallVector<llvm::StringRef, 8> statements;
  llvm::SplitString(text, statements, "\n\r;");
  for (llvm::StringRef statement : statements) {
    llvm::SmallVector<llvm::StringRef, 4> words;
    llvm::SplitString(statement, words, " \t,");
    llvm::ArrayRef<llvm::StringRef> w(words);
    while (!w.empty() && w[0].ends_with(":"))
      w = w.drop_front();
    llvm::StringRef directive = w.empty() ? "" : w[0];
    if (directive.contains(':'))
      directive = directive.rsplit(':').second;
    if (w.size() > 1 && directive.equals_insensitive(".macro"))
      // Keep all possible names when parameters or comments obscure the
      // definition, as asmDefinedSymbols does for the refusal scan.
      asmNames(statement, names);
  }
}

inline bool asmMayDefineSymbol(const llvm::InlineAsm &ia) {
  llvm::SmallVector<llvm::StringRef, 4> names;
  asmDefinedSymbols(ia.getAsmString(), names);
  return !names.empty();
}

} // namespace vereda::ir
