// Scalar extraction preserves initialization, backedges and exit errors.
#undef NDEBUG
#include "solver/solver.h"
#include "solver/pdr_queries.h"
#include "walker/walker.h"
#include <cassert>
#include <llvm/AsmParser/Parser.h>
#include <llvm/IR/Module.h>
#include <llvm/Support/SourceMgr.h>
using namespace vereda;

int main() {
  llvm::LLVMContext context;
  llvm::SMDiagnostic diagnostic;
  auto module = llvm::parseAssemblyString(R"(
target datalayout = "e-p:64:64"
declare i8 @__VERIFIER_nondet_uchar(...)
declare void @reach_error()
define i32 @main() {
entry: br label %loop
loop:
  %x = phi i8 [0, %entry], [%xn, %back]
  %y = phi i8 [0, %entry], [%yn, %back]
  %bad = icmp ne i8 %x, %y
  br i1 %bad, label %error, label %back
back:
  %u = call i8 (...) @__VERIFIER_nondet_uchar()
  %xn = add i8 %x, %u
  %yn = add i8 %y, %u
  br label %loop
error:
  call void @reach_error()
  unreachable
}
)",
                                          diagnostic, context);
  assert(module);
  auto created = solver::create(camada::SolverKind::Bitwuzla, true);
  assert(created);
  auto s = std::move(*created);
  encode::Terms t(*s);
  memory::Memory mem(t, module->getDataLayout());
  encode::Encoder enc(t, mem);
  walker::ScalarSystem system;
  assert(walker::scalarSystem(*module->getFunction("main"), enc, mem, system));
  assert(system.pre.size() == 2);
  auto unsat = [&](encode::Term query) {
    return encode::checked(*s, s->checkSatAssuming({t.solverTerm(query)})) ==
           camada::CheckResult::UNSAT;
  };
  assert(!unsat(system.initial));
  assert(
      unsat(t.land(system.initial, t.lnot(t.eq(system.pre[0], t.bv(0, 8))))));
  assert(!unsat(system.bad));
  assert(unsat(t.land(t.eq(system.pre[0], system.pre[1]), system.bad)));
  assert(unsat(t.land(system.next,
                      t.land(t.eq(system.pre[0], system.pre[1]),
                             t.lnot(t.eq(system.post[0], system.post[1]))))));
  // The iteration input is fresh and unconstrained: both updates exist.
  for (int value : {0, 255})
    assert(!unsat(
        t.land(system.initial,
               t.land(system.next, t.eq(system.post[0], t.bv(value, 8))))));
  auto refuses = [&](const char *ir) {
    auto other = llvm::parseAssemblyString(ir, diagnostic, context);
    assert(other);
    auto created = solver::create(camada::SolverKind::Bitwuzla, true);
    assert(created);
    auto backend = std::move(*created);
    encode::Terms terms(*backend);
    memory::Memory memory(terms, other->getDataLayout());
    encode::Encoder encoder(terms, memory);
    walker::ScalarSystem refused;
    assert(!walker::scalarSystem(*other->getFunction("main"), encoder, memory,
                                 refused));
  };
  refuses(R"(
    @g = global i8 0
    define i32 @main() {
    entry: br label %loop
    loop:
      %x = load volatile i8, ptr @g
      store volatile i8 %x, ptr @g
      br label %loop
    }
  )");
  refuses(R"(
    declare i8 @__VERIFIER_nondet_uchar(...)
    define i32 @main() {
    entry:
      %u = call i8 (...) @__VERIFIER_nondet_uchar()
      br label %loop
    loop:
      %x = phi i8 [0, %entry], [%next, %loop]
      %next = add i8 %x, %u
      br label %loop
    }
  )");
  refuses(R"(
    define i32 @main() {
    entry: br label %outer
    outer: br label %inner
    inner: br i1 true, label %inner, label %back
    back: br label %outer
    }
  )");
  refuses(R"(
    declare void @a()
    declare void @b()
    define i32 @main() {
    entry: br label %loop
    loop:
      %x = phi i8 [0, %entry], [%next, %loop]
      %address_order = icmp ult ptr @a, @b
      %next = select i1 %address_order, i8 1, i8 %x
      br label %loop
    }
  )");

  // A prefix input used directly on a backedge is persistent state too.
  refuses(R"(
    declare i8 @__VERIFIER_nondet_uchar(...)
    define i32 @main() {
    entry:
      %u = call i8 (...) @__VERIFIER_nondet_uchar()
      br label %loop
    loop:
      %x = phi i8 [0, %entry], [%u, %loop]
      br label %loop
    }
  )");

  auto bypassModule = llvm::parseAssemblyString(R"(
    target datalayout = "e-p:64:64"
    declare i8 @__VERIFIER_nondet_uchar()
    declare i1 @__VERIFIER_nondet_bool()
    declare void @reach_error()
    define i32 @main() {
    entry:
      %p = call i8 @__VERIFIER_nondet_uchar()
      %square = mul i8 %p, %p
      %sum = add i8 %square, %p
      %bit = and i8 %sum, 1
      %enter = icmp ne i8 %bit, 0
      br i1 %enter, label %loop, label %done
    loop:
      %x = phi i8 [0, %entry], [%next, %body]
      %again = call i1 @__VERIFIER_nondet_bool()
      br i1 %again, label %body, label %done
    body:
      %inc = add i8 %x, 1
      %next = and i8 %inc, 15
      br label %loop
    done:
      %result = phi i8 [0, %entry], [%x, %loop]
      %p50 = icmp eq i8 %p, 50
      %zero = icmp eq i8 %result, 0
      %bad = and i1 %p50, %zero
      br i1 %bad, label %error, label %return
    error:
      call void @reach_error()
      unreachable
    return: ret i32 0
    }
  )", diagnostic, context);
  assert(bypassModule);
  auto backend = solver::create(camada::SolverKind::Bitwuzla, true);
  assert(backend);
  encode::Terms bt(**backend);
  memory::Memory bm(bt, bypassModule->getDataLayout());
  encode::Encoder be(bt, bm);
  walker::ScalarSystem bypass;
  assert(walker::scalarSystem(*bypassModule->getFunction("main"), be, bm, bypass));
  solver::PDRQueries certificate(bt, bypass.pre, bypass.post, bypass.initial,
                                bypass.next, bypass.bad, bypass.prefixBad);
  assert(certificate.initial({}) == solver::QueryAnswer::Unsat);
  // A false invariant satisfies the loop obligations vacuously, but cannot
  // certify an error on the path that never entered that loop.
  assert(!certificate.certify({{}}));

}
