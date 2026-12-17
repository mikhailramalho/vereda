// One loop iteration as a transition relation (walker.h, Transition): scalar
// phis, preserved objects, callee writes and nested loops. Header memory
// uses the same provenance-preserving may-write havoc as the safety step.
#undef NDEBUG
#include "encode/encoder.h"
#include "ir/load.h"
#include "solver/solver.h"
#include "solver/model.h"
#include "walker/walker.h"
#include "walker/ranking.h"
#include <cassert>
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Dominators.h>
#include <llvm/AsmParser/Parser.h>
#include <llvm/Support/SourceMgr.h>
#include <llvm/Support/FileSystem.h>
#include <llvm/Support/raw_ostream.h>
#include <string>

using namespace vereda;
using encode::Term;

namespace {

const char *Header = R"(
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-i128:128-f80:128-n8:16:32:64-S128"
target triple = "x86_64-unknown-linux-gnu"
declare i32 @__VERIFIER_nondet_int()
declare void @__VERIFIER_assert(i32)
)";

// The transitions of the loop headed by block loop in main.
struct Run {
  llvm::LLVMContext ctx;
  std::unique_ptr<llvm::Module> m;
  camada::SMTSolverRef s;
  std::unique_ptr<encode::Terms> t;
  std::unique_ptr<memory::Memory> mem;
  std::unique_ptr<encode::Encoder> enc;
  checks::Checks checks;
  walker::Trace trace;
  std::vector<walker::Transition> out;
  const llvm::BasicBlock *header = nullptr;
  std::string error;

  Run(const std::string &ir, llvm::StringRef loop, unsigned unwind = 0, bool uninit = false,
      llvm::StringRef owner = "main") {
    llvm::SmallString<64> path;
    int fd;
    assert(!llvm::sys::fs::createTemporaryFile("loop_transition", "ll", fd, path));
    {
      llvm::raw_fd_ostream os(fd, /*shouldClose=*/true);
      os << Header << ir;
    }
    auto loaded = ir::load(path, ctx, "", "", true, false, false, false, uninit);
    llvm::sys::fs::remove(path);
    assert(loaded);
    m = std::move(*loaded);
    auto created = solver::create(camada::SolverKind::Bitwuzla);
    assert(created);
    s = std::move(*created);
    t = std::make_unique<encode::Terms>(*s);
    mem = std::make_unique<memory::Memory>(*t, m->getDataLayout(), uninit);
    enc = std::make_unique<encode::Encoder>(*t, *mem);
    llvm::Function &main = *m->getFunction("main");
    llvm::Function *loopFunction = m->getFunction(owner);
    assert(loopFunction);
    for (const llvm::BasicBlock &bb : *loopFunction)
      if (bb.getName() == loop)
        header = &bb;
    assert(header);
    walker::Options opts;
    opts.unwind = unwind;
    opts.showIterations = false;
    opts.uninitCheck = uninit;
    if (llvm::Error e = walker::transitions(main, *header, opts, *enc, *mem, checks, trace, out))
      error = llvm::toString(std::move(e));
  }

  // The position of header's phi name.
  unsigned phi(llvm::StringRef name) const {
    unsigned i = 0;
    for (const llvm::PHINode &p : header->phis()) {
      if (p.getName() == name)
        return i;
      ++i;
    }
    assert(false && "no such phi");
    return 0;
  }
  bool sat(const Term &f) {
    return s->checkSatAssuming({t->solverTerm(f)}) == camada::CheckResult::SAT;
  }
  bool valid(const Term &f) {
    return s->checkSatAssuming({t->solverTerm(t->lnot(f))}) == camada::CheckResult::UNSAT;
  }
  // The i32 at element k (an i64 term) of the global array name.
  Term element(memory::State st, llvm::StringRef name, const Term &k) {
    Term p = mem->advance(mem->global(m->getNamedGlobal(name)), t->mul(k, t->bv(4, 64)));
    return mem->load(st, p, llvm::Type::getInt32Ty(ctx));
  }
};

void scalars() {
  Run r(R"(
define i32 @main() {
entry:
  %n = call i32 @__VERIFIER_nondet_int()
  br label %loop
loop:
  %i = phi i32 [ 0, %entry ], [ %i1, %body ]
  %s = phi i32 [ 0, %entry ], [ %s1, %body ]
  %c = icmp slt i32 %i, %n
  br i1 %c, label %body, label %exit
body:
  %ok = icmp ne i32 %i, 7
  %okz = zext i1 %ok to i32
  call void @__VERIFIER_assert(i32 %okz)
  %s1 = add i32 %s, 2
  %i1 = add i32 %i, 1
  br label %loop
exit:
  ret i32 %s
}
)",
        "loop");
  assert(r.error.empty() && r.out.size() == 1);
  walker::Transition &tr = r.out[0];
  encode::Terms &t = *r.t;
  unsigned i = r.phi("i"), s = r.phi("s");
  assert(tr.pre.size() == 2 && tr.post.size() == 2);
  assert(r.valid(t.implies(tr.next, t.eq(tr.post[i], t.add(tr.pre[i], t.bv(1, 32))))));
  assert(r.valid(t.implies(tr.next, t.eq(tr.post[s], t.add(tr.pre[s], t.bv(2, 32))))));
  // Any state: not only the first iteration's.
  assert(r.sat(t.land(tr.next, t.eq(tr.pre[i], t.bv(1000, 32)))));
  // The assertion fails in this iteration exactly where i is 7.
  assert(tr.checks.size() == 1);
  const Term &violated = tr.checks[0].second;
  assert(r.checks[tr.checks[0].first].property == checks::Property::Assertion);
  assert(r.sat(violated));
  assert(r.valid(t.implies(violated, t.eq(tr.pre[i], t.bv(7, 32)))));
}

