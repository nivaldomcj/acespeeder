#include "assets/extractor/program/X86Interpreter.hpp"

#include "assets/files/DataError.hpp"
#include "math/numbers/Trigonometry.hpp"

#include <cmath>
#include <format>
#include <utility>

namespace ace::assets::extractor {

  namespace {

    // Where a called function returns to: not an address of the program,
    // so reaching it means the function is done.
    constexpr std::uint32_t RETURN_HERE = 0xFFFFFFF0;

    // The longest course function runs a few thousand instructions.
    constexpr int MAX_INSTRUCTIONS = 1'000'000;

    constexpr std::size_t FLOAT_REGISTERS = 8;

    constexpr std::uint32_t SignExtend8(std::uint32_t value) {
      return static_cast<std::uint32_t>(
          static_cast<std::int32_t>(static_cast<std::int8_t>(value)));
    }

    constexpr std::uint32_t SignExtend16(std::uint32_t value) {
      return static_cast<std::uint32_t>(
          static_cast<std::int32_t>(static_cast<std::int16_t>(value)));
    }

  }  // namespace

  X86Interpreter::X86Interpreter(ProgramMemory& memory) : memory(&memory) {
    Set(Register::ESP, ProgramMemory::STACK_TOP);
  }

  void X86Interpreter::Replace(std::uint32_t function,
                               std::uint32_t argumentBytes, Native native) {
    replacements[function] = {
        .argumentBytes = argumentBytes,
        .native = std::move(native),
    };
  }

  void X86Interpreter::Call(std::uint32_t function) {
    Push(RETURN_HERE);
    Run(function, RETURN_HERE);
  }

  void X86Interpreter::Run(std::uint32_t from, std::uint32_t until) {
    next = from;
    for (int count = 0; next != until; ++count) {
      if (count == MAX_INSTRUCTIONS) {
        Fail("runs without end");
      }
      Step();
    }
  }

  std::uint32_t X86Interpreter::Get(Register name) const {
    return registers.at(static_cast<std::size_t>(name));
  }

  void X86Interpreter::Set(Register name, std::uint32_t value) {
    registers.at(static_cast<std::size_t>(name)) = value;
  }

  void X86Interpreter::PushFloat(double value) {
    if (floats.size() == FLOAT_REGISTERS) {
      Fail("uses too many floating-point registers");
    }
    floats.push_back(value);
  }

  double X86Interpreter::PopFloat() {
    const double value = Float(0);
    floats.pop_back();
    return value;
  }

  void X86Interpreter::Step() {
    current = next;
    unsigned opcode = Fetch<std::uint8_t>();
    if (opcode == 0xF3) {  // repeat
      if (Fetch<std::uint8_t>() != 0xA5) {
        Fail("is not known");
      }
      CopyWords();
      return;
    }
    const bool narrow = opcode == 0x66;  // 16-bit operands
    if (narrow) {
      opcode = Fetch<std::uint8_t>();
    }
    if (opcode == 0x0F) {
      RunTwoByte();
    } else if (opcode >= 0xD8 && opcode <= 0xDF) {
      RunFloat(opcode);
    } else {
      RunOneByte(opcode, narrow);
    }
  }

  // add, or, and, sub, xor, cmp, test, inc, dec and shl.
  bool X86Interpreter::RunArithmeticForm(unsigned opcode, bool narrow) {
    const unsigned low = opcode & 7U;
    if (opcode < 0x40 && low == 5) {  // the accumulator and a number
      RunArithmetic(opcode >> 3U, {}, FetchValue(narrow), narrow);
      return true;
    }
    if (opcode < 0x40 && (low == 1 || low == 3)) {
      const ModRm modRm = FetchModRm();
      const Operand reg{.index = modRm.reg};
      const Operand& target = low == 1 ? modRm.operand : reg;
      const Operand& source = low == 1 ? reg : modRm.operand;
      RunArithmetic(opcode >> 3U, target, Load(source, narrow), narrow);
      return true;
    }
    if (opcode >= 0x40 && opcode < 0x50) {
      RunCount(opcode < 0x48, {.index = low}, narrow);
      return true;
    }
    if (opcode == 0x81 || opcode == 0x83) {
      const ModRm modRm = FetchModRm();
      const std::uint32_t value =
          opcode == 0x81 ? FetchValue(narrow) : FetchSmall();
      RunArithmetic(modRm.reg, modRm.operand, value, narrow);
      return true;
    }
    if (opcode == 0xC1 || opcode == 0xD1) {
      const ModRm modRm = FetchModRm();
      const unsigned count = opcode == 0xD1 ? 1 : Fetch<std::uint8_t>() & 0x1FU;
      if (modRm.reg == 4 && !narrow && count != 0) {
        RunShiftLeft(modRm.operand, count);
        return true;
      }
    }
    return false;
  }

