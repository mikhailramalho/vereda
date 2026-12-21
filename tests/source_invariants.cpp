// Evaluate exported C predicates against the candidate's bitvector semantics.
#undef NDEBUG
#include "analysis/source_invariant.h"
#include <llvm/AsmParser/Parser.h>
#include <llvm/IR/Module.h>
#include <llvm/Support/SourceMgr.h>
#include <cassert>
#include <iostream>

using namespace llvm;
using namespace vereda::analysis;

// Check modular elimination independently of which proposals the walker
// generates. An odd pivot has an inverse, even when it isn't +/-1.
static void checkCarried() {
  LLVMContext context;
  SMDiagnostic diagnostic;
  auto module = parseAssemblyString(R"(
define void @f(i1 %more, i8 %n) {
entry:
  %slot = alloca i8
  br label %first
first:
  %old = phi i8 [ %n, %entry ], [ %old, %first ]
  %p = phi ptr [ %slot, %entry ], [ %p, %first ]
  br i1 %more, label %first, label %exit
exit:
  %copy = phi i8 [ %old, %first ]
  br label %second
second:
  %now = phi i8 [ %copy, %exit ], [ %now, %second ]
  br i1 %more, label %second, label %end
end:
  ret void
}
)", diagnostic, context);
  assert(module);
  auto &f = *module->getFunction("f");
  auto *first = f.getEntryBlock().getSingleSuccessor();
  auto *exit = first->getTerminator()->getSuccessor(1);
  auto *second = exit->getSingleSuccessor();
  auto *n = f.getArg(1);
  APInt one(8, 1), three(8, 3);
  Candidate fact{first, {{&first->front(), one}}, {ConstantRange(one)}, three};
  fact.ifSignedLE = std::pair{ConstantInt::get(context, one), n};
  Candidate link{second, {{&exit->front(), three}, {&second->front(), -one}},
                 {ConstantRange(one)}};
  auto carried = carriedInvariants({&fact, &link});
  assert(carried.size() == 1);
  const auto &c = carried.front();
  assert(c.header == second && c.allowed == fact.allowed &&
         c.modulus == three && c.ifSignedLE == fact.ifSignedLE);
  assert(c.terms.size() == 2 && c.terms[0].first == &second->front() &&
         c.terms[0].second * three == one &&
         cast<ConstantInt>(c.terms[1].first)->isOne() && c.terms[1].second * three == one);
  // A pointer-set fact has no integer range. The later LCSSA equality
  // must still recover the ordinary integer fact and nothing else.
  const auto *slot = &f.getEntryBlock().front();
  Candidate pointer{first, {}, {}};
  pointer.pointer = first->front().getNextNode();
  pointer.addresses =
      std::make_shared<std::vector<const Value *>>(1, slot);
  Candidate cell{first, {{&first->front(), one}, {slot, -one}}, {ConstantRange(one)}};
  assert(!sourceInvariant(pointer) && !sourceInvariant(cell));
  assert(carriedInvariants({&pointer, &cell, &fact, &link}) == carried);
  assert(carriedInvariants({&fact}).empty());
  assert(carriedInvariants({&link}).empty());
  auto reject = [&](Candidate invalid) {
    assert(carriedInvariants({&fact, &invalid}).empty());
  };
  auto invalid = link;
  invalid.terms[0].second = APInt(8, 2);
  reject(invalid);
  invalid = link;
  invalid.modulus = three;
  reject(invalid);
  invalid = link;
  invalid.ifSignedLE = fact.ifSignedLE;
  reject(invalid);
  invalid = link;
  invalid.allowed = {ConstantRange(one, three)};
  reject(invalid);
}