void array() {
  Run r(R"(
@a = global [10 x i32] zeroinitializer
@g = global i32 5
define i32 @main() {
entry:
  br label %loop
loop:
  %i = phi i64 [ 0, %entry ], [ %i1, %body ]
  %c = icmp ult i64 %i, 10
  br i1 %c, label %body, label %exit
body:
  %p = getelementptr inbounds [10 x i32], ptr @a, i64 0, i64 %i
  %v = trunc i64 %i to i32
  store i32 %v, ptr %p
  %i1 = add i64 %i, 1
  br label %loop
exit:
  %x = load i32, ptr @g
  ret i32 %x
}
)",
        "loop");
  assert(r.error.empty() && r.out.size() == 1);
  walker::Transition &tr = r.out[0];
  encode::Terms &t = *r.t;
  Term i = tr.pre[0];
  // a is written, so any contents; g is not, so its own.
  assert(r.sat(t.lnot(t.eq(r.element(tr.preMem, "a", t.bv(3, 64)), t.bv(0, 32)))));
  Term g = r.mem->load(tr.preMem, r.mem->global(r.m->getNamedGlobal("g")),
                       llvm::Type::getInt32Ty(r.ctx));
  assert(r.valid(t.eq(g, t.bv(5, 32))));
  // A transition has no SCEV prefix hypothesis: future writes are arbitrary too.
  Term unreached = t.symbol("unreached", r.s->mkBVSort(64));
  Term future = t.land(tr.next, t.land(t.ule(i, unreached), t.ult(unreached, t.bv(10, 64))));
  assert(r.sat(t.land(future, t.lnot(t.eq(r.element(tr.preMem, "a", unreached), t.bv(0, 32))))));
  // Earlier writes remain arbitrary, rather than being reset to entry.
  assert(r.sat(t.land(tr.next, t.land(t.ugt(i, t.bv(3, 64)),
      t.lnot(t.eq(r.element(tr.preMem, "a", t.bv(3, 64)), t.bv(0, 32)))))));
  // a[i] = i, every other element as it was.
  assert(r.valid(t.implies(tr.next, t.eq(r.element(tr.postMem, "a", i), t.extract(i, 31, 0)))));
  Term j = t.symbol("j", r.s->mkBVSort(64));
  Term other = t.land(tr.next, t.land(t.ult(j, t.bv(10, 64)), t.lnot(t.eq(j, i))));
  assert(r.valid(t.implies(other, t.eq(r.element(tr.postMem, "a", j),
                                       r.element(tr.preMem, "a", j)))));
}

// A callee's store to a global is the loop's write too.
void call() {
  Run r(R"(
@count = global i32 0
define void @bump() {
  %v = load i32, ptr @count
  %w = add i32 %v, 1
  store i32 %w, ptr @count
  ret void
}
define i32 @main() {
entry:
  %n = call i32 @__VERIFIER_nondet_int()
  br label %loop
loop:
  %i = phi i32 [ 0, %entry ], [ %i1, %body ]
  %c = icmp slt i32 %i, %n
  br i1 %c, label %body, label %exit
body:
  call void @bump()
  %i1 = add i32 %i, 1
  br label %loop
exit:
  ret i32 0
}
)",
        "loop");
  assert(r.error.empty() && r.out.size() == 1);
  walker::Transition &tr = r.out[0];
  encode::Terms &t = *r.t;
  llvm::Type *i32 = llvm::Type::getInt32Ty(r.ctx);
  Term at = r.mem->global(r.m->getNamedGlobal("count"));
  Term before = r.mem->load(tr.preMem, at, i32), after = r.mem->load(tr.postMem, at, i32);
  assert(r.sat(t.land(tr.next, t.eq(before, t.bv(1000, 32)))));
  assert(r.valid(t.implies(tr.next, t.eq(after, t.add(before, t.bv(1, 32))))));
}

const char *Nested = R"(
define i32 @main() {
entry:
  %n = call i32 @__VERIFIER_nondet_int()
  br label %outer
outer:
  %i = phi i32 [ 0, %entry ], [ %i1, %latch ]
  %s = phi i32 [ 0, %entry ], [ %t.lcssa, %latch ]
  %c = icmp slt i32 %i, %n
  br i1 %c, label %inner.pre, label %exit
inner.pre:
  br label %inner
inner:
  %j = phi i32 [ 0, %inner.pre ], [ %j1, %inner.body ]
  %t = phi i32 [ %s, %inner.pre ], [ %t1, %inner.body ]
  %d = icmp ult i32 %j, 3
  br i1 %d, label %inner.body, label %latch
inner.body:
  %t1 = add i32 %t, 1
  %j1 = add i32 %j, 1
  br label %inner
latch:
  %t.lcssa = phi i32 [ %t, %inner ]
  %i1 = add i32 %i, 1
  br label %outer
exit:
  ret i32 %s
}
)";

void nested() {
  // The outer loop's iteration unrolls the inner loop, three times.
  {
    Run r(Nested, "outer");
    assert(r.error.empty() && r.out.size() == 1);
    walker::Transition &tr = r.out[0];
    encode::Terms &t = *r.t;
    unsigned s = r.phi("s");
    assert(r.sat(tr.next));
    assert(r.valid(t.implies(tr.next, t.eq(tr.post[s], t.add(tr.pre[s], t.bv(3, 32))))));
    assert(tr.checks.empty());
  }
  // The inner loop, reached in each of two outer iterations.
  {
    Run r(Nested, "inner", 2);
    assert(r.error.empty() && r.out.size() == 2);
    encode::Terms &t = *r.t;
    unsigned j = r.phi("j"), k = r.phi("t");
    for (walker::Transition &tr : r.out) {
      assert(r.sat(tr.next));
      assert(r.valid(t.implies(tr.next, t.eq(tr.post[j], t.add(tr.pre[j], t.bv(1, 32))))));
      assert(r.valid(t.implies(tr.next, t.eq(tr.post[k], t.add(tr.pre[k], t.bv(1, 32))))));
      assert(tr.checks.empty());
    }
    assert(!(r.out[0].pre[j] == r.out[1].pre[j]));
  }
}