  bool X86Interpreter::RunTest(unsigned opcode, bool narrow) {
    if (opcode == 0x85) {
      const ModRm modRm = FetchModRm();
      const std::uint32_t value =
          Load(modRm.operand, narrow) & Load({.index = modRm.reg}, narrow);
      flags = {
          .zero = value == 0,
          .sign = (value >> (narrow ? 15U : 31U) & 1U) != 0,
      };
      return true;
    }
    // With a number, only for a register's second byte, such as AH.
    constexpr std::size_t FIRST_HIGH_BYTE = 4;
    if (opcode == 0xF6) {
      const ModRm modRm = FetchModRm();
      if (modRm.reg == 0 && !modRm.operand.inMemory &&
          modRm.operand.index >= FIRST_HIGH_BYTE) {
        const std::uint32_t value =
            registers.at(modRm.operand.index - FIRST_HIGH_BYTE) >> 8U &
            Fetch<std::uint8_t>();
        flags = {.zero = value == 0, .sign = (value >> 7U & 1U) != 0};
        return true;
      }
    }
    return false;
  }

  // mov and lea.
  bool X86Interpreter::RunMove(unsigned opcode, bool narrow) {
    if (opcode >= 0xB8 && opcode < 0xC0) {
      Store({.index = opcode & 7U}, FetchValue(narrow), narrow);
      return true;
    }
    if (opcode == 0xA1 || opcode == 0xA3) {  // the accumulator and memory
      const Operand place{.inMemory = true, .address = Fetch<std::uint32_t>()};
      const Operand accumulator{};
      const bool load = opcode == 0xA1;
      Store(load ? accumulator : place,
            Load(load ? place : accumulator, narrow), narrow);
      return true;
    }
    if (opcode != 0x89 && opcode != 0x8B && opcode != 0x8D && opcode != 0xC7) {
      return false;
    }
    const ModRm modRm = FetchModRm();
    const Operand reg{.index = modRm.reg};
    if (opcode == 0x89) {
      Store(modRm.operand, Load(reg, narrow), narrow);
    } else if (opcode == 0x8B) {
      Store(reg, Load(modRm.operand, narrow), narrow);
    } else if (opcode == 0x8D) {
      Store(reg, modRm.operand.address, false);
    } else if (modRm.reg == 0) {
      Store(modRm.operand, FetchValue(narrow), narrow);
    } else {
      return false;
    }
    return true;
  }

  // push, pop, call and ret, all of whole 32-bit words.
  bool X86Interpreter::RunStack(unsigned opcode) {
    const Operand lowRegister{.index = opcode & 7U};
    if (opcode >= 0x50 && opcode < 0x58) {
      Push(Load(lowRegister, false));
      return true;
    }
    if (opcode >= 0x58 && opcode < 0x60) {
      Store(lowRegister, Pop(), false);
      return true;
    }
    switch (opcode) {
      case 0x68:
        Push(Fetch<std::uint32_t>());
        return true;
      case 0x6A:
        Push(FetchSmall());
        return true;
      case 0xC2: {  // ret, taking its arguments off the stack
        const std::uint32_t bytes = Fetch<std::uint16_t>();
        next = Pop();
        Set(Register::ESP, Get(Register::ESP) + bytes);
        return true;
      }
      case 0xC3:
        next = Pop();
        return true;
      case 0xE8: {
        const auto offset = Fetch<std::uint32_t>();
        CallFunction(next + offset);
        return true;
      }
      default:
        return false;
    }
  }

  bool X86Interpreter::RunJump(unsigned opcode) {
    const bool conditional = opcode >= 0x70 && opcode < 0x80;
    if (conditional || opcode == 0xEB) {
      const std::uint32_t offset = FetchSmall();
      if (!conditional || Condition(opcode & 0xFU)) {
        next += offset;
      }
      return true;
    }
    if (opcode == 0xE9) {
      const auto offset = Fetch<std::uint32_t>();
      next += offset;
      return true;
    }
    return false;
  }

