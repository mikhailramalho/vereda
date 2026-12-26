// Callee destinations resolve through every actual edge without using a
// foreign frame's SSA bindings; newly mapped known roots retain strictness.
#undef NDEBUG
#include "analysis/writes.h"
#include "analysis/andersen.h"
#include "util/unsupported.h"
#include <llvm/AsmParser/Parser.h>
#include <llvm/IR/Constants.h>
#include <llvm/IR/Dominators.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/Module.h>
#include <llvm/IR/Verifier.h>
#include <llvm/Support/SourceMgr.h>
#include <llvm/Support/raw_ostream.h>
#include <cassert>
#include <string>

using namespace llvm;
using vereda::analysis::headerWrites;

template <auto analyze = vereda::analysis::loopWrites, typename Check>
static void inspect(const std::string &definitions, const std::string &body,
                    Check check,
                    const std::string &signature = "ptr %p, ptr %q",
                    const std::string &entry = "") {
  LLVMContext ctx;
  SMDiagnostic diagnostic;
  auto m = parseAssemblyString(R"(
target datalayout = "e-p:64:64-p1:64:64"
@g = global i32 0
)" + definitions + "\ndefine void @owner(" + signature + ") {\nentry:\n" + entry + R"(
  br label %loop
loop:
  %i = phi i32 [0, %entry], [%next, %body]
  %loop.more = icmp ult i32 %i, 3
  br i1 %loop.more, label %body, label %exit
body:
)" + body + R"(
  %next = add i32 %i, 1
  br label %loop
exit:
  ret void
}
)", diagnostic, ctx);
  if (!m) diagnostic.print("loop_callee_writes", errs());
  assert(m && !verifyModule(*m, &errs()));
  Function &owner = *m->getFunction("owner");
  DominatorTree dt(owner);
  LoopInfo li(dt);
  assert(!li.empty());
  auto writes = analyze(**li.begin());
  check(writes, owner, *m);
}

static void rejects(const std::string &defs, const std::string &body,
                    StringRef reason, const std::string &signature = "ptr %p, ptr %q",
                    const std::string &entry = "") {
  bool rejected = false;
  try { inspect(defs, body, [](auto &, auto &, auto &) {}, signature, entry); }
  catch (const vereda::Unsupported &e) { rejected = StringRef(e.what()).contains(reason); }
  assert(rejected);
}

static const std::string Step = R"(
define void @step(ptr captures(none) %p) {
  store i32 1, ptr %p
  ret void
}
)";