// Previously rejected writes now use complete provenance havoc.
void headerEffects() {
  auto loop = [](const char *globals, const char *body) {
    return std::string(globals) + R"(
define i32 @main() {
entry:
  %q = load ptr, ptr @pp
  br label %loop
loop:
  %i = phi i64 [ 0, %entry ], [ %i1, %body ]
  %c = icmp ult i64 %i, 4
  br i1 %c, label %body, label %exit
body:
)" + body + R"(
  %i1 = add i64 %i, 1
  br label %loop
exit:
  ret i32 0
}
)";
  };
  const char *globals = "@pp = global ptr null\n@x = global i32 0\n@ps = global [4 x ptr] "
                        "zeroinitializer\ndeclare void @unknown(i64)\n";
  // Pointer stores retain arbitrary object provenance in the pre-state.
  Run stored(loop(globals, "  %p = getelementptr inbounds [4 x ptr], ptr @ps, i64 0, i64 %i\n"
                           "  store ptr @x, ptr %p"),
             "loop");
  assert(stored.error.empty() && stored.out.size() == 1);
  auto &storedTr = stored.out.front();
  Term ps = stored.mem->global(stored.m->getNamedGlobal("ps"));
  Term x = stored.mem->global(stored.m->getNamedGlobal("x"));
  auto *ptrTy = llvm::PointerType::get(stored.ctx, 0);
  // x's address has not escaped at entry. Havoc must still include its tag.
  assert(stored.sat(stored.t->eq(stored.mem->load(storedTr.preMem, ps, ptrTy), x)));
  // This invariant load is null: varying offsets could enter outside memory.
  Run loaded(loop(globals, "  %p = getelementptr inbounds i32, ptr %q, i64 %i\n"
                           "  store i32 0, ptr %p"),
             "loop");
  assert(loaded.error.empty() && loaded.out.size() == 1);
  Run unknown(loop(globals, "  call void @unknown(i64 %i)"), "loop");
  assert(unknown.error.empty() && unknown.out.size() == 1);
  assert(unknown.sat(unknown.out[0].next));
  Run pointer(R"(
@a = global [4 x i32] zeroinitializer
define i32 @main() {
entry:
  br label %loop
loop:
  %p = phi ptr [ @a, %entry ], [ %p1, %loop ]
  %p1 = getelementptr inbounds i32, ptr %p, i64 1
  %c = icmp ne ptr %p1, getelementptr inbounds (i32, ptr @a, i64 4)
  br i1 %c, label %loop, label %exit
exit:
  ret i32 0
}
)",
              "loop");
  assert(pointer.error.empty() && pointer.out.size() == 1);
  auto &tr = pointer.out[0];
  Term pre = tr.pre[pointer.phi("p")];
  Term object = pointer.mem->object(pointer.mem->global(pointer.m->getNamedGlobal("a")));
  assert(pointer.valid(pointer.t->eq(pointer.mem->object(pre), object)));
  // No range restriction: the one-past exit and arbitrary offsets are covered.
  for (uint64_t off : {0ULL, 12ULL, 16ULL, 4096ULL, ~0ULL})
    assert(pointer.sat(pointer.t->eq(pointer.mem->offset(pre), pointer.t->bv(off, 64))));
  // An array made in each iteration of an earlier loop: the term bound to it
  // is that loop's last object, not one the analysis can name from here.
  Run earlier(R"(
define i32 @main() {
entry:
  br label %first
first:
  %k = phi i64 [ 0, %entry ], [ %k1, %first ]
  %buf = alloca [4 x i32]
  %k1 = add i64 %k, 1
  %more = icmp ult i64 %k1, 2
  br i1 %more, label %first, label %between
between:
  %b = phi ptr [ %buf, %first ]
  br label %loop
loop:
  %i = phi i64 [ 0, %between ], [ %i1, %body ]
  %c = icmp ult i64 %i, 4
  br i1 %c, label %body, label %exit
body:
  %p = getelementptr inbounds i32, ptr %b, i64 %i
  store i32 0, ptr %p
  %i1 = add i64 %i, 1
  br label %loop
exit:
  ret i32 0
}
)",
              "loop");
  assert(earlier.error.empty() && earlier.out.size() == 1);
}

} // namespace

// Under --ub-uninit-check a read of a[1] can be uninitialised.
// Header havoc must keep that check violable in an arbitrary iteration.
void uninit() {
  Run r(R"(
declare void @__vereda_uninitialised(ptr captures(none)) memory(argmem: write)
define i32 @main() {
entry:
  %a = alloca [2 x i32], align 4
  call void @__vereda_uninitialised(ptr %a)
  %p = getelementptr [2 x i32], ptr %a, i64 0, i64 1
  br label %loop
loop:
  %i = phi i32 [0, %entry], [%next, %body]
  %c = icmp ult i32 %i, 3
  br i1 %c, label %body, label %exit
body:
  %v = load i32, ptr %p
  %ok = icmp eq i32 %v, 0
  %z = zext i1 %ok to i32
  call void @__VERIFIER_assert(i32 %z)
  store i32 1, ptr %a
  %next = add i32 %i, 1
  br label %loop
exit:
  ret i32 0
}
)", "loop", 0, true);
  assert(r.error.empty() && r.out.size() == 1);
  bool violable = false;
  for (auto &[idx, violated] : r.out[0].checks)
    if (r.checks[idx].property == checks::Property::UninitialisedRead && r.sat(violated))
      violable = true;
  assert(violable);
}

// The same global appears through a callee argument and a direct name. The
// complete object must be validated and havocked once, in the callee frame.
void pointerArgument() {
  Run r(R"(
@a = global [2 x i32] zeroinitializer
@b = global [2 x i32] zeroinitializer
@g = global i32 17
define void @fill(ptr %a) {
entry:
  br label %loop
loop:
  %i = phi i64 [0, %entry], [%next, %body]
  %c = icmp ult i64 %i, 2
  br i1 %c, label %body, label %exit
body:
  %p = getelementptr i32, ptr %a, i64 %i
  store i32 3, ptr %p
  store i32 5, ptr @a
  %next = add i64 %i, 1
  br label %loop
exit:
  ret void
}
define i32 @main() {
  call void @fill(ptr @a)
  call void @fill(ptr @b)
  ret i32 0
}
)", "loop", 0, false, "fill");
  assert(r.error.empty() && r.out.size() == 2);
  for (unsigned index = 0; index < r.out.size(); ++index) {
    auto &tr = r.out[index];
    Term before = r.element(tr.preMem, "a", r.t->bv(1, 64));
    assert(r.sat(r.t->land(tr.next, r.t->eq(before, r.t->bv(29, 32)))));
    Term b = r.element(tr.preMem, "b", r.t->bv(1, 64));
    if (index == 0)
      assert(r.valid(r.t->eq(b, r.t->bv(0, 32))));
    else
      assert(r.sat(r.t->land(tr.next, r.t->eq(b, r.t->bv(31, 32)))));
    Term g = r.mem->load(tr.postMem, r.mem->global(r.m->getNamedGlobal("g")),
                         llvm::Type::getInt32Ty(r.ctx));
    assert(r.valid(r.t->implies(tr.next, r.t->eq(g, r.t->bv(17, 32)))));
  }
}

// A scalar copy into an otherwise integer-only object carries the source's
// uninitialised-byte shadow. Summarising a write to its other element must
// leave that shadow violable, including through an argument root.
void pointerUninit() {
  Run r(R"(
declare void @__vereda_uninitialised(ptr captures(none)) memory(argmem: write)
define void @fill(ptr %a) {
entry:
  %p = getelementptr i32, ptr %a, i64 1
  br label %loop
loop:
  %i = phi i32 [0, %entry], [%next, %body]
  %c = icmp ult i32 %i, 3
  br i1 %c, label %body, label %exit
body:
  %v = load i32, ptr %p
  %ok = icmp eq i32 %v, 0
  %z = zext i1 %ok to i32
  call void @__VERIFIER_assert(i32 %z)
  store i32 1, ptr %a
  %next = add i32 %i, 1
  br label %loop
exit:
  ret void
}
define i32 @main() {
  %a = alloca [2 x i32]
  store i32 0, ptr %a
  %src = alloca i32
  call void @__vereda_uninitialised(ptr %src)
  %v = load i32, ptr %src
  %p = getelementptr [2 x i32], ptr %a, i64 0, i64 1
  store i32 %v, ptr %p
  call void @fill(ptr %a)
  ret i32 0
}
)", "loop", 0, true, "fill");
  assert(r.error.empty() && r.out.size() == 1);
  bool violable = false;
  for (auto &[idx, violated] : r.out[0].checks)
    if (r.checks[idx].property == checks::Property::UninitialisedRead && r.sat(violated))
      violable = true;
  assert(violable);
}