  void X86Interpreter::RunOneByte(unsigned opcode, bool narrow) {
    if (opcode == 0x90) {  // nop
      return;
    }
    if (opcode == 0xFF) {
      const ModRm modRm = FetchModRm();
      if (modRm.reg <= 1) {
        RunCount(modRm.reg == 0, modRm.operand, narrow);
        return;
      }
      if (modRm.reg == 4 && !narrow) {  // jmp, through a table
        next = Load(modRm.operand, false);
        return;
      }
    }
    if (RunArithmeticForm(opcode, narrow) || RunTest(opcode, narrow) ||
        RunMove(opcode, narrow) ||
        (!narrow && (RunStack(opcode) || RunJump(opcode)))) {
      return;
    }
    Fail("is not known");
  }

  void X86Interpreter::RunTwoByte() {
    const unsigned opcode = Fetch<std::uint8_t>();
    if (opcode >= 0x80 && opcode < 0x90) {  // jump if, far
      const auto offset = Fetch<std::uint32_t>();
      if (Condition(opcode & 0xFU)) {
        next += offset;
      }
      return;
    }
    if (opcode == 0xBF) {  // movsx from 16 bits
      const ModRm modRm = FetchModRm();
      Store(Operand{.index = modRm.reg},
            SignExtend16(Load(modRm.operand, true)), false);
      return;
    }
    Fail("is not known");
  }

  void X86Interpreter::RunArithmetic(unsigned operation, const Operand& target,
                                     std::uint32_t value, bool narrow) {
    const std::uint32_t mask = narrow ? 0xFFFFU : 0xFFFFFFFFU;
    const unsigned signBit = narrow ? 15 : 31;
    const std::uint32_t a = Load(target, narrow);
    const std::uint32_t b = value & mask;
    std::uint32_t result = 0;
    bool carry = false;
    std::uint32_t overflow = 0;
    switch (operation) {
      case 0:  // add
        result = (a + b) & mask;
        carry = result < a;
        overflow = ~(a ^ b) & (a ^ result);
        break;
      case 1:
        result = a | b;
        break;
      case 4:
        result = a & b;
        break;
      case 5:  // sub
      case 7:  // cmp: a sub that keeps only the flags
        result = (a - b) & mask;
        carry = a < b;
        overflow = (a ^ b) & (a ^ result);
        break;
      case 6:
        result = a ^ b;
        break;
      default:  // adc and sbb
        Fail("is not known");
    }
    flags = {
        .carry = carry,
        .zero = result == 0,
        .sign = (result >> signBit & 1U) != 0,
        .overflow = (overflow >> signBit & 1U) != 0,
    };
    if (operation != 7) {
      Store(target, result, narrow);
    }
  }

  // inc and dec: the carry stays as it was.
  void X86Interpreter::RunCount(bool up, const Operand& target, bool narrow) {
    const bool carry = flags.carry;
    RunArithmetic(up ? 0 : 5, target, 1, narrow);
    flags.carry = carry;
  }

  void X86Interpreter::RunShiftLeft(const Operand& target, unsigned count) {
    const std::uint32_t value = Load(target, false);
    const std::uint32_t shifted = value << count;
    flags = {
        .carry = (value >> (32 - count) & 1U) != 0,
        .zero = shifted == 0,
        .sign = shifted >> 31U != 0,
    };
    Store(target, shifted, false);
  }

  void X86Interpreter::RunFloat(unsigned opcode) {
    const unsigned second = memory->Read<std::uint8_t>(next);
    if (second >= 0xC0) {
      ++next;
      RunFloatRegisters(opcode, second);
    } else {
      RunFloatMemory(opcode, FetchModRm());
    }
  }