int main() {
  // The second caller of leaf is discovered after its body. Every
  // destination must include both actuals, even without a points-to graph.
  inspect(R"(
    @other = global i32 0
    declare void @llvm.memset.p0.i64(ptr, i8, i64, i1 immarg)
    define void @leaf(ptr %slot) {
      %old = atomicrmw add ptr %slot, i32 1 monotonic
      %pair = cmpxchg ptr %slot, i32 1, i32 2 monotonic monotonic
      call void @llvm.memset.p0.i64(ptr %slot, i8 0, i64 4, i1 false)
      store volatile i32 3, ptr %slot
      ret void
    }
    define void @wrapper(ptr %slot) {
      call void @leaf(ptr %slot)
      ret void
    }
  )", R"(
    call void @wrapper(ptr @other)
    call void @leaf(ptr @g)
  )", [](auto &w, auto &owner, auto &m) {
    assert(!w.directStoresOnly && w.usesMappedRoots && w.stores.size() == 1);
    DominatorTree dt(owner);
    LoopInfo li(dt);
    const Loop &loop = **li.begin();
    auto accesses = vereda::analysis::headerAccesses(loop);
    assert(accesses.size() == 1 && accesses.front() == w.stores.front());
    vereda::analysis::PointsTo pt(owner);
    auto plain = headerWrites(loop);
    auto refined = vereda::analysis::headerWritesWithPointsTo(loop, &pt);
    assert(!plain.unknown && !refined.unknown);
    for (auto name : {"g", "other"}) {
      auto *global = m.getNamedGlobal(name);
      assert(w.objects.contains(global));
      assert(plain.roots.contains(global) && refined.roots.contains(global));
    }
  });
  // A second unresolved destination cannot be dropped in favour of
  // the first known one when no points-to information is available.
  inspect<headerWrites>(Step + "declare ptr @opaque()", R"(
    call void @step(ptr @g)
    %unknown = call ptr @opaque()
    call void @step(ptr %unknown)
  )", [](auto &w, auto &, auto &) { assert(w.unknown); });

  const std::string assign = R"(
    @slots = global [2 x ptr] zeroinitializer
    define void @assign(ptr %dest) {
      store ptr @g, ptr %dest
      ret void
    }
  )";
  inspect<headerWrites>(assign, R"(
    call void @assign(ptr @slots)
    call void @assign(ptr getelementptr (ptr, ptr @slots, i64 1))
  )", [](auto &w, auto &, Module &m) {
    assert(!w.unknown && w.roots.empty() && w.assignments.size() == 2);
    for (auto a : w.assignments)
      assert(a.base == m.getNamedGlobal("slots") && a.value == m.getNamedGlobal("g"));
    assert(w.assignments[0].offset + w.assignments[1].offset == 8);
  });
  // The worklist visits the global before the unresolved owner argument.
  inspect<headerWrites>(assign, R"(
    call void @assign(ptr %p)
    call void @assign(ptr @slots)
  )", [](auto &w, Function &f, Module &m) {
    assert(w.assignments.empty() && w.roots.contains(f.getArg(0)) &&
           w.roots.contains(m.getNamedGlobal("slots")));
  });
  inspect("declare i32 @external()", "%ignored = call i32 @external()",
          [](auto &w, auto &, auto &) {
    assert(w.externalEffects && !w.directStoresOnly && w.objects.empty());
  });
  inspect("declare i32 @external(ptr) memory(read)",
          "%ignored = call i32 @external(ptr %p)", [](auto &w, auto &, auto &) {
    assert(!w.externalEffects && w.objects.empty() && w.pointerRoots.empty());
  });
  inspect("declare i32 @external(ptr)", "%ignored = call i32 @external(ptr null)",
          [](auto &w, auto &, auto &) { assert(w.externalEffects); });
  inspect("declare i32 @external(ptr)", "%ignored = call i32 @external(ptr %p)",
          [](auto &w, auto &, auto &) {
    assert(w.externalEffects && !w.pointerRoots.empty());
  });
  inspect<headerWrites>("declare void @external()", R"(call void @external()
    %address = ptrtoint ptr %p to i32
    %offset = add i32 %address, 1
    store i32 %offset, ptr @g)", [](auto &w, auto &, auto &) {
    assert(w.external && w.addsEdges);
  });
  const std::string scalarForwarding = R"(
  declare i32 @__VERIFIER_nondet_int()
  declare void @external()
  define void @record(i32 %value) {
    store i32 %value, ptr @g
    ret void
  }
  define void @forward(i32 %value) {
    call void @record(i32 %value)
    ret void
  })";
  inspect<headerWrites>(scalarForwarding, R"(
    %fresh = call i32 @__VERIFIER_nondet_int()
    %masked = and i32 %fresh, 1
    call void @forward(i32 %masked)
    call void @record(i32 0)
    call void @external())", [](auto &w, auto &, auto &) {
    assert(w.external && !w.addsEdges);
  });
  // Every site matters, including one reached after a proved scalar site.
  for (const std::string &value : {
           std::string("%value = ptrtoint ptr %p to i32"),
           std::string("%value = load i32, ptr %p")})
    inspect<headerWrites>(scalarForwarding, R"(
      call void @forward(i32 0)
      )" + value + R"(
      call void @forward(i32 %value)
      call void @external())", [](auto &w, auto &, auto &) {
      assert(w.external && w.addsEdges);
    });
  inspect<headerWrites>(scalarForwarding, R"(
    call void @forward(i32 %value)
    call void @external())", [](auto &w, auto &, auto &) {
    assert(w.external && w.addsEdges);
  }, "i32 %value");
  const std::string identity = R"(
    define i32 @identity(i32 %x) {
      ret i32 %x
    })";
  inspect<headerWrites>(identity + R"(
    declare i32 @__vereda_unknown_target.1(ptr)
  )", R"(
    %fresh = call i32 @__vereda_unknown_target.1(ptr %p)
    %value = call i32 @identity(i32 %fresh)
    store i32 %value, ptr @g)", [](auto &w, auto &owner, auto &) {
    // The walker can bind the owner's formal directly at the header.
    assert(w.external && !w.unknown && !w.addsEdges);
    assert(w.arguments.size() == 1 && w.arguments.front().base == owner.getArg(0));
    assert(w.arguments.front().offsets.empty());
  });
  inspect<headerWrites>(R"(
    declare void @__vereda_unknown_target(ptr)
    define void @forward(ptr %input) {
      %field = getelementptr i8, ptr %input, i64 8
      %next = load ptr, ptr %field
      %slot = getelementptr i8, ptr %next, i64 16
      %arg = load ptr, ptr %slot
      call void @__vereda_unknown_target(ptr %arg)
      ret void
    })", R"(
    %which = icmp eq i32 %i, 0
    %base = select i1 %which, ptr %p, ptr %q
    call void @forward(ptr %base))", [](auto &w, auto &owner, auto &) {
    assert(w.external && !w.unknown && w.arguments.size() == 2);
    assert(w.arguments.front().base != w.arguments.back().base);
    for (const auto &path : w.arguments) {
      assert(path.base == owner.getArg(0) || path.base == owner.getArg(1));
      assert((path.offsets == SmallVector<uint64_t, 2>{16, 8}));
    }
  });
  // One pointer-derived return is enough, even after a constant return.
  inspect<headerWrites>(R"(
    declare void @external()
    define i32 @choose(i1 %cond, ptr %p) {
      br i1 %cond, label %plain, label %address
    plain:
      ret i32 1
    address:
      %bits = ptrtoint ptr %p to i32
      ret i32 %bits
    })", R"(
    %value = call i32 @choose(i1 %cond, ptr %p)
    store i32 %value, ptr @g
    call void @external())", [](auto &w, auto &, auto &) {
    assert(w.external && w.addsEdges);
  }, "i1 %cond, ptr %p");
  // The entry call is outside the set of scanned actuals.
  inspect<headerWrites>(identity + "\ndeclare void @external()", R"(
    %unused = call i32 @identity(i32 0)
    store i32 %value, ptr @g
    call void @external())", [](auto &w, auto &, auto &) {
    assert(w.external && w.addsEdges);
  }, "ptr %p", R"(
    %bits = ptrtoint ptr %p to i32
    %value = call i32 @identity(i32 %bits))");
  // A scalar result from an ordinary call has not been proved provenance-free.
  inspect<headerWrites>(scalarForwarding + "\ndeclare i32 @ordinary()", R"(
    %value = call i32 @ordinary()
    call void @forward(i32 %value)
    call void @external())", [](auto &w, auto &, auto &) {
    assert(w.external && w.addsEdges);
  });
  inspect<headerWrites>(R"(
    declare float @__VERIFIER_nondet_float()
    declare void @external()
    @scalar_float = global float 0.0
  )", R"(
    %value = call float @__VERIFIER_nondet_float()
    store float %value, ptr @scalar_float
    call void @external())", [](auto &w, auto &, auto &) {
    assert(w.external && !w.addsEdges);
  });
  inspect<headerWrites>(R"(
    declare void @external()
    define i32 @__VERIFIER_nondet_defined(ptr %p) {
      %bits = ptrtoint ptr %p to i32
      ret i32 %bits
    }
  )", R"(
    %value = call i32 @__VERIFIER_nondet_defined(ptr %p)
    store i32 %value, ptr @g
    call void @external())", [](auto &w, auto &, auto &) {
    assert(w.external && w.addsEdges);
  });
  inspect<headerWrites>(R"(
    declare void @external()
    @bits = global double 0.0
  )", R"(
    %address = ptrtoint ptr %p to i64
    %value = bitcast i64 %address to double
    store double %value, ptr @bits
    call void @external())", [](auto &w, auto &, auto &) {
    assert(w.external && w.addsEdges);
  });
  // Allocation is excluded even when its declaration promises no memory writes.
  inspect("declare ptr @malloc(i64) memory(none)",
          "%allocated = call ptr @malloc(i64 4)", [](auto &, auto &, auto &m) {
    auto *call = cast<CallBase>(*m.getFunction("malloc")->user_begin());
    assert(!vereda::analysis::inductionExternal(*call));
  });
  const std::string integerLocal = R"(
  define void @integer_local(ptr %dst, i64 %index) {
    %local = alloca [4 x i8]
    %start = getelementptr [4 x i8], ptr %local, i64 0, i64 1
    %addr = ptrtoint ptr %start to i64
    %base = sub i64 %addr, 1
    %bounded = and i64 %index, 3
    %offset = add i64 %bounded, %base
    %recovered = inttoptr i64 %offset to ptr
    store i8 1, ptr %recovered
    store i8 2, ptr %dst
    ret void
  })";
  inspect(integerLocal, "call void @integer_local(ptr %p, i64 3)",
          [](auto &w, auto &owner, auto &m) {
    assert(w.usesMappedRoots && w.objects.empty());
    assert(w.pointerRoots.size() == 1 && w.pointerRoots.contains(owner.getArg(0)));
    auto &f = *m.getFunction("integer_local");
    auto *a = cast<AllocaInst>(&f.getEntryBlock().front());
    assert(vereda::analysis::framePrivateLocal(a));
    for (const auto &i : f.getEntryBlock())
      if (isa<IntToPtrInst>(i))
        assert(vereda::analysis::frameLocalAddress(&i) == a);
  });
  // A bounded conversion cannot excuse the integer escaping by another use.
  std::string escaped = integerLocal;
  escaped.insert(escaped.find("    ret void"), "    store i64 %addr, ptr @g\n");
  rejects(escaped, "call void @integer_local(ptr %p, i64 3)", "allocation in its body");
  // The private-local capture proof cannot bound an unmasked formal index.
  std::string unbounded = integerLocal;
  unbounded.replace(unbounded.find("and i64 %index, 3"),
                    std::string("and i64 %index, 3").size(), "add i64 %index, 0");
  rejects(unbounded, "call void @integer_local(ptr %p, i64 3)", "allocation in its body");
  const std::string fixed = R"(
  @bytes = global [8 x i8] zeroinitializer
  define void @fixed() {
    %base = ptrtoint ptr @bytes to i64
    %offset = add i64 %base, 3
    %pointer = inttoptr i64 %offset to ptr
    store i8 1, ptr %pointer
    ret void
  })";
  inspect(fixed, "call void @fixed()", [](auto &w, auto &, auto &m) {
    assert(w.usesMappedRoots && w.pointerRoots.empty());
    assert(w.objects.size() == 1 && w.objects.contains(m.getGlobalVariable("bytes")));
  });
  std::string outside = fixed;
  outside.replace(outside.find("%base, 3"), 8, "%base, 9");
  rejects(outside, "call void @fixed()", "foreign callee pointer");
  // Returning in range cannot excuse an earlier out-of-object integer sum.
  outside.replace(outside.find("%pointer ="), 10,
                  "%back = sub i64 %offset, 8\n    %pointer =");
  outside.replace(outside.find("inttoptr i64 %offset"), 20, "inttoptr i64 %back");
  rejects(outside, "call void @fixed()", "foreign callee pointer");
  std::string truncated = fixed;
  truncated.insert(truncated.find("    %pointer ="),
                   "    %short = trunc i64 %offset to i32\n"
                   "    %wide = zext i32 %short to i64\n");
  truncated.replace(truncated.find("inttoptr i64 %offset"), 20, "inttoptr i64 %wide");
  rejects(truncated, "call void @fixed()", "foreign callee pointer");
  inspect(Step, "call void @step(ptr %p)\ncall void @step(ptr %q)",
          [](auto &w, auto &f, auto &) {
    assert(w.usesMappedRoots && w.objects.empty());
    assert(w.pointerRoots.size() == 2 && w.pointerRoots.contains(f.getArg(0)) &&
           w.pointerRoots.contains(f.getArg(1)));
  });
  inspect(R"(define void @two(ptr %p, ptr %q) {
    store i32 1, ptr %p
    store i32 2, ptr %q
    ret void
  })", "call void @two(ptr %p, ptr %p)", [](auto &w, auto &f, auto &) {
    assert(w.usesMappedRoots && w.pointerRoots.size() == 1 &&
           w.pointerRoots.contains(f.getArg(0)));
  });
  inspect(Step + R"(define void @forward(ptr %p) {
    call void @step(ptr %p)
    ret void
  })", R"(%choose = icmp eq ptr %p, %q
    %selected = select i1 %choose, ptr %p, ptr %q
    call void @forward(ptr %selected))", [](auto &w, auto &f, auto &) {
    assert(w.usesMappedRoots && w.pointerRoots.size() == 2 &&
           w.pointerRoots.contains(f.getArg(0)) && w.pointerRoots.contains(f.getArg(1)));
  });
  inspect(Step, "call void @step(ptr @g)\ncall void @step(ptr %local)",
          [](auto &w, auto &, auto &m) {
    assert(w.usesMappedRoots && w.pointerRoots.empty() && w.objects.size() == 2 &&
           w.objects.contains(m.getNamedGlobal("g")));
  }, "ptr %p, ptr %q", "%local = alloca i32\n");
  rejects(Step + "declare ptr @malloc(i64)",
          "call void @step(ptr @g)\n%x = call ptr @malloc(i64 4)", "allocation or lifetime");
  inspect(R"(define void @copy(ptr %p, i32 %v) {
    store i32 %v, ptr %p
    ret void
  })", "call void @copy(ptr @g, i32 1)", [](auto &w, auto &, auto &) {
    assert(w.usesMappedRoots && w.pointerRoots.empty());
  });
  inspect(Step + R"(define void @private(ptr %p) {
    %local = alloca i32
    %c = icmp eq ptr %p, null
    %dst = select i1 %c, ptr %local, ptr %p
    call void @step(ptr %dst)
    ret void
  })", "call void @private(ptr %p)", [](auto &w, auto &f, auto &) {
    assert(w.usesMappedRoots && w.pointerRoots.size() == 1 &&
           w.pointerRoots.contains(f.getArg(0)));
  });
  rejects(Step + R"(define ptr @captured() {
    %local = alloca i32
    call void @step(ptr %local)
    ret ptr %local
  })", "%ignored = call ptr @captured()", "allocation in its body");
  rejects(Step + R"(define void @loaded(ptr %slot) {
    %v = load ptr, ptr %slot
    call void @step(ptr %v)
    ret void
  })", "call void @loaded(ptr %p)", "foreign callee pointer");
  rejects(Step + R"(define void @frozen(ptr %slot) {
    %loaded = load ptr, ptr %slot
    %v = freeze ptr %loaded
    call void @step(ptr %v)
    ret void
  })", "call void @frozen(ptr %p)", "foreign instruction");
  const std::string Identity = "define ptr @identity(ptr %p) { ret ptr %p }\n";
  rejects(Step + Identity + R"(define void @returned(ptr %p) {
    %v = call ptr @identity(ptr %p)
    call void @step(ptr %v)
    ret void
  })", "call void @returned(ptr %p)", "foreign instruction");
  const std::string merged = Step + R"(define void @merged(ptr %p, ptr %q) {
    %c = icmp eq ptr %p, null
    br i1 %c, label %left, label %right
  left:
    br label %join
  right:
    br label %join
  join:
    %v = phi ptr [%p, %left], [%q, %right]
    call void @step(ptr %v)
    ret void
  })";
  inspect(merged, "call void @merged(ptr @g, ptr %local)",
          [](auto &w, auto &, auto &m) {
    assert(w.usesMappedRoots && w.pointerRoots.empty() && w.objects.size() == 2);
    assert(w.objects.contains(m.getGlobalVariable("g")));
  }, "ptr %p, ptr %q", "%local = alloca i32\n");
  // The slot changes after the saved load, before the header. Re-reading
  // it there would cover @g while the actual write still targets %saved.
  rejects(merged + "\n@saved_target = global i32 0\n@slot = global ptr @saved_target\n",
          "call void @merged(ptr %saved, ptr @g)", "foreign callee pointer",
          "ptr %p, ptr %q", "%saved = load ptr, ptr @slot\nstore ptr @g, ptr @slot\n");
  // One unexplained incoming arm invalidates the entire phi proof.
  rejects(merged, "call void @merged(ptr @g, ptr %q)", "foreign callee pointer");
  rejects(Step + R"(define void @cycle(i1 %more) {
  entry:
    br label %loop
  loop:
    %v = phi ptr [@g, %entry], [%v, %loop]
    call void @step(ptr %v)
    br i1 %more, label %loop, label %exit
  exit:
    ret void
  })", "call void @cycle(i1 false)", "foreign callee pointer");
  // Both the table and the index can differ across calls. A partial
  // answer for just the bounded call must never reach the walker.
  const auto indexed = Step + R"(
  @left = global [2 x ptr] zeroinitializer
  @right = global [3 x ptr] zeroinitializer
  define void @indexed(ptr %p, i32 %idx) {
    %addr = getelementptr ptr, ptr %p, i32 %idx
    %dest = load ptr, ptr %addr
    call void @step(ptr %dest)
    ret void
  })";
  std::string firstCall = "%a = and i32 %i, 1\ncall void @indexed(ptr @left, i32 %a)\n";
  inspect(indexed, firstCall + "%b = urem i32 %i, 3\ncall void @indexed(ptr @right, i32 %b)",
          [](auto &w, auto &, auto &m) {
    assert(w.pointerSlots.size() == 5);
    for (unsigned i = 0; i < 5; ++i) {
      const auto &slot = w.pointerSlots[i];
      assert(slot.object == m.getGlobalVariable(i < 2 ? "left" : "right"));
      assert(slot.offset == (i < 2 ? i : i - 2) * 8);
    }
  });
  rejects(indexed, firstCall + "call void @indexed(ptr @right, i32 %i)",
          "foreign callee pointer");
  rejects(indexed, firstCall + "call void @indexed(ptr null, i32 %a)",
          "foreign callee pointer");
  inspect(Step + R"(
  @slot = global { i32, ptr } zeroinitializer
  @other = global { i32, ptr } zeroinitializer
  define void @loaded_slots(ptr %p) {
    %field = getelementptr { i32, ptr }, ptr %p, i64 0, i32 1
    %v = load ptr, ptr %field
    call void @step(ptr %v)
    ret void
  })", "call void @loaded_slots(ptr @slot)\ncall void @loaded_slots(ptr @other)",
          [](auto &w, auto &, auto &m) {
    assert(w.usesMappedRoots && w.objects.empty() && w.pointerRoots.empty());
    assert(w.pointerSlots.size() == 2);
    assert(w.pointerSlots[0].object == m.getGlobalVariable("slot"));
    assert(w.pointerSlots[1].object == m.getGlobalVariable("other"));
    assert(w.pointerSlots[0].offset == 8 && w.pointerSlots[1].offset == 8);
  });
  rejects(Step + R"(
  @slot = global ptr null
  define void @nested() {
    %link = load ptr, ptr @slot
    %v = load ptr, ptr %link
    call void @step(ptr %v)
    ret void
  })", "call void @nested()", "foreign callee pointer");
  rejects(Step + R"(
  @slot = global ptr @g
  define void @volatile_load() {
    %v = load volatile ptr, ptr @slot
    call void @step(ptr %v)
    ret void
  })", "call void @volatile_load()", "foreign callee pointer");
  rejects(R"(
  @slot = global ptr @g
  define void @roundtrip() {
    %v = load ptr, ptr @slot
    %integer = ptrtoint ptr %v to i64
    %p = inttoptr i64 %integer to ptr
    store i32 1, ptr %p
    ret void
  })", "call void @roundtrip()", "foreign callee pointer");
  inspect(Identity + R"(define void @first(ptr %p, ptr %unused) {
    store i32 1, ptr %p
    ret void
  }
  define void @unused(ptr %p) {
    %v = call ptr @identity(ptr %p)
    call void @first(ptr %p, ptr %v)
    ret void
  })", "call void @unused(ptr %p)", [](auto &w, auto &f, auto &) {
    assert(w.pointerRoots.size() == 1 && w.pointerRoots.contains(f.getArg(0)));
  });
  inspect(Step, R"(%c = icmp eq ptr %p, %q
    %v = select i1 %c, ptr %p, ptr null
    call void @step(ptr %v))", [](auto &w, auto &f, auto &) {
    assert(w.usesMappedRoots && w.pointerRoots.size() == 2 &&
           w.pointerRoots.contains(f.getArg(0)));
    bool null = false;
    for (auto *v : w.pointerRoots) null |= isa<ConstantPointerNull>(v);
    assert(null);
  });
  rejects(R"(define void @space(ptr addrspace(1) %p) {
    store i32 1, ptr addrspace(1) %p
    ret void
  })", "call void @space(ptr addrspace(1) %p)", "non-default address space",
          "ptr addrspace(1) %p, ptr %q");
  rejects(Step, R"(%a = addrspacecast ptr %p to ptr addrspace(1)
    %b = addrspacecast ptr addrspace(1) %a to ptr
    call void @step(ptr %b))", "non-default address space");
  rejects(R"(define void @recursive(ptr %p) {
    store i32 1, ptr %p
    call void @recursive(ptr %p)
    ret void
  })", "call void @recursive(ptr %p)", "recursive calls");
  rejects(R"(define void @a(ptr %p) {
    store i32 1, ptr %p
    call void @b(ptr %p)
    ret void
  }
  define void @b(ptr %p) { call void @a(ptr %p) ret void })",
          "call void @a(ptr %p)", "recursive calls");
  rejects(R"(define void @reenter(ptr %p) {
    store i32 1, ptr %p
    call void @owner(ptr %p, ptr %p)
    ret void
  })", "call void @reenter(ptr %p)", "recursive calls");
}