// Pointer export must preserve the complete address set, including offsets.
// This exercises rejections independently of which candidates are proposed.
static std::string checkPointers() {
  std::string calls;
  for (unsigned width : {32u, 64u}) {
    LLVMContext context;
    std::string text = R"(
target datalayout = "e-p:WIDTH:WIDTH"
@array = internal global [2 x i32] zeroinitializer, !dbg !0
@other = internal global i32 0, !dbg !1
define void @f(i1 %more) !dbg !5 {
entry:
  br label %head
head:
  %p = phi ptr [ @array, %entry ], [ %p, %body ]
  #dbg_value(ptr %p, !13, !DIExpression(), !8)
  br i1 %more, label %body, label %exit, !dbg !8
body:
  br label %head
exit:
  ret void
}
!llvm.dbg.cu = !{!2}
!llvm.module.flags = !{!9}
!0 = !DIGlobalVariableExpression(var: !10, expr: !DIExpression())
!1 = !DIGlobalVariableExpression(var: !11, expr: !DIExpression())
!2 = distinct !DICompileUnit(language: DW_LANG_C11, file: !3, producer: "test", isOptimized: true, runtimeVersion: 0, emissionKind: FullDebug, globals: !12)
!3 = !DIFile(filename: "test.c", directory: "/")
!4 = !DIBasicType(name: "int", size: 32, encoding: DW_ATE_signed)
!5 = distinct !DISubprogram(name: "f", scope: !3, file: !3, line: 3, type: !6, scopeLine: 3, spFlags: DISPFlagDefinition, unit: !2)
!6 = !DISubroutineType(types: !7)
!7 = !{null}
!8 = !DILocation(line: 5, column: 3, scope: !5)
!9 = !{i32 2, !"Debug Info Version", i32 3}
!10 = distinct !DIGlobalVariable(name: "array", scope: !2, file: !3, line: 1, type: !15, isLocal: true, isDefinition: true)
!11 = distinct !DIGlobalVariable(name: "other", scope: !2, file: !3, line: 2, type: !4, isLocal: true, isDefinition: true)
!12 = !{!0, !1}
!13 = !DILocalVariable(name: "cursor", scope: !5, file: !3, line: 4, type: !14)
!14 = !DIDerivedType(tag: DW_TAG_pointer_type, baseType: !4, size: WIDTH)
!15 = !DICompositeType(tag: DW_TAG_array_type, baseType: !4, size: 64, elements: !16)
!16 = !{!17}
!17 = !DISubrange(count: 2)
)";
    size_t pos;
    while ((pos = text.find("WIDTH")) != std::string::npos)
      text.replace(pos, 5, std::to_string(width));
    SMDiagnostic diagnostic;
    auto module = parseAssemblyString(text, diagnostic, context);
    assert(module);
    auto *head = module->getFunction("f")->getEntryBlock().getSingleSuccessor();
    auto *array = module->getGlobalVariable("array", true);
    auto *other = module->getGlobalVariable("other", true);
    auto address = [&](int offset) -> Constant * {
      return ConstantExpr::getGetElementPtr(Type::getInt8Ty(context), array,
          ConstantInt::get(IntegerType::get(context, width), offset, true));
    };
    Candidate c{head, {}, {}};
    c.pointer = &head->front();
    c.addresses = std::make_shared<std::vector<const Value *>>(
        std::initializer_list<const Value *>{array, address(4), address(8), other,
                                             ConstantPointerNull::get(PointerType::getUnqual(context))});
    auto source = sourceInvariant(c);
    assert(source);
    // Pointer predicates use C function names after linking, just as integers do.
    auto *function = module->getFunction("f");
    function->setName("f.1");
    assert(sourceInvariant(c)->first.function == "f");
    function->setName("f");
    if (width == 64) {
      module->setDataLayout("e-p:64:64:64:32");
      auto indexed = sourceInvariant(c);
      assert(indexed && indexed->second == source->second);
      module->setDataLayout("e-p:64:64");
    }
    auto rejectDebug = [&](StringRef from, StringRef to) {
      std::string altered = text;
      auto at = altered.find(from.str());
      assert(at != std::string::npos);
      altered.replace(at, from.size(), to.str());
      LLVMContext otherContext;
      auto badModule = parseAssemblyString(altered, diagnostic, otherContext);
      assert(badModule);
      auto *badHead = badModule->getFunction("f")->getEntryBlock().getSingleSuccessor();
      Candidate bad{badHead, {}, {}};
      bad.pointer = &badHead->front();
      bad.addresses = std::make_shared<std::vector<const Value *>>(1,
          ConstantPointerNull::get(PointerType::getUnqual(otherContext)));
      assert(!sourceInvariant(bad));
    };
    rejectDebug("type: !14)", "type: !4)");
    rejectDebug("baseType: !4, size: " + std::to_string(width) + ")",
                "baseType: !6, size: " + std::to_string(width) + ")");
    rejectDebug("line: 4, type: !14)", "line: 6, type: !14)");
    rejectDebug("#dbg_value(ptr %p, !13, !DIExpression(), !8)", "");
    auto reject = [&](const Value *bad) {
      auto invalid = c;
      invalid.addresses = std::make_shared<std::vector<const Value *>>(
          std::initializer_list<const Value *>{array, bad});
      assert(!sourceInvariant(invalid));
    };
    reject(address(-1));
    reject(address(9));
    reject(module->getFunction("f"));
    auto invalid = c;
    invalid.objectsOnly = true;
    assert(!sourceInvariant(invalid));
    invalid = c;
    invalid.addresses = std::make_shared<std::vector<const Value *>>();
    assert(!sourceInvariant(invalid));
    // No incomplete disjunction: one missing name rejects the entire set.
    other->setMetadata(LLVMContext::MD_dbg, nullptr);
    assert(!sourceInvariant(c));
    std::string name = "pointer_tests_" + std::to_string(width);
    std::cout << "static void " << name << "(void) {\n"
              << "int array[2], other, outside[3]; int *cursor;\n"
              << "int *accepted[] = {array, array+1, array+2, &other, 0};\n"
              << "for (unsigned n=0; n<5; ++n) { cursor=accepted[n]; assert("
              << source->second << "); }\n"
              << "cursor=outside+1; assert(!(" << source->second << "));\n}\n";
    calls += name + "();\n";
  }
  return calls;
}

