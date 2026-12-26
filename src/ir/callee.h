// Stage ir: identifies direct callees independently of the call's function
// type, and the C library calls' string arguments.
#pragma once
#include "util/assert.h"
#include <llvm/ADT/StringSwitch.h>
#include <llvm/Analysis/ValueTracking.h>
#include <llvm/ADT/StringExtras.h>
#include <llvm/IR/Function.h>
#include <llvm/IR/InlineAsm.h>
#include <llvm/IR/Constants.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/Metadata.h>
#include <llvm/IR/Module.h>
#include <llvm/Support/Regex.h>
#include <cctype>
#include <optional>

namespace vereda::ir {

// Strip glibc's __isoc99_ or __isoc23_ redirect prefix from a C library name.
inline llvm::StringRef stripIsocPrefix(llvm::StringRef name) {
  if (!name.consume_front("__isoc99_"))
    name.consume_front("__isoc23_");
  return name;
}

// setjmp / longjmp family entry points recognized by the loader, walker, and analyses.
inline bool isSetjmp(llvm::StringRef name) {
  return llvm::is_contained<llvm::StringRef>({"setjmp", "_setjmp", "__sigsetjmp", "sigsetjmp"},
                                             name);
}

inline bool isLongjmp(llvm::StringRef name) {
  return llvm::is_contained<llvm::StringRef>({"longjmp", "_longjmp", "siglongjmp", "__longjmp_chk"},
                                             name);
}

inline bool isSetjmpOrLongjmp(llvm::StringRef name) {
  return isSetjmp(name) || isLongjmp(name);
}

// Signal handler installers that can register a program function as a callback.
inline bool isSignalInstaller(llvm::StringRef name) {
  return llvm::is_contained<llvm::StringRef>(
      {"signal", "bsd_signal", "ssignal", "sysv_signal", "__sysv_signal", "sigset", "sigaction"},
      name);
}

// POSIX synchronization operations that only touch opaque synchronization state
// and never store a program pointer into observable memory.
inline bool isPthreadSyncNoPointerStore(llvm::StringRef name) {
  return llvm::is_contained<llvm::StringRef>(
      {"pthread_mutex_lock", "pthread_mutex_unlock", "pthread_mutex_trylock",
       "pthread_mutex_init", "pthread_mutex_destroy", "pthread_cond_wait",
       "pthread_cond_timedwait", "pthread_cond_signal", "pthread_cond_broadcast",
       "pthread_cond_init", "pthread_cond_destroy", "pthread_barrier_init",
       "pthread_barrier_wait", "pthread_barrier_destroy"},
      name);
}

// The calls that report an error: the property's own, __VERIFIER_error and a
// failed assert. The walker ends the path there, except under
// --multi-property and, for reach_error, under termination.
inline bool reportsError(llvm::StringRef name, unsigned args) {
  return name == "reach_error" || name == "__VERIFIER_error" || isAssertFail(name, args);
}

// The C library functions that end the process, where the walker ends the
// path. They differ in what runs before: ir puts the atexit handlers in front
// of exit, and the leak checks tell abort from the others.
inline bool endsProcess(llvm::StringRef name) {
  return llvm::is_contained<llvm::StringRef>({"abort", "exit", "_Exit", "_exit", "quick_exit"},
                                             name);
}

// The C library functions that only return a fresh block. The models of
// realloc, strdup and strndup also read the block they are given, and realloc
// frees it, so a caller taking those in has more to say about them.
inline bool returnsFreshBlock(llvm::StringRef name) {
  return llvm::is_contained<llvm::StringRef>({"malloc", "calloc", "aligned_alloc", "valloc"},
                                             name);
}

// For declarations and linked models the walker may answer these calls
// directly. Analyses relying on the callee body must allow for that.
enum class StringOperation { None, Compare, Find, Length };

inline StringOperation stringOperation(llvm::StringRef name) {
  return llvm::StringSwitch<StringOperation>(name)
      .Cases({"memcmp", "bcmp"}, StringOperation::Compare)
      .Case("memchr", StringOperation::Find)
      .Case("strlen", StringOperation::Length)
      .Default(StringOperation::None);
}

// The threaded walker enters these byte loops even when a sequential
// range summary would be available.
inline bool threadByteModel(llvm::StringRef name) {
  return llvm::StringSwitch<bool>(name)
      .Cases({"__vereda_thread_memcpy", "__vereda_thread_memmove", "__vereda_thread_memset"}, true)
      .Cases({"memcpy", "memmove", "memset", "memcmp", "bcmp", "bzero"}, true)
      .Cases({"strcpy", "strncpy", "strcat", "strncat", "strcmp", "strlen"}, true)
      .Default(false);
}

// The name behind a symbol with Rust's mangling, else an empty one.
std::string rustSymbol(llvm::StringRef name);

// Whether symbol, from rustSymbol, is one of Rust's panic entry points: a call
// to it fails and ends the path, so its body is never walked.
inline bool rustPanic(llvm::StringRef symbol) {
  return symbol.starts_with("core::panicking::panic") ||
         symbol.starts_with("core::panicking::assert_failed") ||
         symbol.starts_with("std::panicking::begin_panic") ||
         symbol.starts_with("std::panicking::rust_panic_with_hook") ||
         symbol == "std::panicking::panic" || symbol.starts_with("std::panicking::panic::");
}

// The functions that say what a pointer points to.
inline bool isPointerQuery(llvm::StringRef name) {
  return name == "__VERIFIER_is_allocated" || name == "__VERIFIER_pointer_object" ||
         name == "__VERIFIER_pointer_offset";
}

// Whether the program calls one. Their answers need what is otherwise kept
// only to check accesses: where the life of a local ends, and which addresses
// name no object.
inline bool queriesPointers(const llvm::Module &m) {
  return llvm::any_of(m.functions(), [](const llvm::Function &f) {
    return isPointerQuery(f.getName()) && !f.use_empty();
  });
}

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

// The caller decides whether the function has library semantics and
// which pointer arguments it may read. A nonconstant format can write.
inline bool outputWithoutCountStore(const llvm::CallBase &call, llvm::StringRef name) {
  if (name == "puts" || name == "putchar")
    return true;
  if (name != "printf" || call.arg_empty())
    return false;
  llvm::StringRef fmt;
  if (!llvm::getConstantStringInfo(call.getArgOperand(0), fmt))
    return false;
  // %n writes to a pointer argument; reject any format string containing it.
  for (size_t i = 0; i < fmt.size(); ++i) {
    if (fmt[i] != '%')
      continue;
    ++i;
    while (i < fmt.size() && !std::isalpha(static_cast<unsigned char>(fmt[i])) && fmt[i] != '%')
      ++i;
    while (i < fmt.size() &&
           llvm::is_contained<char>({'h', 'l', 'j', 'z', 't', 'L'}, fmt[i]))
      ++i;
    if (i < fmt.size() && fmt[i] == 'n')
      return false;
  }
  return true;
}

struct AsmMemory {
  llvm::SmallVector<llvm::Value *, 4> outputs;
  bool indirect = false;
  bool clobber = false;

