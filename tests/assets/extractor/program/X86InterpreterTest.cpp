#include "assets/extractor/program/X86Interpreter.hpp"
#include "assets/files/DataError.hpp"
#include "math/numbers/Trigonometry.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

using ace::assets::DataError;
using ace::assets::extractor::ProgramMemory;
using ace::assets::extractor::X86Interpreter;
using Catch::Matchers::ContainsSubstring;
using Register = ace::assets::extractor::X86Interpreter::Register;

namespace {

  using Code = std::vector<std::uint8_t>;

  constexpr std::uint32_t CODE = 0x401000;
  constexpr std::uint32_t DATA = 0x402000;

  // A Windows program with this code at CODE and a page of zeros at DATA.
  ProgramMemory MakeProgram(const Code& code) {
    constexpr std::size_t HEADERS = 0x200;
    std::vector<std::uint8_t> file(HEADERS);
    const auto put = [&file](std::size_t at, std::uint32_t value) {
      for (std::size_t i = 0; i < 4; ++i) {
        file.at(at + i) = static_cast<std::uint8_t>(value >> 8 * i);
      }
    };
    constexpr std::size_t PE = 0x40;
    constexpr std::size_t OPTIONAL = PE + 24;
    constexpr std::size_t OPTIONAL_SIZE = 0xE0;
    constexpr std::size_t SECTION = OPTIONAL + OPTIONAL_SIZE;
    put(0, 0x5A4D);  // MZ
    put(0x3C, PE);
    put(PE, 0x4550);  // PE
    put(PE + 4, 1U << 16U | 0x14CU);
    put(PE + 20, OPTIONAL_SIZE);
    put(OPTIONAL, 0x10B);
    put(OPTIONAL + 28, 0x400000);
    put(OPTIONAL + 56, 0x3000);
    put(SECTION + 8, static_cast<std::uint32_t>(code.size()));
    put(SECTION + 12, 0x1000);
    put(SECTION + 16, 0x200);
    put(SECTION + 20, HEADERS);
    file.insert(file.end(), code.begin(), code.end());
    file.resize(HEADERS + 0x200);
    return ProgramMemory(file);
  }

}  // namespace

TEST_CASE("a loop runs to its end and returns") {
  // xor eax, eax; mov ecx, 5; again: add eax, ecx; dec ecx; jne again; ret
  ProgramMemory memory = MakeProgram({
      0x31,
      0xC0,
      0xB9,
      0x05,
      0x00,
      0x00,
      0x00,
      0x01,
      0xC8,
      0x49,
      0x75,
      0xFB,
      0xC3,
  });
  X86Interpreter x86(memory);
  x86.Call(CODE);
  CHECK(x86.Get(Register::EAX) == 15);
  CHECK(x86.Get(Register::ESP) == ProgramMemory::STACK_TOP);
}

TEST_CASE("comparisons tell signed from unsigned, at 16 bits too") {
  // mov ax, -1; cmp ax, 1; <jump> +5; mov ecx, 1; ret
  const auto jumps = [](std::uint8_t jump) {
    ProgramMemory memory = MakeProgram({
        0x66,
        0xB8,
        0xFF,
        0xFF,
        0x66,
        0x83,
        0xF8,
        0x01,
        jump,
        0x05,
        0xB9,
        0x01,
        0x00,
        0x00,
        0x00,
        0xC3,
    });
    X86Interpreter x86(memory);
    x86.Call(CODE);
    return x86.Get(Register::ECX) == 0;
  };
  CHECK(jumps(0x7C));        // jl
  CHECK(jumps(0x7E));        // jle
  CHECK_FALSE(jumps(0x7D));  // jge
  CHECK_FALSE(jumps(0x7F));  // jg
  CHECK(jumps(0x77));        // ja
  CHECK_FALSE(jumps(0x72));  // jb
  CHECK(jumps(0x75));        // jne
  CHECK_FALSE(jumps(0x74));  // je
  CHECK(jumps(0x78));        // js
  CHECK_FALSE(jumps(0x79));  // jns
}