void privateCalleeLocal() {
  Run r(R"(
@g = global i32 0
define void @step() {
  %local = alloca i32
  call void @__vereda_uninitialised(ptr %local)
  store i32 7, ptr %local
  %v = load i32, ptr %local
  store i32 %v, ptr @g
  ret void
}
declare void @__vereda_uninitialised(ptr captures(none)) memory(argmem: write)
define i32 @main() {
entry:
  br label %loop
loop:
  %i = phi i32 [0, %entry], [%next, %body]
  %c = icmp ult i32 %i, 2
  br i1 %c, label %body, label %exit
body:
  call void @step()
  %next = add i32 %i, 1
  br label %loop
exit:
  ret i32 0
}
)", "loop");
  assert(r.error.empty() && r.out.size() == 1);
}

// Private and escaping callee allocations are both covered by header havoc.
void extendedCalleeLocal() {
  for (bool escaping : {false, true}) {
    std::string step = R"(
@a = global i32 0
@g = global i32 0
@escaped = global ptr null
declare void @__vereda_uninitialised(ptr captures(none)) memory(argmem: write)
define void @step() {
  %local = alloca i32
  call void @__vereda_uninitialised(ptr %local)
  store i32 7, ptr %local
  %v = load i32, ptr %local
  store i32 %v, ptr @g
)";
    if (escaping)
      step += "  store ptr %local, ptr @escaped\n";
    Run r(step + R"(
  ret void
}
define void @fill(ptr %p) {
entry:
  br label %loop
loop:
  %i = phi i32 [0, %entry], [%next, %body]
  %c = icmp ult i32 %i, 2
  br i1 %c, label %body, label %exit
body:
  call void @step()
  store i32 3, ptr %p
  %next = add i32 %i, 1
  br label %loop
exit:
  ret void
}
define i32 @main() {
  call void @fill(ptr @a)
  ret i32 0
}
)", "loop", 0, false, "fill");
    assert(r.error.empty() && r.out.size() == 1);
    assert(r.sat(r.out[0].next));
  }
}

// Readonly calls add no memory effects, for either known-only destinations
// or a later unplaced write that uses the extended transition.
void readonlyDeclaration() {
  Run r(R"(
@g = global i32 0
declare i32 @unmodelled() memory(read)
define i32 @main() {
entry:
  br label %loop
loop:
  %i = phi i32 [0, %entry], [%next, %body]
  %c = icmp ult i32 %i, 2
  br i1 %c, label %body, label %exit
body:
  %v = call i32 @unmodelled()
  store i32 %v, ptr @g
  %next = add i32 %i, 1
  br label %loop
exit:
  ret i32 0
}
)", "loop");
  assert(r.error.empty() && r.out.size() == 1);
  Run extended(R"(
@a = global i32 0
declare i32 @unmodelled() memory(read)
define void @fill(ptr %p) {
entry:
  br label %loop
loop:
  %i = phi i32 [0, %entry], [%next, %body]
  %c = icmp ult i32 %i, 2
  br i1 %c, label %body, label %exit
body:
  %v = call i32 @unmodelled()
  store i32 %v, ptr %p
  %next = add i32 %i, 1
  br label %loop
exit:
  ret void
}
define i32 @main() {
  call void @fill(ptr @a)
  ret i32 0
}
)", "loop", 0, false, "fill");
  assert(extended.error.empty() && extended.out.size() == 1);
  assert(extended.sat(extended.out[0].next));
}

// Allocations and lifetime changes use the same header policy with known
// destinations and argument destinations.
void knownOnlyEffects() {
  const std::string declarations = R"(
@g = global i32 0
@a = global i32 0
declare ptr @malloc(i64)
declare void @free(ptr)
declare void @llvm.lifetime.start.p0(ptr captures(none))
declare void @llvm.lifetime.end.p0(ptr captures(none))
define i32 @read(ptr captures(none) %p) memory(argmem: read) {
  %v = load i32, ptr %p
  ret i32 %v
}
define void @fill(ptr captures(none) %p) {
entry:
  br label %loop
loop:
  %i = phi i32 [0, %entry], [%next, %body]
  %c = icmp ult i32 %i, 2
  br i1 %c, label %body, label %exit
body:
)";
  const std::string tail = R"(
  %next = add i32 %i, 1
  br label %loop
exit:
  ret void
}
define i32 @main() {
  call void @fill(ptr @a)
  ret i32 0
}
)";
  for (bool local : {false, true}) {
    std::string effect = local ? R"(
  %tmp = alloca i32
  call void @llvm.lifetime.start.p0(ptr %tmp)
  store i32 7, ptr %tmp
  %v = call i32 @read(ptr %tmp)
)" : R"(
  %heap = call ptr @malloc(i64 4)
  call void @free(ptr %heap)
)";
    std::string end = local ?
        "  call void @llvm.lifetime.end.p0(ptr %tmp)\n" : "";
    std::string value = local ? "%v" : "7";
    Run known(declarations + effect + "  store i32 " + value + ", ptr @g\n" + end + tail,
              "loop", 0, false, "fill");
    if (!known.error.empty())
      llvm::errs() << "known-only effect (local=" << local << "): " << known.error << '\n';
    assert(known.error.empty() && known.out.size() == 1);
    assert(known.sat(known.out[0].next));
    Run extended(declarations + effect + "  store i32 " + value + ", ptr %p\n" + end + tail,
                 "loop", 0, false, "fill");
    assert(extended.error.empty() && extended.out.size() == 1);
    assert(extended.sat(extended.out[0].next));
  }
}

void atomicCopy() {
  Run r(R"(
@a = global [4 x i8] zeroinitializer
@b = global [4 x i8] zeroinitializer
declare void @llvm.memcpy.element.unordered.atomic.p0.p0.i64(ptr, ptr, i64, i32 immarg)
define void @copy(ptr %p) {
entry:
  br label %loop
loop:
  %i = phi i32 [0, %entry], [%next, %body]
  %c = icmp ult i32 %i, 2
  br i1 %c, label %body, label %exit
body:
  call void @llvm.memcpy.element.unordered.atomic.p0.p0.i64(ptr align 1 %p, ptr align 1 @b, i64 4, i32 1)
  %next = add i32 %i, 1
  br label %loop
exit:
  ret void
}
define i32 @main() {
  call void @copy(ptr @a)
  ret i32 0
}
)", "loop", 0, false, "copy");
  assert(r.error.empty() && r.out.size() == 1);
}

void copiedInitialisationReset() {
  Run r(R"(
@a = global i32 0
declare void @__vereda_uninitialised(ptr captures(none)) memory(argmem: write)
define void @fill(ptr %p, ptr %src) {
entry:
  br label %loop
loop:
  %i = phi i32 [0, %entry], [%next, %body]
  %c = icmp ult i32 %i, 2
  br i1 %c, label %body, label %exit
body:
  %v = load i32, ptr %src
  store i32 %v, ptr %p
  %next = add i32 %i, 1
  br label %loop
exit:
  ret void
}
define i32 @main() {
  %src = alloca i32
  call void @__vereda_uninitialised(ptr %src)
  call void @fill(ptr @a, ptr %src)
  ret i32 0
}
)", "loop", 0, true, "fill");
  assert(r.error.empty() && r.out.size() == 1);
  // A copy from an uninitialised source can reset the destination's flags.
  Term a = r.mem->global(r.m->getNamedGlobal("a"));
  assert(r.sat(r.t->lnot(r.mem->isInitialised(r.out[0].preMem, a, 4))));
}