  bool mayWrite() const { return clobber || !outputs.empty(); }
};

// Constraint numbers include register outputs, but only indirect
// operands and inputs consume call arguments. Leave jumping assembly
// and unrecognized constraints to the caller's unsupported path.
inline std::optional<AsmMemory> asmMemory(const llvm::CallBase &call) {
  auto *ia = llvm::dyn_cast<llvm::InlineAsm>(call.getCalledOperand());
  if (!ia || !llvm::isa<llvm::CallInst>(call) || call.getMetadata("vereda.asm.undeclared.write"))
    return std::nullopt;
  auto constraints = ia->ParseConstraints();
  if (constraints.empty() && !ia->getConstraintString().empty())
    return std::nullopt;
  AsmMemory memory;
  unsigned arg = 0;
  for (const auto &ci : constraints) {
    if (ci.Type == llvm::InlineAsm::isLabel)
      return std::nullopt;
    if (ci.Type == llvm::InlineAsm::isClobber) {
      if (ci.Codes.empty())
        return std::nullopt;
      memory.clobber |= ci.Codes[0] == "{memory}";
      continue;
    }
    if (!ci.isIndirect && ci.Type != llvm::InlineAsm::isInput)
      continue;
    if (arg >= call.arg_size())
      return std::nullopt;
    memory.indirect |= ci.isIndirect;
    if (ci.Type == llvm::InlineAsm::isOutput)
      memory.outputs.push_back(call.getArgOperand(arg));
    ++arg;
  }
  return memory;
}

// Indirect inputs can read memory without writing it.
inline bool registerOnlyAsm(const llvm::CallBase &call) {
  auto memory = asmMemory(call);
  return memory && !memory->mayWrite();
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

// An inline asm call's text with each constant operand read as its value: an
// integer, which may be part of a name (call __get_user_${3:P}) or an offset
// (call hypercall_page+${3:c}), or the name of a global (call ${4:P}).
inline std::string asmText(const llvm::CallBase &call) {
  auto *ia = llvm::cast<llvm::InlineAsm>(call.getCalledOperand());
  llvm::SmallVector<llvm::Value *, 8> operands; // by operand number; null: not an argument
  unsigned arg = 0;
  for (const llvm::InlineAsm::ConstraintInfo &ci : ia->ParseConstraints())
    if (ci.Type != llvm::InlineAsm::isClobber)
      operands.push_back(ci.isIndirect || ci.Type == llvm::InlineAsm::isInput
                             ? call.getArgOperand(arg++)
                             : nullptr);
  std::string text;
  llvm::StringRef rest = ia->getAsmString();
  while (!rest.empty()) {
    // The operand pattern is anchored at a dollar sign. Copy the literal
    // span in one step and leave escapes and operands to the parser below.
    size_t dollar = rest.find('$');
    text += rest.take_front(dollar);
    if (dollar == llvm::StringRef::npos)
      break;
    rest = rest.drop_front(dollar);
    static const llvm::Regex operand("^\\$(\\{([0-9]+)(:[a-zA-Z]+)?\\}|([0-9]+))");
    llvm::SmallVector<llvm::StringRef, 5> match;
    unsigned n;
    size_t taken = rest.starts_with("$$") ? 2 : 1;
    const llvm::Value *v = nullptr;
    if (taken == 1 && operand.match(rest, &match) &&
        !(match[2].empty() ? match[4] : match[2]).getAsInteger(10, n) && n < operands.size() &&
        operands[n])
      v = operands[n]->stripPointerCasts();
    if (auto *ci = llvm::dyn_cast_or_null<llvm::ConstantInt>(v)) {
      text += llvm::toString(ci->getValue(), 10, false);
      taken = match[0].size();
    } else if (v && llvm::isa<llvm::GlobalValue>(v) && v->hasName()) {
      text += v->getName().ltrim('\1'); // clang's mark of a name given by asm("...")
      taken = match[0].size();
    } else {
      text += rest.take_front(taken);
    }
    rest = rest.drop_front(taken);
  }
  return text;
}

// Library dispatch must not replace a program-provided implementation.
inline bool hasLibrarySemantics(const llvm::Function &f) {
  return f.isDeclaration() || f.getMetadata("vereda.linked.model");
}

// A diagnostic emitted by err has the same library semantics as its
// public counterpart, independently of the symbol chosen by LLVM.
inline llvm::StringRef libraryName(const llvm::Function &f) {
  llvm::Attribute diagnostic = f.getFnAttribute("vereda.diagnostic");
  return diagnostic.isValid() ? diagnostic.getValueAsString() : f.getName();
}

// The historical heap summary requires both a model and its expected ABI.
inline bool historicalStringModel(const llvm::CallBase &c, const llvm::Function &callee) {
  if (!ir::hasLibrarySemantics(callee) || c.hasOperandBundles())
    return false;
  for (unsigned i = 0; i < c.arg_size(); ++i)
    if (c.isByValArgument(i))
      return false;
  llvm::StringRef lib = libraryName(callee);
  unsigned ptrBits = c.getModule()->getDataLayout().getPointerSizeInBits();
  if ((lib == "strchr" || lib == "strrchr") && c.arg_size() == 2 &&
      c.getType()->isPointerTy() && c.getArgOperand(0)->getType()->isPointerTy() &&
      c.getArgOperand(1)->getType()->isIntegerTy())
    return true;
  if (lib == "strstr" && c.arg_size() == 2 &&
      c.getType()->isPointerTy() && c.getArgOperand(0)->getType()->isPointerTy() &&
      c.getArgOperand(1)->getType()->isPointerTy())
    return true;
  if (lib == "memchr" && c.arg_size() == 3 &&
      c.getType()->isPointerTy() && c.getArgOperand(0)->getType()->isPointerTy() &&
      c.getArgOperand(1)->getType()->isIntegerTy() &&
      c.getArgOperand(2)->getType()->isIntegerTy())
    return true;
  if (lib == "strlen" && c.arg_size() == 1 &&
      c.getType()->isIntegerTy(ptrBits) && c.getArgOperand(0)->getType()->isPointerTy())
    return true;
  if (lib == "strnlen" && c.arg_size() == 2 &&
      c.getType()->isIntegerTy(ptrBits) && c.getArgOperand(0)->getType()->isPointerTy() &&
      c.getArgOperand(1)->getType()->isIntegerTy())
    return true;
  if (lib == "strcmp" && c.arg_size() == 2 &&
      c.getType()->isIntegerTy(32) && c.getArgOperand(0)->getType()->isPointerTy() &&
      c.getArgOperand(1)->getType()->isPointerTy())
    return true;
  if ((lib == "strncmp" || lib == "memcmp" || lib == "bcmp") && c.arg_size() == 3 &&
      c.getType()->isIntegerTy(32) && c.getArgOperand(0)->getType()->isPointerTy() &&
      c.getArgOperand(1)->getType()->isPointerTy() &&
      c.getArgOperand(2)->getType()->isIntegerTy())
    return true;
  return false;
}

// The walker can check ranges, format arguments or historical pointers
// at the call boundary even when a linked implementation exists.
inline bool interceptedModel(const llvm::CallBase &call, const llvm::Function &callee) {
  if (callee.getMetadata("vereda.closed.formatter"))
    return true;
  if (!callee.getMetadata("vereda.linked.model"))
    return false;
  return historicalStringModel(call, callee) ||
         llvm::is_contained<llvm::StringRef>({"memcpy", "memmove", "memset", "memcmp", "bcmp",
                                             "memchr", "strlen", "puts", "fputs", "perror"},
                                            libraryName(callee));
}

// Whether the function called name prints its last named argument as a
// printf format: the printf family, syslog, err, errx, warn and warnx.
inline bool printsFormat(llvm::StringRef name) {
  return name.ends_with("printf") ||
         llvm::is_contained<llvm::StringRef>({"syslog", "err", "errx", "warn", "warnx"}, name);
}

// Whether the function called name takes a wide format. LLVM's
// getConstantStringInfo reads one as bytes, a string that ends in its first
// character.
inline bool takesWideFormat(llvm::StringRef name) {
  return name.ends_with("wprintf") || name.ends_with("wscanf");
}

// The operands of call c that the C library function it calls needs to be
// strings (null where the function allows it): the formats of the output,
// input and diagnostic calls, and the names, paths, modes, commands and
// patterns C17 and POSIX say are strings; for execl, each argument up to
// the null pointer ending its list. Each is const: the function only reads
// it. The functions whose models read the string as glibc does (strtol,
// atoi, sprintf, ...) are not listed.
inline llvm::SmallVector<unsigned, 2> stringOperands(const llvm::CallBase &c) {
  const llvm::Function *f = calledFunction(c);
  if (!f)
    return {};
  llvm::StringRef name = stripIsocPrefix(libraryName(*f));
  unsigned bits = llvm::StringSwitch<unsigned>(name)
      .Cases({"puts", "fputs", "perror", "printf", "vprintf", "scanf", "warn", "warnx", "vwarn",
              "vwarnx", "remove", "system", "getenv", "unsetenv", "putenv", "open", "open64",
              "creat", "creat64", "access", "stat", "lstat", "chdir", "chmod", "chown", "mkdir",
              "rmdir", "unlink", "readlink", "truncate", "mkfifo", "opendir", "realpath", "execv",
              "execvp", "execve", "execvpe", "dlopen", "openlog", "getpwnam", "getgrnam",
              "gethostbyname", "inet_addr", "glob", "fputs_unlocked"},
             0b1)
      .Cases({"fprintf", "dprintf", "vfprintf", "vdprintf", "fscanf", "syslog", "vsyslog", "err",
              "errx", "verr", "verrx", "setlocale", "fdopen", "openat", "openat64", "faccessat",
              "dlsym", "inet_pton", "regcomp", "posix_spawn", "posix_spawnp"},
             0b10)
      .Cases({"sscanf", "fopen", "fopen64", "freopen", "freopen64", "popen", "rename", "link",
              "symlink", "setenv", "fnmatch", "getaddrinfo", "tempnam"},
             0b11)
      .Case("strftime", 0b100)
      .Cases({"execl", "execlp", "execle"}, ~0u)
      .Default(0);
  llvm::SmallVector<unsigned, 2> out;
  for (unsigned i = 0; bits && i < c.arg_size() && i < 32; ++i) {
    const llvm::Value *a = c.getArgOperand(i);
    if (bits == ~0u && llvm::isa<llvm::ConstantPointerNull>(a))
      break;
    if ((bits >> i & 1) && a->getType()->isPointerTy())
      out.push_back(i);
  }
  return out;
}

// The operands of call c that the exec or posix_spawn function it calls
// needs to be arrays of pointers to strings ending with a null pointer
// (POSIX): argv, and envp where it takes one, execle's last.
inline llvm::SmallVector<unsigned, 2> stringArrayOperands(const llvm::CallBase &c) {
  const llvm::Function *f = calledFunction(c);
  if (!f)
    return {};
  unsigned n = c.arg_size();
  llvm::SmallVector<unsigned, 2> out =
      llvm::StringSwitch<llvm::SmallVector<unsigned, 2>>(f->getName())
          .Cases({"execv", "execvp"}, {1})
          .Cases({"execve", "execvpe", "fexecve"}, {1, 2})
          .Cases({"posix_spawn", "posix_spawnp"}, {4, 5})
          .Case("execle", {n - 1})
          .Default({});
  llvm::erase_if(out, [&](unsigned i) {
    return i == 0 || i >= n || !c.getArgOperand(i)->getType()->isPointerTy();
  });
  return out;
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

// Resolve assembly names while the expanded text still owns their storage.
inline void forAsmSymbol(const llvm::Module &m, llvm::StringRef text,
                         llvm::function_ref<void(llvm::GlobalValue *)> visit) {
  llvm::SmallVector<llvm::StringRef, 8> names;
  asmNames(text, names);
  for (llvm::StringRef name : names)
    if (auto *symbol = asmSymbol(m, name))
      visit(symbol);
}

inline void forModuleAsmSymbol(const llvm::Module &m,
                               llvm::function_ref<void(llvm::GlobalValue *)> visit) {
  for (const auto &fragment : m.getModuleInlineAsm())
    forAsmSymbol(m, fragment.Asm, visit);
}

// A memory clobber may modify named globals in addition to the objects
// reached through operands. A name can include an immediate operand.
inline llvm::SmallVector<llvm::GlobalVariable *, 4>
asmMutableGlobals(const llvm::CallBase &call) {
  llvm::SmallVector<llvm::GlobalVariable *, 4> globals;
  forAsmSymbol(*call.getModule(), asmText(call), [&](llvm::GlobalValue *symbol) {
    if (auto *g = llvm::dyn_cast<llvm::GlobalVariable>(symbol); g && !g->isConstant())
      globals.push_back(g);
  });
  return globals;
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