int main() {
  checkCarried();
  std::cout << "#include <assert.h>\n";
  std::string calls = checkPointers();
  for (unsigned width : {8u, 16u, 32u, 64u}) {
    for (bool uns : {false, true}) {
      LLVMContext context;
      std::string text = R"(
@i = internal global iWIDTH 0, !dbg !0
@j = internal global iWIDTH 0, !dbg !1
declare void @llvm.dbg.value(metadata, metadata, metadata)
define void @foreign(iWIDTH %x) { ret void }
define void @f(i1 %more, iWIDTH %n, iWIDTH %m) !dbg !5 {
entry:
  #dbg_value(iWIDTH %n, !13, !DIExpression(), !8)
  #dbg_value(iWIDTH %m, !14, !DIExpression(), !8)
  br label %head
head:
  br i1 %more, label %body, label %exit, !dbg !8
body:
  br label %head
exit:
  ret void
}
!llvm.dbg.cu = !{!2}
!llvm.module.flags = !{!9}
!0 = !DIGlobalVariableExpression(var: !10, expr: !DIExpression())
!1 = !DIGlobalVariableExpression(var: !11, expr: !DIExpression())
!2 = distinct !DICompileUnit(language: DW_LANG_C11, file: !3, producer: "test", isOptimized: true, runtimeVersion: 0, emissionKind: FullDebug, globals: !12)
!3 = !DIFile(filename: "test.c", directory: "/")
!4 = !DIBasicType(name: "integer", size: WIDTH, encoding: ENCODING)
!5 = distinct !DISubprogram(name: "f", scope: !3, file: !3, line: 3, type: !6, scopeLine: 3, spFlags: DISPFlagDefinition, unit: !2)
!6 = !DISubroutineType(types: !7)
!7 = !{null}
!8 = !DILocation(line: 4, column: 3, scope: !5)
!9 = !{i32 2, !"Debug Info Version", i32 3}
!10 = distinct !DIGlobalVariable(name: "i", scope: !2, file: !3, line: 1, type: !4, isLocal: true, isDefinition: true)
!11 = distinct !DIGlobalVariable(name: "j", scope: !2, file: !3, line: 2, type: !4, isLocal: true, isDefinition: true)
!12 = !{!0, !1}
!13 = !DILocalVariable(name: "n", arg: 2, scope: !5, file: !3, line: 3, type: !4)
!14 = !DILocalVariable(name: "m", arg: 3, scope: !5, file: !3, line: 3, type: !4)
)";
      auto replace = [&](StringRef from, const std::string &to) {
        size_t pos;
        while ((pos = text.find(from.str())) != std::string::npos)
          text.replace(pos, from.size(), to);
      };
      replace("WIDTH", std::to_string(width));
      replace("ENCODING", uns ? "DW_ATE_unsigned" : "DW_ATE_signed");
      SMDiagnostic diagnostic;
      auto module = parseAssemblyString(text, diagnostic, context);
      assert(module);
      auto *head = &*std::next(module->getFunction("f")->begin());
      // A separate header with one state phi checks export's layout contract.
      auto shapeText = text;
      shapeText.insert(shapeText.find("head:\n") + 6,
                       "  %state = phi i" + std::to_string(width) +
                           " [0, %entry], [%state, %body]\n");
      auto shape = parseAssemblyString(shapeText, diagnostic, context);
      assert(shape);
      auto *shapeHead = &*std::next(shape->getFunction("f")->begin());
      vereda::ir::WitnessBits frameBits;
      assert(sourceBitFrame(*shapeHead, width, {}, {}, frameBits));
      assert(!sourceBitFrame(*shapeHead, width - 1, {}, {}, frameBits));
      assert(!sourceBitFrame(*shapeHead, width + 1, {}, {}, frameBits));
      auto *i = module->getGlobalVariable("i", true);
      auto *j = module->getGlobalVariable("j", true);
      Candidate c{head, {{i, APInt(width, 1)}},
                  {ConstantRange(APInt(width, 0), APInt(width, 1))}, APInt(width, 3)};
      auto expression = sourceInvariant(c);
      assert(expression);
      // An ordinary singleton still uses the established short spelling.
      auto ordinary = c;
      ordinary.modulus.reset();
      assert(sourceInvariant(ordinary)->second ==
             (uns ? "(i == 0ULL)" : "(i == 0LL)"));
      auto invalid = c;
      invalid.modulus = APInt(width, 0);
      assert(!sourceInvariant(invalid));
      invalid.modulus = APInt(width == 8 ? 16 : 8, 3);
      assert(!sourceInvariant(invalid));
      invalid = c;
      invalid.positiveProduct = std::pair{i, j};
      assert(!sourceInvariant(invalid));
      invalid = c;
      invalid.prefixStore = i;
      assert(!sourceInvariant(invalid));
      const char *type = width == 8 ? "char" : width == 16 ? "short" :
                         width == 32 ? "int" : "long long";
      auto literal = [&](const APInt &v) {
        if (uns)
          return std::to_string(v.getZExtValue()) + "ULL";
        if (v.getSExtValue() == INT64_MIN)
          return std::string("(-9223372036854775807LL - 1LL)");
        return std::to_string(v.getSExtValue()) + "LL";
      };
      auto *n = module->getFunction("f")->getArg(1);
      auto *zero = ConstantInt::get(IntegerType::get(context, width), 0);
      auto guarded = c;
      guarded.ifSignedLE = std::pair{zero, n};
      assert(sourceInvariant(guarded));
      // The same local needs all its bits in a signed guard, but a
      // checked low-bit congruence can survive a partial observation.
      vereda::ir::WitnessBits bits;
      auto records = module->getFunction("f")->getEntryBlock().front().getDbgRecordRange();
      auto *local = cast<DbgVariableRecord>(*records.begin()).getVariable();
      bits.low[local] = 1;
      assert(!sourceInvariant(guarded, {}, &bits));
      auto projected = ordinary;
      projected.terms.front().first = n;
      assert(!sourceInvariant(projected, {}, &bits));
      projected.modulus = APInt(width, 3);
      assert(!sourceInvariant(projected, {}, &bits));
      projected.modulus = APInt(width, 4);
      auto parity = sourceInvariant(projected, {}, &bits);
      assert(parity && parity->second.find("% 2ULL") != std::string::npos);
      bits.low[local] = 0;
      assert(!sourceInvariant(projected, {}, &bits));
      auto unavailable = guarded;
      unavailable.ifSignedLE->second = module->getFunction("f")->getArg(0);
      assert(!sourceInvariant(unavailable));
      unavailable.ifSignedLE->second = module->getFunction("foreign")->getArg(0);
      assert(!sourceInvariant(unavailable));
      unavailable = guarded;
      unavailable.terms = {{module->getFunction("foreign")->getArg(0), APInt(width, 1)}};
      assert(!sourceInvariant(unavailable));
      // An argument without a current, plain debug value cannot be named.
      // Nor can a source variable overwritten before the annotation.
      for (const std::string &record : {
          std::string(),
          "  #dbg_value(i" + std::to_string(width) +
              " %n, !13, !DIExpression(DW_OP_plus_uconst, 1), !8)\n",
          "  #dbg_value(i" + std::to_string(width) + " %n, !13, !DIExpression(), !8)\n" +
          "  #dbg_value(i" + std::to_string(width) + " 0, !13, !DIExpression(), !8)\n"}) {
        auto unavailableText = text;
        auto begin = unavailableText.find("  #dbg_value");
        auto end = unavailableText.find('\n', begin);
        unavailableText.replace(begin, end + 1 - begin, record);
        auto unavailableModule = parseAssemblyString(unavailableText, diagnostic, context);
        assert(unavailableModule);
        Candidate missing{&*std::next(unavailableModule->getFunction("f")->begin()),
            {{unavailableModule->getGlobalVariable("i", true), APInt(width, 1)}}, c.allowed};
        missing.ifSignedLE = std::pair{zero, unavailableModule->getFunction("f")->getArg(1)};
        assert(!sourceInvariant(missing));
      }
      // Reaching assignments, rather than the variable's entire history,
      // determine its current name. Check entry paths and backedges
      // independently, at every supported width and signedness.
      for (unsigned scenario = 0; scenario != 9; ++scenario) {
        auto ir = text;
        std::string ty = "i" + std::to_string(width);
        auto record = [&](StringRef operand) {
          return "  #dbg_value(" + ty + " " + operand.str() +
                 ", !13, !DIExpression(), !8)\n";
        };
        if (scenario == 0)
          ir.insert(ir.find("  #dbg_value"), record("0"));
        if (scenario == 1)
          ir.insert(ir.rfind("  ret void\n}"), record("0"));
        if (scenario == 2 || scenario == 3)
          ir.insert(ir.rfind("  br label %head"),
                    record(scenario == 2 ? "0" : "poison"));
        if (scenario >= 4 && scenario <= 6) {
          auto pos = ir.find("  br label %head");
          ir.replace(pos, std::string("  br label %head").size(),
                     "  br i1 %more, label %left, label %right\nleft:\n" +
                     record("%n") + "  br label %head\nright:\n" +
                     record(scenario == 4 ? "0" : "%n") + "  br label %head");
          if (scenario == 6) {
            auto begin = ir.find("  #dbg_value");
            ir.erase(begin, ir.find('\n', begin) + 1 - begin);
            // Neither branch's assignment dominates the header, so there
            // is no eligible dominating debug alias despite agreeing paths.
          }
        }
        if (scenario == 7)
          ir.insert(ir.find("  #dbg_value"),
                    "  %address = alloca " + ty + "\n"
                    "  #dbg_declare(ptr %address, !13, !DIExpression(), !8)\n");
        if (scenario == 8)
          ir.insert(ir.find("  #dbg_value"),
                    "  #dbg_value(" + ty + " %n, !13, "
                    "!DIExpression(DW_OP_plus_uconst, 1), !8)\n");
        auto m = parseAssemblyString(ir, diagnostic, context);
        assert(m);
        auto *f = m->getFunction("f");
        auto *header = &*llvm::find_if(*f, [](const BasicBlock &b) {
          return b.getName() == "head";
        });
        Candidate named{header, {{f->getArg(1), APInt(width, 1)}}, c.allowed};
        assert(sourceInvariant(named).has_value() ==
               (scenario == 0 || scenario == 1 || scenario == 5));
      }
      // Uniform exit phis preserve the last source binding. A merge of
      // different values cannot borrow one incoming operand's name.
      for (unsigned scenario = 0; scenario != 4; ++scenario) {
        auto ir = text;
        std::string left = scenario < 2 ? "%n" : scenario == 2 ? "poison" : "undef";
        std::string right = scenario == 0 ? "%m" : left;
        if (scenario >= 2) {
          auto binding = ir.find(" %n, !13");
          ir.replace(binding, 3, " " + left);
        }
        auto pos = ir.find("  br label %head");
        ir.replace(pos, std::string("  br label %head").size(),
                   "  br i1 %more, label %left, label %right\nleft:\n"
                   "  br label %merge\nright:\n  br label %merge\nmerge:\n"
                   "  %copy = phi i" + std::to_string(width) +
                   " [ " + left + ", %left ], [ " + right +
                   ", %right ]\n  br label %head");
        auto m = parseAssemblyString(ir, diagnostic, context);
        assert(m);
        auto *f = m->getFunction("f");
        auto *merge = &*llvm::find_if(*f, [](const BasicBlock &b) {
          return b.getName() == "merge";
        });
        Candidate copy{merge->getSingleSuccessor(),
                       {{&merge->front(), APInt(width, 1)}}, c.allowed};
        assert(sourceInvariant(copy).has_value() == (scenario == 1));
      }
      // Evidence identifies the original CU and source names, including
      // internal symbols renamed by llvm-link. Reject mismatched evidence.
      {
        auto late = text;
        auto loc = late.find("line: 1, type: !4");
        late.replace(loc, std::string("line: 1").size(), "line: 20");
        auto linked = parseAssemblyString(late, diagnostic, context);
        assert(linked);
        auto *function = linked->getFunction("f");
        function->setLinkage(GlobalValue::InternalLinkage);
        function->setName("f.1");
        auto *global = linked->getGlobalVariable("i", true);
        global->setName("i.1");
        Candidate renamed{&*std::next(function->begin()), {{global, APInt(width, 1)}}, c.allowed};
        const std::string evidence = R"([{"unit":"/test.c","function":"f",
          "function_local":true,"objects":{"i":{"local":true,"type":"integer"}}}])";
        const WitnessDeclarations declarations(evidence);
        assert(!sourceInvariant(renamed));
        assert(sourceInvariant(renamed, declarations));
        assert(sourceInvariant(renamed, declarations)->first.function == "f");
        for (const std::string &field : {"/test.c", "function_local", "\"local\"", "integer"}) {
          auto wrong = evidence;
          wrong.replace(wrong.find(field), field.size(), field == "\"local\"" ? "\"wrong\"" : "wrong");
          assert(!sourceInvariant(renamed, WitnessDeclarations(wrong)));
        }
        assert(!sourceInvariant(renamed, WitnessDeclarations("not JSON")));
        // Even identical CU paths cannot make another TU's internal object
        // the binding in this function. External linkage deliberately can.
        auto foreignText = late;
        auto units = foreignText.find("!llvm.dbg.cu = !{!2}");
        foreignText.replace(units, std::string("!llvm.dbg.cu = !{!2}").size(),
                            "!llvm.dbg.cu = !{!2, !15}");
        auto scope = foreignText.find("name: \"i\", scope: !2");
        foreignText.replace(scope, std::string("name: \"i\", scope: !2").size(),
                            "name: \"i\", scope: !15");
        foreignText += R"(