TEST_CASE("addresses add a base, a scaled index and a number") {
  // mov ecx, DATA; mov edx, 3; lea eax, [ecx + 4*edx + 8];
  // mov dword [4*edx + DATA], 77; mov ebx, [ecx + 12];
  // movsx esi, word [DATA + 0x100]; ret
  ProgramMemory memory = MakeProgram({
      0xB9, 0x00, 0x20, 0x40, 0x00, 0xBA, 0x03, 0x00, 0x00, 0x00, 0x8D, 0x44,
      0x91, 0x08, 0xC7, 0x04, 0x95, 0x00, 0x20, 0x40, 0x00, 0x4D, 0x00, 0x00,
      0x00, 0x8B, 0x59, 0x0C, 0x0F, 0xBF, 0x35, 0x00, 0x21, 0x40, 0x00, 0xC3,
  });
  memory.Write(DATA + 0x100, std::int16_t{-2});
  X86Interpreter x86(memory);
  x86.Call(CODE);
  CHECK(x86.Get(Register::EAX) == DATA + 20);
  CHECK(x86.Get(Register::EBX) == 77);
  CHECK(x86.Get(Register::ESI) == 0xFFFFFFFE);
}

TEST_CASE("rep movsd copies words") {
  // mov esi, DATA; mov edi, DATA + 16; mov ecx, 3; rep movsd; ret
  ProgramMemory memory = MakeProgram({
      0xBE,
      0x00,
      0x20,
      0x40,
      0x00,
      0xBF,
      0x10,
      0x20,
      0x40,
      0x00,
      0xB9,
      0x03,
      0x00,
      0x00,
      0x00,
      0xF3,
      0xA5,
      0xC3,
  });
  for (std::uint32_t i = 0; i < 4; ++i) {
    memory.Write(DATA + 4 * i, i + 1);
  }
  X86Interpreter x86(memory);
  x86.Call(CODE);
  CHECK(memory.Read<std::uint32_t>(DATA + 24) == 3);
  CHECK(memory.Read<std::uint32_t>(DATA + 28) == 0);
  CHECK(x86.Get(Register::ESI) == DATA + 12);
  CHECK(x86.Get(Register::EDI) == DATA + 28);
  CHECK(x86.Get(Register::ECX) == 0);
}

TEST_CASE("floating point rounds to double, and to float when stored") {
  SECTION("a product, stored as float and used as double") {
    // fld float [DATA]; fmul double [DATA + 8]; fst float [DATA + 16];
    // fsubr double [DATA + 24]; fstp double [DATA + 32]; ret
    ProgramMemory memory = MakeProgram({
        0xD9, 0x05, 0x00, 0x20, 0x40, 0x00, 0xDC, 0x0D, 0x08, 0x20, 0x40,
        0x00, 0xD9, 0x15, 0x10, 0x20, 0x40, 0x00, 0xDC, 0x2D, 0x18, 0x20,
        0x40, 0x00, 0xDD, 0x1D, 0x20, 0x20, 0x40, 0x00, 0xC3,
    });
    memory.Write(DATA, 0.1f);
    memory.Write(DATA + 8, 3.7);
    memory.Write(DATA + 24, 1.0);
    X86Interpreter x86(memory);
    x86.Call(CODE);
    const double product = double{0.1f} * 3.7;
    CHECK(memory.Read<float>(DATA + 16) == static_cast<float>(product));
    CHECK(memory.Read<double>(DATA + 32) == 1.0 - product);
  }
  SECTION("no more than 53 bits between instructions") {
    // fld double [DATA]; fadd double [DATA + 8]; fsub double [DATA];
    // fstp double [DATA + 16]; ret
    ProgramMemory memory = MakeProgram({
        0xDD, 0x05, 0x00, 0x20, 0x40, 0x00, 0xDC, 0x05, 0x08,
        0x20, 0x40, 0x00, 0xDC, 0x25, 0x00, 0x20, 0x40, 0x00,
        0xDD, 0x1D, 0x10, 0x20, 0x40, 0x00, 0xC3,
    });
    memory.Write(DATA, 1.0);
    memory.Write(DATA + 8, 0x1p-60);
    memory.Write(DATA + 16, 5.0);
    X86Interpreter x86(memory);
    x86.Call(CODE);
    CHECK(memory.Read<double>(DATA + 16) == 0.0);
  }
  SECTION("the register stack, sine, cosine and square root") {
    // fld float [DATA]; fld st0; fsin; fxch st1; fcos; faddp st1; fsqrt;
    // fchs; fstp double [DATA + 8]; ret
    ProgramMemory memory = MakeProgram({
        0xD9, 0x05, 0x00, 0x20, 0x40, 0x00, 0xD9, 0xC0, 0xD9,
        0xFE, 0xD9, 0xC9, 0xD9, 0xFF, 0xDE, 0xC1, 0xD9, 0xFA,
        0xD9, 0xE0, 0xDD, 0x1D, 0x08, 0x20, 0x40, 0x00, 0xC3,
    });
    memory.Write(DATA, 0.5f);
    X86Interpreter x86(memory);
    x86.Call(CODE);
    CHECK(memory.Read<double>(DATA + 8) ==
          -std::sqrt(ace::math::Sin(0.5) + ace::math::Cos(0.5)));
    CHECK_THROWS_AS(x86.PopFloat(), DataError);
  }
}