  void X86Interpreter::RunFloatMemory(unsigned opcode, const ModRm& modRm) {
    const std::uint32_t address = modRm.operand.address;
    const auto asFloat = [&] { return double{memory->Read<float>(address)}; };
    const auto asInteger = [&] {
      return static_cast<double>(memory->Read<std::int32_t>(address));
    };
    switch (opcode) {
      case 0xD8:
        if (modRm.reg == 3) {  // compare and pop
          CompareFloat(asFloat());
          PopFloat();
          return;
        }
        RunFloatArithmetic(modRm.reg, Float(0), asFloat());
        return;
      case 0xDA:
        RunFloatArithmetic(modRm.reg, Float(0), asInteger());
        return;
      case 0xDC:
        RunFloatArithmetic(modRm.reg, Float(0), memory->Read<double>(address));
        return;
      case 0xD9:
        if (modRm.reg == 0) {
          PushFloat(asFloat());
          return;
        }
        if (modRm.reg == 2 || modRm.reg == 3) {  // store; 3 also pops
          memory->Write(address, static_cast<float>(Float(0)));
          if (modRm.reg == 3) {
            PopFloat();
          }
          return;
        }
        break;
      case 0xDB:
        if (modRm.reg == 0) {
          PushFloat(asInteger());
          return;
        }
        break;
      case 0xDD:
        if (modRm.reg == 0) {
          PushFloat(memory->Read<double>(address));
          return;
        }
        if (modRm.reg == 3) {
          memory->Write(address, PopFloat());
          return;
        }
        break;
      default:
        break;
    }
    Fail("is not known");
  }

  void X86Interpreter::RunFloatRegisters(unsigned opcode, unsigned second) {
    const unsigned operation = second >> 3U & 7U;
    const std::size_t depth = second & 7U;
    if (opcode == 0xD8) {
      RunFloatArithmetic(operation, Float(0), Float(depth));
      return;
    }
    if (opcode == 0xDE && operation <= 1) {  // faddp, fmulp
      RunFloatArithmetic(operation, Float(depth), Float(0));
      PopFloat();
      return;
    }
    if (opcode == 0xDD && operation == 3) {  // fstp to a register
      Float(depth) = Float(0);
      PopFloat();
      return;
    }
    if (opcode == 0xDF && second == 0xE0) {  // fnstsw ax
      Store(Operand{}, floatStatus, true);
      return;
    }
    if (opcode == 0xD9) {
      if (operation == 0) {
        PushFloat(Float(depth));
        return;
      }
      if (operation == 1) {
        std::swap(Float(0), Float(depth));
        return;
      }
      double& top = Float(0);
      switch (second) {
        case 0xE0:
          top = -top;
          return;
        case 0xFA:
          top = std::sqrt(top);
          return;
        case 0xFE:
          top = math::Sin(top);
          return;
        case 0xFF:
          top = math::Cos(top);
          return;
        default:
          break;
      }
    }
    Fail("is not known");
  }

  void X86Interpreter::RunFloatArithmetic(unsigned operation, double& target,
                                          double value) {
    switch (operation) {
      case 0:
        target = target + value;
        return;
      case 1:
        target = target * value;
        return;
      case 4:
        target = target - value;
        return;
      case 5:
        target = value - target;
        return;
      case 6:
        target = target / value;
        return;
      case 7:
        target = value / target;
        return;
      default:
        Fail("is not known");
    }
  }

  // Compares the top register with the value.
  void X86Interpreter::CompareFloat(double value) {
    constexpr std::uint16_t LESS = 0x0100;
    constexpr std::uint16_t EQUAL = 0x4000;
    constexpr std::uint16_t NOT_COMPARABLE = 0x4500;
    const double top = Float(0);
    if (std::isnan(top) || std::isnan(value)) {
      floatStatus = NOT_COMPARABLE;
    } else if (top == value) {
      floatStatus = EQUAL;
    } else {
      floatStatus = top < value ? LESS : 0;
    }
  }

  void X86Interpreter::CallFunction(std::uint32_t function) {
    const auto found = replacements.find(function);
    if (found == replacements.end()) {
      Push(next);
      next = function;
      return;
    }
    found->second.native(*this);
    Set(Register::ESP, Get(Register::ESP) + found->second.argumentBytes);
  }

  // rep movsd: ECX words from ESI to EDI. The direction flag is never set.
  void X86Interpreter::CopyWords() {
    std::uint32_t from = Get(Register::ESI);
    std::uint32_t to = Get(Register::EDI);
    for (std::uint32_t left = Get(Register::ECX); left > 0; --left) {
      memory->Write(to, memory->Read<std::uint32_t>(from));
      from += 4;
      to += 4;
    }
    Set(Register::ESI, from);
    Set(Register::EDI, to);
    Set(Register::ECX, 0);
  }