!15 = distinct !DICompileUnit(language: DW_LANG_C11, file: !3, producer: "other", isOptimized: true, runtimeVersion: 0, emissionKind: FullDebug)
)";
        auto foreignModule = parseAssemblyString(foreignText, diagnostic, context);
        assert(foreignModule);
        auto *foreignFunction = foreignModule->getFunction("f");
        foreignFunction->setLinkage(GlobalValue::InternalLinkage);
        auto *foreignGlobal = foreignModule->getGlobalVariable("i", true);
        Candidate foreignCell{&*std::next(foreignFunction->begin()),
                              {{foreignGlobal, APInt(width, 1)}}, c.allowed};
        assert(!sourceInvariant(foreignCell, declarations));
        foreignGlobal->setLinkage(GlobalValue::ExternalLinkage);
        auto externalEvidence = evidence;
        auto linkage = externalEvidence.find("\"local\":true");
        externalEvidence.replace(linkage, std::string("\"local\":true").size(),
                                 "\"local\":false");
        assert(sourceInvariant(foreignCell, WitnessDeclarations(externalEvidence)));
      }
      // A snapshot may be read as the cell only if every path to the
      // header preserves it, including the first entry and the backedge.
      for (bool alias : {false, true})
      for (unsigned write : {0u, 1u, 2u}) {
        auto ir = text;
        std::string ty = "i" + std::to_string(width);
        if (alias)
          ir.insert(0, "@alias = internal alias " + ty + ", ptr @i\n");
        std::string store = "  store " + ty + " 1, ptr " +
                            (alias ? "@alias\n" : "@i\n");
        ir.insert(ir.find("  br label %head"), "  %snapshot = load " + ty +
                  ", ptr @i\n" + (write == 1 ? store : ""));
        if (write == 2)
          ir.insert(ir.rfind("  br label %head"), store);
        auto loaded = parseAssemblyString(ir, diagnostic, context);
        assert(loaded);
        auto &entry = loaded->getFunction("f")->getEntryBlock();
        Candidate snapshot{entry.getNextNode(), {{&entry.front(), APInt(width, 1)}}, c.allowed};
        assert(sourceInvariant(snapshot).has_value() == (write == 0));
      }
      if (width < 64) {
        unsigned wide = width * 2;
        Candidate extended{head, {{i, APInt(wide, 1)}, {j, APInt::getAllOnes(wide)}},
                           {ConstantRange(APInt(wide, 1)), ConstantRange(APInt::getAllOnes(wide))}};
        assert(!sourceInvariant(extended));
        extended.zeroExtendTerms = true;
        auto rendered = sourceInvariant(extended);
        assert(rendered);
        auto group = std::string(uns ? "u" : "s") + std::to_string(width) + "_extended";
        std::cout << "static void " << group << "(void) {\n";
        calls += group + "();\n";
        for (uint64_t a : {uint64_t(0), uint64_t(1), uint64_t(2), UINT64_MAX})
          for (uint64_t b : {uint64_t(0), uint64_t(1), uint64_t(2), UINT64_MAX}) {
            APInt av = APInt(64, a).trunc(width), bv = APInt(64, b).trunc(width);
            APInt difference = av.zext(wide) - bv.zext(wide);
            bool expected = any_of(extended.allowed, [&](const ConstantRange &r) {
              return r.contains(difference);
            });
            assert(refutedByValues(extended, {{i, av}, {j, bv}}) == !expected);
            std::cout << "{ " << (uns ? "unsigned " : "signed ") << type
                      << " i = " << literal(av) << ", j = " << literal(bv)
                      << "; assert((" << rendered->second << ") == " << expected << "); }\n";
          }
        std::cout << "}\n";
      }
      for (unsigned guard : {0u, 1u, 2u}) {
        // Keep the sanitizer pass from instrumenting thousands of locals
        // in one stack frame. Each group has independent test inputs.
        auto group = std::string(uns ? "u" : "s") + std::to_string(width) +
                     "_guard" + std::to_string(guard);
        std::cout << "static void " << group << "(void) {\n";
        calls += group + "();\n";
        c.ifSignedLE = guard ? guarded.ifSignedLE : std::nullopt;
        if (guard == 2)
          c.ifSignedLE = std::pair{n, module->getFunction("f")->getArg(2)};
        for (bool multi : {false, true}) {
          c.terms = {{i, APInt(width, 1)}};
          if (multi)
            c.terms = {{i, APInt(width, 2)}, {j, APInt::getAllOnes(width)}};
          for (bool wrapped : {false, true}) {
            c.allowed = {wrapped ? ConstantRange(APInt(width, -2, true), APInt(width, 2)) :
                                   ConstantRange(APInt(width, 0), APInt(width, 1))};
            for (uint64_t modulus : {0u, 1u, 3u, 7u}) {
              c.modulus = modulus ? std::optional(APInt(width, modulus)) : std::nullopt;
              expression = sourceInvariant(c);
              assert(expression);
              for (uint64_t a : std::initializer_list<uint64_t>{0, 1, 2, 3, 6, 9,
                                 uint64_t(1) << (width - 1), UINT64_MAX}) {
                for (uint64_t b : std::initializer_list<uint64_t>{0, 1, 6, UINT64_MAX}) {
                  APInt av = APInt(64, a).zextOrTrunc(width);
                  APInt bv = APInt(64, b).zextOrTrunc(width);
                  APInt sum = multi ? av * 2 - bv : av;
                  bool antecedent = guard == 0 || (guard == 1 ? !bv.isNegative() : bv.sle(av));
                  bool expected = !antecedent ||
                      c.allowed.front().contains(c.modulus ? sum.urem(*c.modulus) : sum);
                  std::cout << "{ " << (uns ? "unsigned " : "signed ") << type
                            << " i = " << literal(av) << ", j = " << literal(bv)
                            << ", n = " << literal(bv) << ", m = " << literal(av)
                            << "; assert((" << expression->second << ") == "
                            << expected << "); }\n";
                  if (!antecedent) {
                    // Observe whether C evaluates the range when the guard is
                    // false. The self-reference in the macro names the local i.
                    std::cout << "{ int reads = 0; " << (uns ? "unsigned " : "signed ") << type
                              << " i = " << literal(av) << ", j = " << literal(bv)
                              << ", n = " << literal(bv) << ", m = " << literal(av)
                              << ";\n#define i (++reads, i)\nassert(" << expression->second
                              << ");\n#undef i\nassert(reads == 0); }\n";
                  }
                }
              }
            }
          }
        }
        std::cout << "}\n";
      }
    }
  }
  std::cout << "int main(void) {\n" << calls << "return 0; }\n";
}
