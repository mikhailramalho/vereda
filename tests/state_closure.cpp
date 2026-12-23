// State closure with many arithmetic facts and repeated control tuples.
#undef NDEBUG
#include "analysis/candidates.h"
#include "analysis/state_closure.h"

#include <llvm/AsmParser/Parser.h>
#include <llvm/IR/Module.h>
#include <llvm/IR/Verifier.h>
#include <llvm/Support/SourceMgr.h>
#include <cassert>

using namespace llvm;
using namespace vereda::analysis;

static void counters(unsigned count, bool fail) {
  LLVMContext ctx;
  SMDiagnostic error;
  std::string ir;
  raw_string_ostream os(ir);
  os << "declare i32 @__VERIFIER_nondet_int()\ndeclare void @reach_error()\n";
  for (unsigned n = 0; n < count; ++n)
    os << "@c" << n << " = global i32 0\n";
  os << "define void @f() { entry: br label %loop\nloop:\n";
  for (unsigned n = 0; n < count; ++n)
    os << "%x" << n << " = load i32, ptr @c" << n << "\n"
       << "%y" << n << " = add i32 %x" << n << ", 1\n"
       << "store i32 %y" << n << ", ptr @c" << n << "\n";
  if (fail)
    os << "%bad = icmp eq i32 %y" << count - 1 << ", 2\n"
       << "br i1 %bad, label %error, label %loop\n"
       << "error: call void @reach_error()\nret void\n";
  else
    os << "br label %loop\n";
  os << "}\n";
  auto m = parseAssemblyString(ir, error, ctx);
  assert(m && !verifyModule(*m));
  ClosurePath path;
  std::vector<Candidate> proposals;
  assert(stateClosure(*m->getFunction("f"), proposals, path) == !fail);
  if (fail)
    assert(path.visits == 2);
}

// The two varying i32 globals fill the packed word. The i8 control
// location distinguishes 65 states. Projecting the low bit gives two
// tuples, while including the phase gives 65 distinct pairs.
static void controlTuples(bool repeat) {
  LLVMContext ctx;
  SMDiagnostic error;
  std::string ir = std::string(R"(
    declare i32 @__VERIFIER_nondet_int()
    declare void @reach_error()
    @a = global i32 0
    @b = global i32 0
    @phase = global i8 0
    @counter = global i32 0
    define void @f() {
    entry:
      br label %loop
    loop:
      %n = load i32, ptr @counter
      %inc = add i32 %n, 1
      store i32 %inc, ptr @counter
      %i = load i8, ptr @phase
      %x = zext i8 %i to i32
      %y = add i32 %x, 1
      %next = trunc i32 %y to i8
      store i8 %next, ptr @phase
      %bit = trunc i32 %y to i1
      %p = zext i1 %bit to i32
      store i32 )") + (repeat ? "%p" : "%x") + R"(, ptr @a
      store i32 %p, ptr @b
      %done = icmp eq i8 %i, 64
      br i1 %done, label %error, label %loop
    error:
      call void @reach_error()
      ret void
    }
  )";
  auto m = parseAssemblyString(ir, error, ctx);
  assert(m && !verifyModule(*m));
  ClosurePath path;
  std::vector<Candidate> proposals;
  assert(!stateClosure(*m->getFunction("f"), proposals, path));
  assert(path.visits == 65);
  if (!repeat) {
    assert(proposals.empty());
    return;
  }
  assert(proposals.size() == 1);
  auto &allowed = proposals.front().allowed;
  assert(allowed.size() == 2 && allowed[0].getSingleElement()->isZero() &&
         *allowed[1].getSingleElement() == 0x100000001ULL);
}

int main() {
  for (unsigned count : {63, 64, 65, 256}) {
    counters(count, false);
    counters(count, true);
  }
  controlTuples(true);
  controlTuples(false);
}
