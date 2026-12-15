// Callee destinations resolve through every actual edge without using a
// foreign frame's SSA bindings; newly mapped known roots retain strictness.
#undef NDEBUG
#include "analysis/writes.h"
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
#include <functional>
#include <string>

using namespace llvm;
using vereda::analysis::LoopWrites;

static void inspect(const std::string &definitions, const std::string &body,
                    std::function<void(const LoopWrites &, Function &, Module &)> check,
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
  auto writes = vereda::analysis::loopWrites(**li.begin());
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

static void scalarSource(const std::string &defs, const std::string &body, bool provenance) {
  inspect(defs, body, [=](auto &w, auto &owner, auto &) {
    assert(w.externalEffects && w.mayStoreProvenance == provenance);
    DominatorTree dt(owner);
    LoopInfo li(dt);
    auto header = vereda::analysis::headerWrites(**li.begin());
    assert(header.external && header.addsEdges == provenance);
  });
}

static void headerEdges(const std::string &defs, const std::string &body, bool edges,
                        const std::string &entry = "") {
  inspect(defs, body, [=](auto &, auto &owner, auto &) {
    DominatorTree dt(owner);
    LoopInfo li(dt);
    assert(vereda::analysis::headerWrites(**li.begin()).addsEdges == edges);
  }, "ptr %p, ptr %q", entry);
}

static const std::string Step = R"(
define void @step(ptr captures(none) %p) {
  store i32 1, ptr %p
  ret void
}
)";