  bool X86Interpreter::Condition(unsigned code) const {
    const bool less = flags.sign != flags.overflow;
    bool result = false;
    switch (code >> 1U) {
      case 0:
        result = flags.overflow;
        break;
      case 1:
        result = flags.carry;
        break;
      case 2:
        result = flags.zero;
        break;
      case 3:
        result = flags.carry || flags.zero;
        break;
      case 4:
        result = flags.sign;
        break;
      case 6:
        result = less;
        break;
      case 7:
        result = less || flags.zero;
        break;
      default:  // parity
        Fail("is not known");
    }
    // The odd codes are the opposites.
    return result != ((code & 1U) != 0);
  }

  std::uint32_t X86Interpreter::FetchSmall() {
    return SignExtend8(Fetch<std::uint8_t>());
  }

  std::uint32_t X86Interpreter::FetchValue(bool narrow) {
    return narrow ? Fetch<std::uint16_t>() : Fetch<std::uint32_t>();
  }

  X86Interpreter::ModRm X86Interpreter::FetchModRm() {
    const unsigned byte = Fetch<std::uint8_t>();
    const unsigned mod = byte >> 6U;
    const unsigned rm = byte & 7U;
    ModRm result{.reg = byte >> 3U & 7U};
    if (mod == 3) {
      result.operand.index = rm;
    } else {
      result.operand.inMemory = true;
      result.operand.address = FetchAddress(mod, rm);
    }
    return result;
  }

  // Base register + index register x 1, 2, 4 or 8 + a number, each of them
  // optional.
  std::uint32_t X86Interpreter::FetchAddress(unsigned mod, unsigned rm) {
    constexpr unsigned HAS_INDEX = 4;
    constexpr unsigned NO_INDEX = 4;
    constexpr unsigned NO_BASE = 5;
    unsigned base = rm;
    std::uint32_t address = 0;
    if (rm == HAS_INDEX) {
      const unsigned byte = Fetch<std::uint8_t>();
      const unsigned index = byte >> 3U & 7U;
      base = byte & 7U;
      if (index != NO_INDEX) {
        address = registers.at(index) << (byte >> 6U);
      }
    }
    if (mod == 0 && base == NO_BASE) {
      return address + Fetch<std::uint32_t>();
    }
    address += registers.at(base);
    if (mod == 1) {
      address += FetchSmall();
    } else if (mod == 2) {
      address += Fetch<std::uint32_t>();
    }
    return address;
  }

  std::uint32_t X86Interpreter::Load(const Operand& operand,
                                     bool narrow) const {
    if (!operand.inMemory) {
      const std::uint32_t value = registers.at(operand.index);
      return narrow ? value & 0xFFFFU : value;
    }
    return narrow ? memory->Read<std::uint16_t>(operand.address)
                  : memory->Read<std::uint32_t>(operand.address);
  }

  void X86Interpreter::Store(const Operand& operand, std::uint32_t value,
                             bool narrow) {
    if (!operand.inMemory) {
      std::uint32_t& target = registers.at(operand.index);
      target = narrow ? (target & 0xFFFF0000U) | (value & 0xFFFFU) : value;
    } else if (narrow) {
      memory->Write(operand.address, static_cast<std::uint16_t>(value));
    } else {
      memory->Write(operand.address, value);
    }
  }

  void X86Interpreter::Push(std::uint32_t value) {
    const std::uint32_t top = Get(Register::ESP) - 4;
    Set(Register::ESP, top);
    memory->Write(top, value);
  }

  std::uint32_t X86Interpreter::Pop() {
    const std::uint32_t top = Get(Register::ESP);
    Set(Register::ESP, top + 4);
    return memory->Read<std::uint32_t>(top);
  }

  // The register this deep in the stack: 0 is the top.
  double& X86Interpreter::Float(std::size_t depth) {
    if (depth >= floats.size()) {
      Fail("uses an empty floating-point register");
    }
    return floats.at(floats.size() - 1 - depth);
  }

  void X86Interpreter::Fail(std::string_view why) const {
    throw DataError(
        std::format("the program's instruction at {:#x} {}", current, why));
  }

}  // namespace ace::assets::extractor
