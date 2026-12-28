#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

namespace luna_kunit {

struct CoreRegisters {
  std::uint64_t rax = 0;
  std::uint64_t rbx = 0;
  std::uint64_t rcx = 0;
  std::uint64_t rdx = 0;
  std::uint64_t rsi = 0;
  std::uint64_t rdi = 0;
  std::uint64_t r8 = 0;
  std::uint64_t r9 = 0;
  std::uint64_t r10 = 0;
  std::uint64_t r11 = 0;
  std::uint64_t rflags = 0;
};

static_assert(offsetof(CoreRegisters, rflags) == 80);
static_assert(sizeof(CoreRegisters) == 88);

enum class CoreFunction : std::uint8_t {
  kBitFind = 0,
  kBosu = 1,
  kBosuElement = 2,
  kBosuElementChain = 3,
  kBosuElementLabel = 4,
  kBosuElementsSpecification = 5,
  kBresenham = 8,
  kColorAlpha = 9,
  kColorAlphaInvert = 10,
  kIntegerToString = 13,
  kPageAlignUp = 14,
  kPageFromSize = 15,
  kStringCompare = 16,
  kStringCut = 17,
  kStringDigits = 18,
  kStringToFloat = 19,
  kStringToInteger = 20,
  kStringTrim = 21,
  kStringWordNext = 22,
  kTerminal = 23,
  kTerminalChar = 24,
  kTerminalClear = 25,
  kTerminalCursorDisable = 26,
  kTerminalCursorEnable = 27,
  kTerminalCursorSet = 28,
  kTerminalCursorSwitch = 29,
  kTerminalEmptyChar = 30,
  kTerminalEmptyLine = 31,
  kTerminalMatrix = 32,
  kTerminalNumber = 33,
  kTerminalScroll = 34,
  kTerminalScrollDown = 35,
  kTerminalScrollUp = 36,
  kTerminalString = 37,
  kValueToSize = 38,
  kXorshift32 = 39,
  kPanicFormat = 40,
};

bool LoadCoreLibrary(const std::string& path, std::uintptr_t base_address, std::string& error);
CoreRegisters InvokeCoreFunction(CoreFunction function, const CoreRegisters& input);

}  // namespace luna_kunit