TEST_CASE("floating-point comparisons reach the processor's flags") {
  // fld float [DATA]; fcomp float [DATA + 4]; fnstsw ax; test ah, 40h; ret
  const auto status = [](float a, float b) {
    ProgramMemory memory = MakeProgram({
        0xD9,
        0x05,
        0x00,
        0x20,
        0x40,
        0x00,
        0xD8,
        0x1D,
        0x04,
        0x20,
        0x40,
        0x00,
        0xDF,
        0xE0,
        0xF6,
        0xC4,
        0x40,
        0xC3,
    });
    memory.Write(DATA, a);
    memory.Write(DATA + 4, b);
    X86Interpreter x86(memory);
    x86.Call(CODE);
    return x86.Get(Register::EAX);
  };
  CHECK(status(1.0f, 1.0f) == 0x4000);
  CHECK(status(1.0f, 2.0f) == 0x0100);
  CHECK(status(2.0f, 1.0f) == 0);
  CHECK(status(std::nanf(""), 1.0f) == 0x4500);
}

TEST_CASE("a call runs a function or our code in its place") {
  // push 5; call +1; ret; function: push ebp; mov ebp, esp;
  // mov eax, [ebp + 8]; shl eax, 3; pop ebp; ret 4
  const Code code{
      0x6A, 0x05, 0xE8, 0x01, 0x00, 0x00, 0x00, 0xC3, 0x55, 0x89, 0xE5,
      0x8B, 0x45, 0x08, 0xC1, 0xE0, 0x03, 0x5D, 0xC2, 0x04, 0x00,
  };
  constexpr std::uint32_t FUNCTION = CODE + 8;
  ProgramMemory memory = MakeProgram(code);
  X86Interpreter x86(memory);
  SECTION("the program's function") {
    x86.Call(CODE);
    CHECK(x86.Get(Register::EAX) == 40);
  }
  SECTION("our code, with the same arguments") {
    x86.Replace(FUNCTION, 4, [](X86Interpreter& self) {
      self.Set(Register::EAX, self.Argument<std::uint32_t>(0) + 1);
    });
    x86.Call(CODE);
    CHECK(x86.Get(Register::EAX) == 6);
  }
  CHECK(x86.Get(Register::ESP) == ProgramMemory::STACK_TOP);
}

TEST_CASE("a jump table picks a case") {
  // mov eax, 1; jmp [4*eax + DATA]; mov ecx, 9; ret
  ProgramMemory memory = MakeProgram({
      0xB8,
      0x01,
      0x00,
      0x00,
      0x00,
      0xFF,
      0x24,
      0x85,
      0x00,
      0x20,
      0x40,
      0x00,
      0xB9,
      0x09,
      0x00,
      0x00,
      0x00,
      0xC3,
  });
  memory.Write(DATA + 4, CODE + 12);
  X86Interpreter x86(memory);
  x86.Call(CODE);
  CHECK(x86.Get(Register::ECX) == 9);
}

TEST_CASE("anything unexpected stops the program") {
  SECTION("an instruction we don't know, by its address") {
    ProgramMemory memory = MakeProgram({0x90, 0xCD, 0x80});  // nop; int 80h
    X86Interpreter x86(memory);
    CHECK_THROWS_WITH(x86.Call(CODE), ContainsSubstring("0x401001"));
  }
  SECTION("memory the program does not have") {
    // mov eax, [0x10]
    ProgramMemory memory = MakeProgram({0xA1, 0x10, 0x00, 0x00, 0x00, 0xC3});
    X86Interpreter x86(memory);
    CHECK_THROWS_AS(x86.Call(CODE), DataError);
  }
  SECTION("a loop without end") {
    ProgramMemory memory = MakeProgram({0xEB, 0xFE});  // jmp to itself
    X86Interpreter x86(memory);
    CHECK_THROWS_WITH(x86.Call(CODE), ContainsSubstring("without end"));
  }
  SECTION("a file that is not a program") {
    CHECK_THROWS_AS(ProgramMemory(Code(1000)), DataError);
    CHECK_THROWS_AS(ProgramMemory(Code{'M', 'Z'}), DataError);
  }
}