void escapingCalleeLocal() {
  Run r(R"(
@escaped = global ptr null
define void @step() {
  %local = alloca i32
  store ptr %local, ptr @escaped
  ret void
}
define i32 @main() {
entry:
  br label %loop
loop:
  %i = phi i32 [0, %entry], [%next, %body]
  %c = icmp ult i32 %i, 2
  br i1 %c, label %body, label %exit
body:
  call void @step()
  %next = add i32 %i, 1
  br label %loop
exit:
  ret i32 0
}
)", "loop");
  assert(r.error.empty() && r.out.size() == 1);
}

// Map each callee formal through all actuals, including a repeated helper
// and repeated invocations of the loop function with different bindings.
void mappedCallees() {
  Run r(R"(
@a = global [2 x i32] zeroinitializer
@b = global [2 x i32] zeroinitializer
@g = global i32 17
define void @step(ptr %p, ptr %q) {
  store i32 1, ptr %p
  store i32 2, ptr %q
  ret void
}
define void @forward(ptr %p, ptr %q) {
  call void @step(ptr %p, ptr %q)
  ret void
}
define void @fill(ptr %p, ptr %q) {
entry:
  br label %loop
loop:
  %i = phi i64 [0, %entry], [%next, %body]
  %c = icmp ult i64 %i, 2
  br i1 %c, label %body, label %exit
body:
  call void @forward(ptr %p, ptr %q)
  call void @step(ptr %q, ptr %p)
  %next = add i64 %i, 1
  br label %loop
exit:
  ret void
}
define i32 @main() {
  call void @fill(ptr @a, ptr @a)
  call void @fill(ptr @a, ptr @b)
  ret i32 0
}
)", "loop", 0, false, "fill");
  assert(r.error.empty() && r.out.size() == 2);
  for (unsigned i = 0; i < r.out.size(); ++i) {
    auto &tr = r.out[i];
    assert(r.sat(r.t->land(tr.next, r.t->eq(r.element(tr.preMem, "a", r.t->bv(1, 64)),
                                         r.t->bv(29, 32)))));
    Term b = r.element(tr.preMem, "b", r.t->bv(1, 64));
    if (i == 0) assert(r.valid(r.t->eq(b, r.t->bv(0, 32))));
    else assert(r.sat(r.t->land(tr.next, r.t->eq(b, r.t->bv(31, 32)))));
    assert(r.valid(r.t->implies(tr.next,
        r.t->eq(r.element(tr.postMem, "a", r.t->bv(0, 64)), r.t->bv(2, 32)))));
    Term g = r.mem->load(tr.postMem, r.mem->global(r.m->getNamedGlobal("g")),
                        llvm::Type::getInt32Ty(r.ctx));
    assert(r.valid(r.t->implies(tr.next, r.t->eq(g, r.t->bv(17, 32)))));
  }
}

void mappedNullable() {
  for (bool guarded : {false, true}) {
    std::string text = R"(
declare ptr @calloc(i64, i64)
define void @step(ptr %p) { store i32 0, ptr %p ret void }
define void @fill(ptr %p) {
entry:
)";
    text += guarded ? "  %ok = icmp ne ptr %p, null\n  br i1 %ok, label %loop, label %exit\n"
                    : "  br label %loop\n";
    Run r(text + R"(
loop:
  %i = phi i32 [0, %entry], [%next, %body]
  %c = icmp ult i32 %i, 2
  br i1 %c, label %body, label %exit
body:
  call void @step(ptr %p)
  %next = add i32 %i, 1
  br label %loop
exit:
  ret void
}
define i32 @main() {
  %p = call ptr @calloc(i64 2, i64 4)
  call void @fill(ptr %p)
  ret i32 0
}
)", "loop", 0, false, "fill");
    assert(r.error.empty() && r.out.size() == 1 && r.sat(r.out[0].next));
  }
}

// A callee scalar write uses the shared header initialisation policy.
void mappedKnownInitialisation() {
  Run r(R"(
@a = global i32 0
define void @copy(ptr %p, i32 %v) { store i32 %v, ptr %p ret void }
define i32 @main() {
entry:
  br label %loop
loop:
  %i = phi i32 [0, %entry], [%next, %body]
  %c = icmp ult i32 %i, 2
  br i1 %c, label %body, label %exit
body:
  call void @copy(ptr @a, i32 1)
  %next = add i32 %i, 1
  br label %loop
exit:
  ret i32 0
}
)", "loop", 0, true);
  assert(r.error.empty() && r.out.size() == 1);
}

void mappedConstantActuals() {
  for (const char *actual : {"null", "undef",
       "inttoptr (i64 4096 to ptr)",
       "getelementptr ([2 x i32], ptr @a, i64 0, i64 1)"}) {
    std::string text = R"(
@a = global [2 x i32] zeroinitializer
@g = global i32 17
define void @step(ptr %p) { store i32 1, ptr %p ret void }
define i32 @main() {
entry:
  br label %loop
loop:
  %i = phi i32 [0, %entry], [%next, %body]
  %c = icmp ult i32 %i, 2
  br i1 %c, label %body, label %exit
body:
  call void @step(ptr )";
    text += actual;
    Run r(text + R"()
  %next = add i32 %i, 1
  br label %loop
exit:
  ret i32 0
}
)", "loop");
    if (llvm::StringRef(actual).starts_with("getelementptr")) {
      assert(r.error.empty() && r.out.size() == 1);
      auto &tr = r.out[0];
      Term g = r.mem->load(tr.preMem, r.mem->global(r.m->getNamedGlobal("g")),
                           llvm::Type::getInt32Ty(r.ctx));
      assert(r.valid(r.t->eq(g, r.t->bv(17, 32))));
    } else assert(r.error.empty() && r.out.size() == 1);
  }
}