int main() {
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
  inspect("declare void @external()", R"(call void @external()
    %address = ptrtoint ptr %p to i32
    %offset = add i32 %address, 1
    store i32 %offset, ptr @g)", [](auto &w, auto &, auto &) {
    assert(w.externalEffects && w.scalarOnly && w.mayStoreProvenance);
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
  inspect(scalarForwarding, R"(
    %fresh = call i32 @__VERIFIER_nondet_int()
    %masked = and i32 %fresh, 1
    call void @forward(i32 %masked)
    call void @record(i32 0)
    call void @external())", [](auto &w, auto &, auto &) {
    assert(w.externalEffects && w.scalarOnly && !w.mayStoreProvenance);
  });
  // Every site matters, including one reached after a proved scalar site.
  for (const std::string &value : {
           std::string("%value = ptrtoint ptr %p to i32"),
           std::string("%value = load i32, ptr %p")})
    inspect(scalarForwarding, R"(
      call void @forward(i32 0)
      )" + value + R"(
      call void @forward(i32 %value)
      call void @external())", [](auto &w, auto &, auto &) {
      assert(w.externalEffects && w.mayStoreProvenance);
    });
  inspect(scalarForwarding, R"(
    call void @forward(i32 %value)
    call void @external())", [](auto &w, auto &, auto &) {
    assert(w.externalEffects && w.mayStoreProvenance);
  }, "i32 %value");
  const std::string identity = R"(
    define i32 @identity(i32 %x) {
      ret i32 %x
    })";
  inspect(identity + R"(
    declare i32 @__vereda_unknown_target.1(ptr)
  )", R"(
    %fresh = call i32 @__vereda_unknown_target.1(ptr %p)
    %value = call i32 @identity(i32 %fresh)
    store i32 %value, ptr @g)", [](auto &w, auto &, auto &) {
    assert(w.externalEffects && !w.pointerRoots.empty() && !w.mayStoreProvenance);
  });
  // One pointer-derived return is enough, even after a constant return.
  inspect(R"(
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
    assert(w.externalEffects && w.mayStoreProvenance);
  }, "i1 %cond, ptr %p");
  // The entry call is outside the set of scanned actuals.
  inspect(identity + "\ndeclare void @external()", R"(
    %unused = call i32 @identity(i32 0)
    store i32 %value, ptr @g
    call void @external())", [](auto &w, auto &, auto &) {
    assert(w.externalEffects && w.mayStoreProvenance);
  }, "ptr %p", R"(
    %bits = ptrtoint ptr %p to i32
    %value = call i32 @identity(i32 %bits))");
  // Ordinary bodyless calls bind fresh scalars, independently of their writes.
  scalarSource(scalarForwarding + "\ndeclare i32 @ordinary()", R"(
    %value = call i32 @ordinary()
    call void @forward(i32 %value)
    call void @external())", false);
  for (const char *name : {"printf", "scanf"}) {
    scalarSource(scalarForwarding + "\ndeclare i32 @" + name + "(ptr, ...)",
            "%value = call i32 (ptr, ...) @" + std::string(name) + R"((ptr null)
    call void @forward(i32 %value)
    call void @external())", false);
  }
  // A memory-free intrinsic is derived, so a pointer hidden in its scalar
  // argument must survive both the intrinsic and the forwarding helper.
  for (bool pointer : {false, true}) {
    scalarSource(scalarForwarding + "\ndeclare i32 @llvm.bswap.i32(i32)",
            std::string(pointer ? "%bits = ptrtoint ptr %p to i32\n" : "") +
            "%value = call i32 @llvm.bswap.i32(i32 " + (pointer ? "%bits" : "7") + R"()
    call void @forward(i32 %value)
    call void @external())", pointer);
  }
  // Readonly memory and internal state queries are not fresh scalar sources.
  for (const char *name : {"strlen", "__vereda_object_size"}) {
    scalarSource(scalarForwarding + "\ndeclare i32 @" + name + "(ptr) memory(read)",
            "%value = call i32 @" + std::string(name) + R"((ptr %p)
    call void @forward(i32 %value)
    call void @external())", true);
  }
  // Return classification does not remove the separate model-effect refusal.
  rejects("declare i32 @__vereda_c_locale() memory(read)\ndeclare void @external()", R"(
    %value = call i32 @__vereda_c_locale()
    store i32 %value, ptr @g
    call void @external())", "call to __vereda_c_locale");
  const std::string cell = R"(
    @cell = internal global i32 0
    declare void @external()
    define void @save(i32 %value) {
      store i32 %value, ptr @cell
      ret void
    })";
  // The stem and loop call the same helper. A loop-only actual set must not
  // certify the cell when the stem put an encoded pointer into it.
  for (bool pointer : {false, true})
    headerEdges(cell, R"(
      %old = load i32, ptr @cell
      %value = add i32 %old, 1
      call void @save(i32 %value)
      call void @external())", pointer,
      pointer ? "%bits = ptrtoint ptr %p to i32\ncall void @save(i32 %bits)"
              : "call void @save(i32 0)");
  // Passing a cell's address to an opaque call invalidates the invariant.
  headerEdges(cell + "\ndeclare void @escape(ptr)", R"(
      %old = load i32, ptr @cell
      call void @save(i32 %old)
      call void @escape(ptr @cell))", true);
  headerEdges(cell, R"(
      %old = load i32, ptr @cell
      call void @save(i32 %old)
      call void asm sideeffect "", ""()
      call void @external())", true);
  headerEdges(R"(
      @__vereda_state = internal global i32 0
      declare void @external())", R"(
      %old = load i32, ptr @__vereda_state
      store i32 %old, ptr @g
      call void @external())", true);
  // Removing an unsafe cell must also remove cells that depend on its loads.
  headerEdges(cell + R"(
    @other = internal global i32 0
    define void @copy() {
      %old = load i32, ptr @other
      store i32 %old, ptr @cell
      ret void
    }
    define void @poison(ptr %p) {
      %bits = ptrtoint ptr %p to i32
      store i32 %bits, ptr @other
      ret void
    })", R"(
      %old = load i32, ptr @cell
      store i32 %old, ptr @g
      call void @external())", true);
  inspect(R"(
    declare float @__VERIFIER_nondet_float()
    declare void @external()
    @scalar_float = global float 0.0
  )", R"(
    %value = call float @__VERIFIER_nondet_float()
    store float %value, ptr @scalar_float
    call void @external())", [](auto &w, auto &, auto &) {
    assert(w.externalEffects && w.scalarOnly && !w.mayStoreProvenance);
  });
  inspect(R"(
    declare void @external()
    define i32 @__VERIFIER_nondet_defined(ptr %p) {
      %bits = ptrtoint ptr %p to i32
      ret i32 %bits
    }
  )", R"(
    %value = call i32 @__VERIFIER_nondet_defined(ptr %p)
    store i32 %value, ptr @g
    call void @external())", [](auto &w, auto &, auto &) {
    assert(w.externalEffects && w.mayStoreProvenance);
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
    assert(w.usesMappedRoots && w.scalarOnly && w.objects.empty());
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
    assert(w.usesMappedRoots && w.scalarOnly && w.objects.empty());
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
    assert(w.usesMappedRoots && w.pointerRoots.empty() && w.mayCopyInitialisation);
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
