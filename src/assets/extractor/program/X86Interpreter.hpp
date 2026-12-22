#pragma once

#include "assets/extractor/program/ProgramMemory.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <string_view>
#include <vector>

namespace ace::assets::extractor {

  // Runs a piece of a 32-bit Windows program: the instructions the
  // original's course functions use, and no others. Anything else stops it
  // with a DataError that names the instruction's address.
  //
  // Floating point works like the original's: every result is rounded to
  // double (the original runs at 53 bits, docs/original.md) and to float
  // where the program stores a float.
  class X86Interpreter {
  public:
    enum class Register : std::uint8_t {
      EAX,
      ECX,
      EDX,
      EBX,
      ESP,
      EBP,
      ESI,
      EDI,
    };

    // Our own code in place of a function of the program. It finds its
    // arguments with Argument.
    using Native = std::function<void(X86Interpreter&)>;

    // Works on the memory it is given, which must outlive it.
    explicit X86Interpreter(ProgramMemory& memory);

    // Calls to the function at this address run the native code instead.
    // argumentBytes is what the original takes off the stack when it
    // returns: 0 when its caller does.
    void Replace(std::uint32_t function, std::uint32_t argumentBytes,
                 Native native);

    // Calls a function of the program and runs it to its return.
    void Call(std::uint32_t function);

    // Runs from one address until another is reached.
    void Run(std::uint32_t from, std::uint32_t until);

    // For native code: the argument at this place, counted in 32-bit words.
    template <typename T>
    [[nodiscard]] T Argument(std::uint32_t word) const {
      return memory->Read<T>(Get(Register::ESP) + 4 * word);
    }

    [[nodiscard]] std::uint32_t Get(Register name) const;
    void Set(Register name, std::uint32_t value);

    // The floating-point registers, used as a stack.
    void PushFloat(double value);
    double PopFloat();

  private:
    // An instruction's operand: a register or a place in memory.
    struct Operand {
      bool inMemory = false;
      std::uint32_t address = 0;
      std::size_t index = 0;
    };
    // The byte after most opcodes: an operand and a register, or an
    // operand and more of the opcode.
    struct ModRm {
      Operand operand;
      unsigned reg = 0;
    };
    struct Replacement {
      std::uint32_t argumentBytes = 0;
      Native native;
    };
    struct Flags {
      bool carry = false;
      bool zero = false;
      bool sign = false;
      bool overflow = false;
    };

    void Step();
    void RunOneByte(unsigned opcode, bool narrow);
    void RunTwoByte();
    // Each runs the instruction and returns true if it is one of its own.
    bool RunArithmeticForm(unsigned opcode, bool narrow);
    bool RunTest(unsigned opcode, bool narrow);
    bool RunMove(unsigned opcode, bool narrow);
    bool RunStack(unsigned opcode);
    bool RunJump(unsigned opcode);

    void RunArithmetic(unsigned operation, const Operand& target,
                       std::uint32_t value, bool narrow);
    void RunCount(bool up, const Operand& target, bool narrow);
    void RunShiftLeft(const Operand& target, unsigned count);
    void RunFloat(unsigned opcode);
    void RunFloatMemory(unsigned opcode, const ModRm& modRm);
    void RunFloatRegisters(unsigned opcode, unsigned second);
    void RunFloatArithmetic(unsigned operation, double& target, double value);
    void CompareFloat(double value);
    void CallFunction(std::uint32_t function);
    void CopyWords();
    [[nodiscard]] bool Condition(unsigned code) const;

    template <typename T>
    T Fetch() {
      const T value = memory->Read<T>(next);
      next += sizeof(T);
      return value;
    }
    // A signed byte as a 32-bit number.
    std::uint32_t FetchSmall();
    std::uint32_t FetchValue(bool narrow);
    ModRm FetchModRm();
    std::uint32_t FetchAddress(unsigned mod, unsigned rm);

    [[nodiscard]] std::uint32_t Load(const Operand& operand, bool narrow) const;
    void Store(const Operand& operand, std::uint32_t value, bool narrow);
    void Push(std::uint32_t value);
    std::uint32_t Pop();
    double& Float(std::size_t depth);

    [[noreturn]] void Fail(std::string_view why) const;

    ProgramMemory* memory;
    std::array<std::uint32_t, 8> registers{};
    Flags flags;
    std::vector<double> floats;
    // The result of the last floating-point comparison, as fnstsw gives it.
    std::uint16_t floatStatus = 0;
    std::map<std::uint32_t, Replacement> replacements;
    // The address of the instruction being run, and of what follows it.
    std::uint32_t current = 0;
    std::uint32_t next = 0;
  };

}  // namespace ace::assets::extractor