// Unknown phi leaves use arbitrary provenance rather than dropping an arm.
void pointerPhiUnknownSources() {
  const std::string head = R"(
@a = global [4 x i32] zeroinitializer
@pp = global ptr null
declare ptr @malloc(i64)
declare void @free(ptr)
define i32 @main() {
entry:
  %seed = call i32 @__VERIFIER_nondet_int()
  br label %loop
loop:
  %p = phi ptr [ @a, %entry ], [ %p1, %body ]
  %i = phi i32 [0, %entry], [%next, %body]
  %c = icmp ult i32 %i, %seed
  br i1 %c, label %body, label %exit
body:
  %choice = call i32 @__VERIFIER_nondet_int()
  %choose = icmp eq i32 %choice, 0
)";
  const std::string tail = R"(
  %next = add i32 %i, 1
  br label %loop
exit:
  %address = ptrtoint ptr %p to i32
  ret i32 %address
}
)";
  for (const char *source : {
         "  %bad = inttoptr i32 %i to ptr\n",
         "  %bad = load volatile ptr, ptr @pp\n",
         "  %bad = alloca i32\n",
         "  %bad = call ptr @malloc(i64 4)\n"}) {
    Run r(head + source + "  %p1 = select i1 %choose, ptr %p, ptr %bad\n" + tail, "loop");
    assert(r.error.empty() && r.out.size() == 1);
  }
  Run null(head + "  %p1 = select i1 %choose, ptr %p, ptr null\n" + tail, "loop");
  assert(null.error.empty() && null.out.size() == 1);
  // Null is a reachable object choice, including its zero-offset value.
  auto &tr = null.out[0];
  Term p = tr.pre[null.phi("p")];
  assert(null.sat(null.t->eq(p, null.mem->null())));
  Run freed(head + "  call void @free(ptr %p)\n"
                   "  %p1 = getelementptr i32, ptr %p, i32 1\n" + tail, "loop");
  assert(freed.error.empty() && freed.out.size() == 1);
}

// Fixed argument values retain invalid as well as null provenance. No
// dereference is needed to take an iteration or exit with either value.
void pointerPhiFixedArgument() {
  for (const char *actual : {"null", "inttoptr (i64 13 to ptr)"}) {
    std::string ir = R"(
define i64 @walk(ptr %root) noinline {
entry:
  br label %loop
loop:
  %p = phi ptr [%root, %entry], [%next, %body]
  %n = call i32 @__VERIFIER_nondet_int()
  %go = icmp ne i32 %n, 0
  br i1 %go, label %body, label %exit
body:
  %next = getelementptr i8, ptr %p, i64 1
  br label %loop
exit:
  %address = ptrtoint ptr %p to i64
  ret i64 %address
}
define i32 @main() {
entry:
  %result = call i64 @walk(ptr )";
    Run r(ir + actual + R"()
  %low = trunc i64 %result to i32
  ret i32 %low
}
)", "loop", 0, false, "walk");
    assert(r.error.empty() && r.out.size() == 1);
    Term pre = r.out[0].pre[r.phi("p")];
    Term original = r.mem->advance(r.mem->null(), r.t->bv(
        llvm::StringRef(actual) == "null" ? 0 : 13, 64));
    assert(r.sat(r.t->land(r.out[0].next, r.t->eq(pre, original))));
  }
}

// Lifetime havoc covers every pointer-root form, including escaped locals.
void pointerPhiSymbolicLifetime() {
  // Exercise ordinary and volatile escapes with fixed and symbolic roots.
  for (const char *escape : {"", "  store ptr %tmp, ptr @seed\n",
                             "  store volatile ptr %tmp, ptr @seed\n"})
    for (const char *root : {"%root", "@g", "%loaded", "%integer", "%selected"}) {
      Run r(std::string(R"(
@g = global [4 x i8] zeroinitializer
@seed = global ptr @g
declare void @llvm.lifetime.start.p0(ptr captures(none))
declare void @llvm.lifetime.end.p0(ptr captures(none))
define i32 @read(ptr captures(none) %p) memory(argmem: read) {
  %v = load i32, ptr %p
  ret i32 %v
}
define i64 @walk(ptr %root) noinline {
entry:
  %tmp = alloca i32
)") + escape + R"(
  %loaded = load volatile ptr, ptr @seed
  %bits = call i32 @__VERIFIER_nondet_int()
  %wide = zext i32 %bits to i64
  %integer = inttoptr i64 %wide to ptr
  %choose = icmp ne i32 %bits, 0
  %selected = select i1 %choose, ptr %root, ptr %loaded
  br label %loop
loop:
  %p = phi ptr [)" + root + R"(, %entry], [%next, %body]
  %n = call i32 @__VERIFIER_nondet_int()
  %go = icmp ne i32 %n, 0
  br i1 %go, label %body, label %exit
body:
  call void @llvm.lifetime.start.p0(ptr %tmp)
  %observed = load volatile i32, ptr %tmp
  %v = call i32 @read(ptr %tmp)
  call void @llvm.lifetime.end.p0(ptr %tmp)
  %next = getelementptr i8, ptr %p, i64 1
  br label %loop
exit:
  %address = ptrtoint ptr %p to i64
  ret i64 %address
}
define i32 @main() {
entry:
  %result = call i64 @walk(ptr @g)
  %low = trunc i64 %result to i32
  ret i32 %low
}
)", "loop", 0, false, "walk");
      assert(r.error.empty() && r.out.size() == 1);
    }
}

void nullableLinks() {
  const std::string head = R"(
@a = global ptr @b
@b = global ptr null
define i32 @main() {
entry:
  br label %loop
loop:
  %p = phi ptr [@a, %entry], [%next, %body]
  %done = icmp eq ptr %p, null
  br i1 %done, label %exit, label %body
body:
  %next = load ptr, ptr %p
)";
  const std::string tail = R"(
  br label %loop
exit:
  ret i32 0
}
)";
  Run r(head + tail, "loop");
  assert(r.error.empty() && r.out.size() == 1);
  auto &tr = r.out.front();
  Term pre = tr.pre[r.phi("p")], post = tr.post[r.phi("p")];
  Term a = r.mem->global(r.m->getNamedGlobal("a"));
  Term b = r.mem->global(r.m->getNamedGlobal("b"));
  Term done = r.t->eq(pre, r.mem->null());
  assert(r.sat(done) && r.valid(r.t->eq(tr.next, r.t->lnot(done))));
  Term first = r.t->land(r.t->eq(pre, a), r.t->eq(post, b));
  Term last = r.t->land(r.t->eq(pre, b), r.t->eq(post, r.mem->null()));
  assert(r.sat(first) && r.sat(last));
  // A loaded recurrence uses arbitrary provenance, including both links.
  assert(r.sat(r.t->land(tr.next, r.t->eq(pre, a))));

  // A later iteration could read a pointer to an allocation absent at entry.
  Run mutated(head + "  %fresh = alloca ptr\n"
                     "  store ptr %fresh, ptr @b\n" + tail, "loop");
  assert(mutated.error.empty() && mutated.out.size() == 1);
}

