#include "ir/asm_call.h"
#include "ir/callee.h"

#include <llvm/ADT/StringSet.h>
#include <llvm/IR/IRBuilder.h>
#include <llvm/IR/InstIterator.h>
#include <llvm/MC/MCAsmInfo.h>
#include <llvm/MC/MCContext.h>
#include <llvm/MC/MCExpr.h>
#include <llvm/MC/MCInst.h>
#include <llvm/MC/MCInstrInfo.h>
#include <llvm/MC/MCObjectFileInfo.h>
#include <llvm/MC/MCParser/MCAsmParser.h>
#include <llvm/MC/MCParser/MCTargetAsmParser.h>
#include <llvm/MC/MCRegisterInfo.h>
#include <llvm/MC/MCStreamer.h>
#include <llvm/MC/MCSubtargetInfo.h>
#include <llvm/MC/MCSymbol.h>
#include <llvm/MC/TargetRegistry.h>
#include <llvm/Support/SourceMgr.h>
#include <llvm/Support/TargetSelect.h>
#include <llvm/Transforms/Utils/BasicBlockUtils.h>

using namespace llvm;

namespace vereda::ir {
namespace {
class CallStreamer final : public MCStreamer {
public:
  explicit CallStreamer(MCContext &ctx) : MCStreamer(ctx) {}
  SmallVector<MCInst, 1> instructions;
  void emitInstruction(const MCInst &inst, const MCSubtargetInfo &) override {
    instructions.push_back(inst);
  }
  bool emitSymbolAttribute(MCSymbol *, MCSymbolAttr) override { return false; }
  void emitCommonSymbol(MCSymbol *, uint64_t, Align) override {}
};

// Admit only a mnemonic and a bare symbol or one register placeholder
// before invoking MC. In particular never feed assembler directives to it.
// MC decides whether this is a near call and identifies the target.
Value *parseTarget(CallInst &c, StringRef text, bool output, unsigned &pointer) {
  StringRef mnemonic = text.take_while(isAlpha);
  if (mnemonic.empty() || mnemonic.size() == text.size() ||
      !is_contained(StringRef(" \t"), text[mnemonic.size()]))
    return nullptr;
  StringRef operand = text.drop_front(mnemonic.size()).ltrim(" \t");
  bool indirect = operand.consume_front("*$");
  if (indirect) {
    unsigned n;
    if (operand.getAsInteger(10, n) || n < unsigned(output) || n - output >= c.arg_size())
      return nullptr;
    pointer = n - output;
    if (c.getArgOperand(pointer)->getType() != PointerType::getUnqual(c.getContext()))
      return nullptr;
  } else if (operand.empty() ||
             !all_of(operand, [](char ch) { return isAlnum(ch) || ch == '_' || ch == '.'; }))
    return nullptr;

  static const Target *target = [] {
    LLVMInitializeX86TargetInfo();
    LLVMInitializeX86TargetMC();
    LLVMInitializeX86AsmParser();
    std::string error;
    return TargetRegistry::lookupTarget(Triple("x86_64-linux-gnu"), error);
  }();
  if (!target)
    return nullptr;
  const Triple &triple = c.getModule()->getTargetTriple();
  std::unique_ptr<MCRegisterInfo> registers(target->createMCRegInfo(triple));
  MCTargetOptions options;
  std::unique_ptr<MCAsmInfo> info(target->createMCAsmInfo(*registers, triple, options));
  std::unique_ptr<MCSubtargetInfo> sub(target->createMCSubtargetInfo(triple, "", ""));
  std::unique_ptr<MCInstrInfo> isa(target->createMCInstrInfo());
  SourceMgr source;
  source.setDiagHandler([](const SMDiagnostic &, void *) {}, nullptr);
  // The actual register is chosen during allocation. Use a representative
  // 64-bit register for the MC operand and check its constraint separately.
  source.AddNewSourceBuffer(
      MemoryBuffer::getMemBufferCopy(
          (mnemonic + " " + (indirect ? StringRef("*%rbx") : operand) + "\n").str()),
      SMLoc());
  MCContext ctx(triple, *info, *registers, *sub, &source);
  std::unique_ptr<MCObjectFileInfo> obj(target->createMCObjectFileInfo(ctx, false));
  ctx.setObjectFileInfo(obj.get());
  CallStreamer stream(ctx);
  std::unique_ptr<MCAsmParser> parser(createMCAsmParser(source, ctx, stream, *info));
  std::unique_ptr<MCTargetAsmParser> x86(target->createMCAsmParser(*sub, *parser, *isa));
  parser->setTargetParser(*x86);
  if (parser->Run(false) || stream.instructions.size() != 1)
    return nullptr;
  const MCInst &inst = stream.instructions.front();
  if (inst.getNumOperands() != 1)
    return nullptr;
  StringRef opcode = isa->getName(inst.getOpcode());
  const MCOperand &op = inst.getOperand(0);
  if (indirect)
    return opcode == "CALL64r" && op.isReg() ? c.getArgOperand(pointer) : nullptr;
  if (opcode != "CALL64pcrel32" || !op.isExpr())
    return nullptr;
  auto *symbol = dyn_cast<MCSymbolRefExpr>(op.getExpr());
  if (!symbol || symbol->getSpecifier())
    return nullptr;
  return dyn_cast_or_null<Function>(asmSymbol(*c.getModule(), symbol->getSymbol().getName()));
}

bool registerType(Type *t) { return t->isIntegerTy(32) || t->isIntegerTy(64) || t->isPointerTy(); }

void lowerCall(CallInst &c, InlineAsm &ia) {
  bool output = !c.getType()->isVoidTy();
  if (output && !registerType(c.getType()))
    return;
  StringRef constraints = ia.getConstraintString();
  if (output && !constraints.consume_front("={ax},"))
    return;
  unsigned pointer = ~0u;
  Value *callee = parseTarget(c, ia.getAsmString().trim(), output, pointer);
  if (!callee)
    return;

  // In the SysV integer calling convention the register determines the
  // parameter number, independently of the order of the asm inputs.
  static constexpr StringLiteral regs[] = {"{di}", "{si}", "{dx}", "{cx}", "{r8}", "{r9}"};
  SmallVector<Value *, 6> args(6, nullptr);
  StringSet<> clobbers;
  unsigned input = 0;
  for (StringRef item : split(constraints, ',')) {
    if (item.consume_front("~")) {
      clobbers.insert(item);
      continue;
    }
    if (input >= c.arg_size())
      return;
    Value *arg = c.getArgOperand(input);
    if (input++ == pointer) {
      if (item != "r")
        return;
      continue;
    }
    auto i = llvm::find(regs, item);
    if (i == std::end(regs) || args[i - regs] || !registerType(arg->getType()))
      return;
    args[i - regs] = arg;
  }
  // Clang spells fixed inputs with the short register names, but
  // preserves the full names of explicit clobbers. Account for each
  // caller-saved integer register once, including the result in ax.
  if (input != c.arg_size() || !clobbers.contains("{memory}") || !clobbers.contains("{flags}") ||
      !clobbers.contains("{r10}") || !clobbers.contains("{r11}") ||
      clobbers.contains("{rax}") == output)
    return;
  static constexpr StringLiteral full[] = {"{rdi}", "{rsi}", "{rdx}", "{rcx}", "{r8}", "{r9}"};
  for (unsigned i = 0; i < args.size(); ++i)
    if (clobbers.contains(full[i]) == bool(args[i]))
      return;
  while (!args.empty() && !args.back())
    args.pop_back();
  SmallVector<Type *, 6> types;
  for (Value *arg : args) {
    if (!arg)
      return;
    types.push_back(arg->getType());
  }
  auto *type = FunctionType::get(c.getType(), types, false);
  auto matches = [&](Function &f) {
    return !f.isDeclaration() && !f.getAddressSpace() && f.getFunctionType() == type &&
           f.getCallingConv() == CallingConv::C && none_of(f.args(), [](Argument &a) {
             return a.hasByValAttr() || a.hasStructRetAttr() || a.hasInAllocaAttr() ||
                    a.hasAttribute(Attribute::InReg);
           });
  };
  if (auto *f = dyn_cast<Function>(callee)) {
    if (!matches(*f))
      return;
  } else {
    // An asm operand has no function prototype. The ordinary indirect
    // call fallback assumes an external function when no prototype
    // matches, which could hide a call into this program through a cast.
    Module &m = *c.getModule();
    IRBuilder<> b(&c);
    Value *known = b.getFalse();
    for (Function &f : m)
      if (f.hasAddressTaken() && matches(f))
        known = b.CreateOr(known, b.CreateICmpEQ(callee, &f));
    if (known == b.getFalse())
      return;
    Instruction *stop = SplitBlockAndInsertIfThen(b.CreateNot(known), &c, true);
    auto unsupported = m.getOrInsertFunction("__vereda_unsupported_asm_transfer", b.getVoidTy());
    IRBuilder<>(stop).CreateCall(unsupported)->setDebugLoc(c.getDebugLoc());
  }
  CallInst *call = IRBuilder<>(&c).CreateCall(type, callee, args);
  c.replaceAllUsesWith(call);
  c.eraseFromParent();
}
} // namespace

void lowerAsmCalls(Module &m) {
  const Triple &triple = m.getTargetTriple();
  if (triple.getArch() != Triple::x86_64 || !triple.isOSLinux() ||
      m.getDataLayout().getPointerSizeInBits() != 64)
    return;
  SmallVector<StringRef, 4> macros;
  for (const auto &fragment : m.getModuleInlineAsm())
    asmDefinedMacros(fragment.Asm, macros);
  SmallVector<CallInst *, 8> calls;
  for (Function &f : m)
    for (Instruction &i : instructions(f))
      if (auto *c = dyn_cast<CallInst>(&i); c && c->isInlineAsm()) {
        auto *ia = cast<InlineAsm>(c->getCalledOperand());
        asmDefinedMacros(ia->getAsmString(), macros);
        if (ia->getDialect() == InlineAsm::AD_ATT && ia->getConstraintString().contains("~{r11}"))
          calls.push_back(c);
      }
  for (CallInst *c : calls) {
    auto *ia = cast<InlineAsm>(c->getCalledOperand());
    if (!is_contained(macros, ia->getAsmString().trim().take_while(isAlpha)))
      lowerCall(*c, *ia);
  }
}
} // namespace vereda::ir