void pointerPhiUnion() {
  Run r(R"(
@a = global [4 x i32] zeroinitializer
@b = global [4 x i32] zeroinitializer
define i32 @main() {
entry:
  %n = call i32 @__VERIFIER_nondet_int()
  br label %loop
loop:
  %p = phi ptr [@a, %entry], [%p1, %body]
  %i = phi i32 [0, %entry], [%next, %body]
  %c = icmp ult i32 %i, %n
  br i1 %c, label %body, label %exit
body:
  %choice = call i32 @__VERIFIER_nondet_int()
  %choose = icmp eq i32 %choice, 0
  %p1 = select i1 %choose, ptr %p, ptr @b
  %next = add i32 %i, 1
  br label %loop
exit:
  %address = ptrtoint ptr %p to i32
  ret i32 %address
}
)", "loop");
  assert(r.error.empty() && r.out.size() == 1);
  Term pre = r.out[0].pre[r.phi("p")];
  Term a = r.mem->object(r.mem->global(r.m->getNamedGlobal("a")));
  Term b = r.mem->object(r.mem->global(r.m->getNamedGlobal("b")));
  Term object = r.mem->object(pre);
  assert(r.valid(r.t->lor(r.t->eq(object, a), r.t->eq(object, b))));
  Term pa = r.mem->global(r.m->getNamedGlobal("a"));
  Term pb = r.mem->global(r.m->getNamedGlobal("b"));
  assert(r.valid(r.t->lor(r.t->eq(pre, pa), r.t->eq(pre, pb))));
  assert(r.sat(r.t->eq(pre, pa)) && r.sat(r.t->eq(pre, pb)));
  assert(!r.sat(r.t->eq(r.mem->offset(pre), r.t->bv(4096, 64))));
}

// Header havoc allows initialisation to change when scalar bytes are copied.
void pointerPhiInitialisation() {
  const std::string head = R"(
@a = global [4 x i32] zeroinitializer
@g = global i32 0
define i32 @main() {
entry:
  %src = alloca i32
  %n = call i32 @__VERIFIER_nondet_int()
  br label %loop
loop:
  %p = phi ptr [@a, %entry], [%p1, %body]
  %i = phi i32 [0, %entry], [%next, %body]
  %c = icmp ult i32 %i, %n
  br i1 %c, label %body, label %exit
body:
)";
  const std::string tail = R"(
  %p1 = getelementptr i32, ptr %p, i32 1
  %next = add i32 %i, 1
  br label %loop
exit:
  %result = load i32, ptr %p
  ret i32 %result
}
)";
  Run copied(head + "  %v = load i32, ptr %src\n  store i32 %v, ptr @g\n" + tail,
             "loop", 0, true);
  assert(copied.error.empty() && copied.out.size() == 1);
  Run constant(head + "  store i32 7, ptr @g\n" + tail, "loop", 0, true);
  if (!constant.error.empty())
    llvm::errs() << "pointer phi constant store: " << constant.error << '\n';
  assert(constant.error.empty() && constant.out.size() == 1);
  assert(constant.sat(constant.out[0].next));
}

// A load in the body reads a slot that no iteration can change. Only its
// scalar destination is havocked; unrelated data and the pointer survive.
void loadedSlot() {
  for (bool uninit : {false, true}) {
    Run r(R"(
@a = global i32 7
@g = global i32 17
@slot = global ptr @a
define i32 @main() {
entry:
  br label %loop
loop:
  %i = phi i32 [0, %entry], [%next, %body]
  %c = icmp ult i32 %i, 2
  br i1 %c, label %body, label %exit
body:
  %p = load ptr, ptr @slot
  store i32 9, ptr %p
  %next = add i32 %i, 1
  br label %loop
exit:
  ret i32 0
}
)", "loop", 0, uninit);
    if (!r.error.empty())
      llvm::errs() << r.error << "\n";
    assert(r.error.empty() && r.out.size() == 1);
    auto &tr = r.out[0];
    auto *i32 = llvm::Type::getInt32Ty(r.ctx);
    Term a = r.mem->global(r.m->getNamedGlobal("a"));
    Term g = r.mem->global(r.m->getNamedGlobal("g"));
    Term slot = r.mem->global(r.m->getNamedGlobal("slot"));
    Term pre = r.mem->load(tr.preMem, a, i32);
    assert(r.sat(r.t->eq(pre, r.t->bv(123, 32))));
    assert(r.valid(r.t->eq(r.mem->load(tr.postMem, a, i32), r.t->bv(9, 32))));
    assert(r.valid(r.t->eq(r.mem->load(tr.preMem, g, i32), r.t->bv(17, 32))));
    assert(r.valid(r.t->eq(r.mem->load(tr.preMem, slot,
                                     llvm::PointerType::get(r.ctx, 0)), a)));
    if (uninit) {
      assert(r.valid(r.mem->isInitialised(tr.preMem, g, 4)));
      assert(r.valid(r.mem->isInitialised(tr.preMem, slot, 8)));
      // Written bytes use arbitrary init flags in the shared header state.
      Term init = r.mem->isInitialised(tr.preMem, a, 4);
      assert(r.sat(init) && r.sat(r.t->lnot(init)));
    }
  }
}

static void rankingGuardDependencies() {
  // Parse directly so preparation cannot fold away the dependency being
  // audited. Division by two is total. A zero divisor or INT_MIN
  // divided by minus one can make the guard undefined.
  struct Case {
    const char *expression;
    bool total;
  };
  for (auto [expression, total] : {
           Case{"add i32 %step, 0", true},
           Case{"select i1 undef, i32 %step, i32 1", false},
           Case{"select i1 poison, i32 %step, i32 1", false},
           Case{"sdiv i32 %step, 2", true},
           Case{"sdiv i32 %step, 0", false},
           Case{"sdiv i32 %step, -1", false}}) {
    llvm::LLVMContext ctx;
    llvm::SMDiagnostic error;
    std::string source = std::string(Header) + R"(
define void @main(i32 %count, i32 %x, i32 %step) {
entry: br label %prefix
prefix:
  %n = phi i32 [ %count, %entry ], [ %dec, %body ]
  %more = icmp ugt i32 %n, 0
  br i1 %more, label %body, label %guard
body:
  %dec = sub i32 %n, 1
  br label %prefix
guard:
  %y = )" + expression + R"(
  %positive = icmp sge i32 %y, 1
  br i1 %positive, label %loop, label %done
loop:
  %i = phi i32 [ %x, %guard ], [ %next, %back ]
  %go = icmp sge i32 %i, 0
  br i1 %go, label %back, label %done
back:
  %next = sub i32 %i, %y
  br label %loop
done: ret void
})";
    auto m = llvm::parseAssemblyString(source, error, ctx);
    assert(m);
    llvm::Function &f = *m->getFunction("main");
    llvm::DominatorTree dt(f);
    llvm::LoopInfo li(dt);
    llvm::Loop *target = nullptr;
    for (llvm::BasicBlock &block : f)
      if (block.getName() == "loop")
        target = li.getLoopFor(&block);
    assert(target);
    auto created = solver::create(camada::SolverKind::Bitwuzla, true);
    assert(created);
    auto &s = **created;
    encode::Terms t(s);
    memory::Memory mem(t, m->getDataLayout());
    encode::Encoder enc(t, mem);
    walker::Options opts;
    auto query = [&](encode::Terms &terms) {
      return [&](Term bad, llvm::ArrayRef<Term> watch, std::vector<llvm::APInt> &values) {
        auto answer = s.checkSatAssuming({terms.solverTerm(bad)});
        if (answer == camada::CheckResult::SAT) {
          solver::Model model(s, terms);
          for (Term term : watch) {
            const auto *value = model.value(term);
            assert(value);
            values.push_back(*value);
          }
        }
        return answer == camada::CheckResult::UNSAT;
      };
    };
    bool ranked = walker::ranking(*target, opts, enc, mem, query(t));
    assert(ranked == total);
    llvm::TargetLibraryInfoImpl tli(m->getTargetTriple());
    analysis::Loops loops(f, dt, li, tli, {}, false);
    walker::RankingAnalysis shared(f, dt, li, loops);
    for (unsigned repeat = 0; repeat != 2; ++repeat) {
      s.push();
      {
        encode::Terms terms(s);
        memory::Memory memory(terms, m->getDataLayout());
        encode::Encoder encoder(terms, memory);
        bool reused = walker::ranking(*target, opts, encoder, memory, query(terms), &shared);
        assert(reused == ranked);
        assert(!encoder.outsideInputs);
      }
      s.pop();
    }
  }
}

// A transition can ask for SCEV inputs that no loop operand names. Every
// outside integer read must get one stable unconstrained root; an inside
// instruction must still be executed, rather than silently made arbitrary.
void lazyOutsideReads() {
  llvm::LLVMContext ctx;
  llvm::SMDiagnostic diagnostic;
  auto m = llvm::parseAssemblyString(std::string(Header) + R"(
define void @f(i32 %arg) {
entry:
  %unused = add i32 %arg, 7
  br label %loop
loop:
  %i = phi i32 [ 0, %entry ], [ %next, %loop ]
  %next = add i32 %i, 1
  %more = icmp ult i32 %next, 10
  br i1 %more, label %loop, label %exit
exit: ret void
})", diagnostic, ctx);
  assert(m);
  auto &f = *m->getFunction("f");
  llvm::DominatorTree dt(f);
  llvm::LoopInfo li(dt);
  auto *loop = li.getTopLevelLoops().front();
  auto created = solver::create(camada::SolverKind::Bitwuzla, true);
  assert(created);
  auto &solver = **created;
  encode::Terms terms(solver);
  memory::Memory mem(terms, m->getDataLayout());
  encode::Encoder enc(terms, mem);
  auto *outside = &f.getEntryBlock().front();
  enc.bind(outside, terms.bv(99, 32));
  enc.bind(f.getArg(0), terms.bv(92, 32));
  encode::Encoder::OutsideInputs inputs(*loop);
  enc.outsideInputs = &inputs;
  auto mark = enc.markBindings();
  Term root = enc.bound(outside), arg = enc.bound(f.getArg(0));
  assert(root && arg);
  assert(!enc.bound(&loop->getHeader()->front()));
  enc.restoreBindings(mark);
  assert(solver.checkSatAssuming({terms.solverTerm(terms.lnot(terms.eq(root, terms.bv(99, 32))))})
         == camada::CheckResult::SAT);
  assert(solver.checkSatAssuming({terms.solverTerm(terms.lnot(terms.eq(arg, terms.bv(92, 32))))})
         == camada::CheckResult::SAT);
  assert(root == enc.value(outside) && arg == enc.value(f.getArg(0)));
  // Binding an outside definition does not assume it executed: it may be an
  // enclosing phi on re-entry. Only explicit expansion establishes identities.
  assert(solver.checkSatAssuming({terms.solverTerm(terms.lnot(
      terms.eq(root, terms.add(arg, terms.bv(7, 32)))))}) == camada::CheckResult::SAT);
  enc.encode(*outside);
  assert(solver.checkSatAssuming({terms.solverTerm(terms.lnot(
      terms.eq(enc.value(outside), terms.add(arg, terms.bv(7, 32)))))}) == camada::CheckResult::UNSAT);
  bool refused = false;
  try {
    enc.value(&loop->getHeader()->front());
  } catch (const Unsupported &) {
    refused = true;
  }
  assert(refused);
}

// Preserve bytes between a stable heap pointer slot and a fixed write range.
// A one-byte overlap must invalidate the complete plan before any havoc.
void heapHeaderRanges() {
  for (unsigned offset : {12u, 7u}) {
    Run r(std::string(R"(
@owner = global ptr null
@target = global i32 19
declare ptr @malloc(i64)
define i32 @main() {
entry:
  %heap = call ptr @malloc(i64 16)
  %ok = icmp ne ptr %heap, null
  br i1 %ok, label %init, label %exit
init:
  store ptr %heap, ptr @owner
  store ptr @target, ptr %heap
  %keep = getelementptr i8, ptr %heap, i64 8
  store i32 17, ptr %keep
  br label %loop
loop:
  %i = phi i32 [0, %init], [%next, %body]
  %c = icmp ult i32 %i, 100
  br i1 %c, label %body, label %exit
body:
  %p = load ptr, ptr %heap
  store i32 %i, ptr %p
  %dest = getelementptr i8, ptr %heap, i64 )") + std::to_string(offset) + R"(
  store i8 1, ptr %dest
  %next = add i32 %i, 1
  br label %loop
exit:
  ret i32 0
}
)", "loop");
    assert(r.error.empty() && r.out.size() == 1);
    auto &tr = r.out.front();
    auto *ptrTy = llvm::PointerType::get(r.ctx, 0);
    auto *i32 = llvm::Type::getInt32Ty(r.ctx);
    auto &t = *r.t;
    Term heap = r.mem->load(tr.preMem, r.mem->global(r.m->getNamedGlobal("owner")), ptrTy);
    Term target = r.mem->global(r.m->getNamedGlobal("target"));
    Term keep = r.mem->advance(heap, t.bv(8, 64));
    Term pointer = r.mem->load(tr.preMem, heap, ptrTy);
    if (offset == 12) {
      assert(r.valid(t.implies(tr.next, t.eq(pointer, target))));
      for (auto state : {tr.preMem, tr.postMem})
        assert(r.valid(t.implies(tr.next,
            t.eq(r.mem->load(state, keep, i32), t.bv(17, 32)))));
      // Indirect destinations are still arbitrary before the checked visit.
      assert(r.sat(t.land(tr.next, t.eq(r.mem->load(tr.preMem, target, i32), t.bv(99, 32)))));
    } else {
      // An overlapping byte can change the next indirect destination.
      assert(r.sat(t.land(tr.next, t.lnot(t.eq(pointer, target)))));
    }
  }
}

int main() {
  heapHeaderRanges();
  lazyOutsideReads();
  rankingGuardDependencies();
  pointerPhiInitialisation();
  pointerPhiUnknownSources();
  pointerPhiFixedArgument();
  pointerPhiSymbolicLifetime();
  nullableLinks();
  pointerPhiUnion();
  loadedSlot();
  mappedConstantActuals();
  mappedCallees();
  mappedNullable();
  mappedKnownInitialisation();
  scalars();
  array();
  call();
  nested();
  headerEffects();
  uninit();
  pointerArgument();
  pointerUninit();
  privateCalleeLocal();
  extendedCalleeLocal();
  atomicCopy();
  readonlyDeclaration();
  knownOnlyEffects();
  copiedInitialisationReset();
  escapingCalleeLocal();
}
