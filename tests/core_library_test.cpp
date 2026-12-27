#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>

#include "luna_kunit/assertion.hpp"
#include "luna_kunit/library_loader.hpp"
#include "luna_kunit/test_case.hpp"

extern "C" {
// NOLINTBEGIN(cppcoreguidelines-avoid-non-const-global-variables)
std::array<std::uint64_t, 256> luna_kunit_pixel_x = {};
std::array<std::uint64_t, 256> luna_kunit_pixel_y = {};
std::uint64_t luna_kunit_pixel_count = 0;
// NOLINTEND(cppcoreguidelines-avoid-non-const-global-variables)

void LunaPixelRecorder();
}

namespace {

using luna_kunit::CoreFunction;
using luna_kunit::CoreRegisters;

std::uint64_t AddressOf(const void* pointer) { return std::bit_cast<std::uint64_t>(pointer); }

std::uint64_t CarryFlag(const CoreRegisters& registers) { return registers.rflags & 1U; }

CoreRegisters Invoke(CoreFunction function, const CoreRegisters& registers = {}) {
  return luna_kunit::InvokeCoreFunction(function, registers);
}

struct ValueCase {
  std::uint64_t input;
  std::uint64_t expected;
};

struct Line {
  std::uint64_t x1;
  std::uint64_t y1;
  std::uint64_t x2;
  std::uint64_t y2;
};

constexpr std::size_t kTerminalWidthPixels = 12;
constexpr std::size_t kTerminalHeightPixels = 24;
constexpr std::size_t kTerminalWidthBytes = kTerminalWidthPixels * sizeof(std::uint32_t);
constexpr std::size_t kFontWidthPixels = 6;
constexpr std::size_t kFontHeightPixels = 12;
constexpr std::uint32_t kTerminalForegroundColor = 0x00A1B2C3U;
constexpr std::uint32_t kTerminalBackgroundColor = 0x11223344U;
constexpr std::uint32_t kTerminalCursorBackgroundColor = 0x11DDCCBBU;

struct TerminalState {
  std::uint64_t width;
  std::uint64_t height;
  std::uint64_t address;
  std::uint64_t size_byte;
  std::uint64_t scanline_byte;
  std::uint64_t pointer;
  std::uint64_t width_char;
  std::uint64_t height_char;
  std::uint64_t scanline_char;
  std::uint32_t cursor_x;
  std::uint32_t cursor_y;
  std::uint64_t lock;
  std::uint32_t foreground_color;
  std::uint32_t background_color;
};
static_assert(sizeof(TerminalState) == 96);
static_assert(offsetof(TerminalState, cursor_x) == 72);
static_assert(offsetof(TerminalState, lock) == 80);
static_assert(offsetof(TerminalState, background_color) == 92);

using TerminalPixels = std::array<std::uint32_t, kTerminalWidthPixels * kTerminalHeightPixels>;

std::array<std::uint8_t, 4> ColorBytes(std::uint32_t color) {
  return {static_cast<std::uint8_t>(color), static_cast<std::uint8_t>(color >> 8U),
          static_cast<std::uint8_t>(color >> 16U), static_cast<std::uint8_t>(color >> 24U)};
}

void InitializeTerminal(TerminalState& terminal, TerminalPixels& pixels) {
  pixels.fill(0xDEADBEEFU);
  terminal = {};
  terminal.width = static_cast<std::uint64_t>(kTerminalWidthPixels);
  terminal.height = static_cast<std::uint64_t>(kTerminalHeightPixels);
  terminal.address = AddressOf(pixels.data());
  terminal.size_byte = static_cast<std::uint64_t>(pixels.size() * sizeof(std::uint32_t));
  terminal.scanline_byte = static_cast<std::uint64_t>(kTerminalWidthBytes);
  terminal.foreground_color = kTerminalForegroundColor;
  terminal.background_color = kTerminalBackgroundColor;

  CoreRegisters input;
  input.r8 = AddressOf(&terminal);
  static_cast<void>(Invoke(CoreFunction::kTerminal, input));
}

}  // namespace

LUNA_KUNIT_TEST(LibraryCore, PageAlignUp) {
  constexpr std::array<ValueCase, 6> kCases = {
      ValueCase{.input = 0, .expected = 0},
      ValueCase{.input = 1, .expected = 0x1000},
      ValueCase{.input = 0xFFF, .expected = 0x1000},
      ValueCase{.input = 0x1000, .expected = 0x1000},
      ValueCase{.input = 0x1234, .expected = 0x2000},
      ValueCase{.input = 0x0000700000001234ULL, .expected = 0x0000700000002000ULL},
  };
  for (const ValueCase& test_case : kCases) {
    CoreRegisters input;
    input.rdi = test_case.input;
    const CoreRegisters output = Invoke(CoreFunction::kPageAlignUp, input);
    LUNA_KUNIT_EXPECT_EQ(output.rdi, test_case.expected);
  }
}

LUNA_KUNIT_TEST(LibraryCore, PageFromSize) {
  constexpr std::array<ValueCase, 8> kCases = {
      ValueCase{.input = 0, .expected = 0},      ValueCase{.input = 1, .expected = 1},
      ValueCase{.input = 4095, .expected = 1},   ValueCase{.input = 4096, .expected = 1},
      ValueCase{.input = 4097, .expected = 2},   ValueCase{.input = 8192, .expected = 2},
      ValueCase{.input = 65536, .expected = 16}, ValueCase{.input = 0x12345, .expected = 19},
  };
  for (const ValueCase& test_case : kCases) {
    CoreRegisters input;
    input.rcx = test_case.input;
    const CoreRegisters output = Invoke(CoreFunction::kPageFromSize, input);
    LUNA_KUNIT_EXPECT_EQ(output.rcx, test_case.expected);
  }
}

LUNA_KUNIT_TEST(LibraryCore, StringCompare) {
  const std::string kLeft = "luna";
  const std::string kRight = "lunar";
  const std::string kOther = "lune";

  CoreRegisters equal_input;
  equal_input.rsi = AddressOf(kLeft.c_str());
  equal_input.rdi = AddressOf(kRight.c_str());
  equal_input.rcx = 4;
  LUNA_KUNIT_EXPECT_EQ(CarryFlag(Invoke(CoreFunction::kStringCompare, equal_input)), 0U);

  CoreRegisters different_input;
  different_input.rsi = AddressOf(kLeft.c_str());
  different_input.rdi = AddressOf(kOther.c_str());
  different_input.rcx = 4;
  LUNA_KUNIT_EXPECT_EQ(CarryFlag(Invoke(CoreFunction::kStringCompare, different_input)), 1U);
}

LUNA_KUNIT_TEST(LibraryCore, StringDigits) {
  const std::string kDigits = "0123456789";
  const std::string kMixed = "12a4";

  CoreRegisters digits_input;
  digits_input.rsi = AddressOf(kDigits.c_str());
  digits_input.rcx = 10;
  LUNA_KUNIT_EXPECT_EQ(CarryFlag(Invoke(CoreFunction::kStringDigits, digits_input)), 0U);

  CoreRegisters mixed_input;
  mixed_input.rsi = AddressOf(kMixed.c_str());
  mixed_input.rcx = 4;
  LUNA_KUNIT_EXPECT_EQ(CarryFlag(Invoke(CoreFunction::kStringDigits, mixed_input)), 1U);
}

LUNA_KUNIT_TEST(LibraryCore, StringCut) {
  const std::string kText = "abc:def";
  const std::array<char, 5> kTerminated = {'a', 'b', 'c', '\0', 'd'};

  CoreRegisters found_input;
  found_input.rax = static_cast<std::uint64_t>(':');
  found_input.rsi = AddressOf(kText.c_str());
  found_input.rcx = 7;
  const CoreRegisters found = Invoke(CoreFunction::kStringCut, found_input);
  LUNA_KUNIT_EXPECT_EQ(CarryFlag(found), 0U);
  LUNA_KUNIT_EXPECT_EQ(found.rcx, 3U);

  CoreRegisters missing_input;
  missing_input.rax = static_cast<std::uint64_t>(':');
  missing_input.rsi = AddressOf(kText.c_str());
  missing_input.rcx = 3;
  const CoreRegisters missing = Invoke(CoreFunction::kStringCut, missing_input);
  LUNA_KUNIT_EXPECT_EQ(CarryFlag(missing), 1U);
  LUNA_KUNIT_EXPECT_EQ(missing.rcx, 3U);

  CoreRegisters terminated_input;
  terminated_input.rax = static_cast<std::uint64_t>(':');
  terminated_input.rsi = AddressOf(kTerminated.data());
  terminated_input.rcx = 5;
  const CoreRegisters terminated = Invoke(CoreFunction::kStringCut, terminated_input);
  LUNA_KUNIT_EXPECT_EQ(CarryFlag(terminated), 0U);
  LUNA_KUNIT_EXPECT_EQ(terminated.rcx, 3U);
}

LUNA_KUNIT_TEST(LibraryCore, StringTrim) {
  const std::string padded = "  hello\t ";
  CoreRegisters padded_input;
  padded_input.rsi = AddressOf(padded.c_str());
  padded_input.rcx = padded.size();
  const CoreRegisters padded_output = Invoke(CoreFunction::kStringTrim, padded_input);
  LUNA_KUNIT_EXPECT_EQ(CarryFlag(padded_output), 0U);
  LUNA_KUNIT_EXPECT_EQ(padded_output.rcx, 5U);
  LUNA_KUNIT_EXPECT_EQ(padded_output.rsi, AddressOf(padded.c_str()) + 2U);

  const std::string whitespace = " \t ";
  CoreRegisters whitespace_input;
  whitespace_input.rsi = AddressOf(whitespace.c_str());
  whitespace_input.rcx = whitespace.size();
  const CoreRegisters whitespace_output = Invoke(CoreFunction::kStringTrim, whitespace_input);
  LUNA_KUNIT_EXPECT_EQ(CarryFlag(whitespace_output), 1U);

  CoreRegisters empty_input;
  empty_input.rsi = AddressOf(whitespace.c_str());
  empty_input.rcx = 0;
  LUNA_KUNIT_EXPECT_EQ(CarryFlag(Invoke(CoreFunction::kStringTrim, empty_input)), 1U);
}

LUNA_KUNIT_TEST(LibraryCore, StringWordNext) {
  const std::string kText = "abc:def";
  const std::string kNoSeparator = "abcdef";
  const std::string kLeading = ":abc";

  CoreRegisters found_input;
  found_input.rax = static_cast<std::uint64_t>(':');
  found_input.rsi = AddressOf(kText.c_str());
  found_input.rcx = 7;
  const CoreRegisters found = Invoke(CoreFunction::kStringWordNext, found_input);
  LUNA_KUNIT_EXPECT_EQ(CarryFlag(found), 0U);
  LUNA_KUNIT_EXPECT_EQ(found.rbx, 3U);

  CoreRegisters missing_input;
  missing_input.rax = static_cast<std::uint64_t>(':');
  missing_input.rsi = AddressOf(kNoSeparator.c_str());
  missing_input.rcx = 6;
  const CoreRegisters missing = Invoke(CoreFunction::kStringWordNext, missing_input);
  LUNA_KUNIT_EXPECT_EQ(CarryFlag(missing), 1U);
  LUNA_KUNIT_EXPECT_EQ(missing.rbx, 6U);

  CoreRegisters leading_input;
  leading_input.rax = static_cast<std::uint64_t>(':');
  leading_input.rsi = AddressOf(kLeading.c_str());
  leading_input.rcx = 4;
  leading_input.rbx = 99;
  const CoreRegisters leading = Invoke(CoreFunction::kStringWordNext, leading_input);
  LUNA_KUNIT_EXPECT_EQ(CarryFlag(leading), 0U);
  LUNA_KUNIT_EXPECT_EQ(leading.rbx, 0U);
}

LUNA_KUNIT_TEST(LibraryCore, StringToInteger) {
  const std::string kNumber = "12345";
  CoreRegisters input;
  input.rsi = AddressOf(kNumber.c_str());
  input.rbx = 5;
  LUNA_KUNIT_EXPECT_EQ(Invoke(CoreFunction::kStringToInteger, input).rax, 12345U);

  const std::string kZero = "0";
  CoreRegisters zero_input;
  zero_input.rsi = AddressOf(kZero.c_str());
  zero_input.rbx = 1;
  LUNA_KUNIT_EXPECT_EQ(Invoke(CoreFunction::kStringToInteger, zero_input).rax, 0U);

  const std::string kLarge = "9876543210";
  CoreRegisters large_input;
  large_input.rsi = AddressOf(kLarge.c_str());
  large_input.rbx = 10;
  LUNA_KUNIT_EXPECT_EQ(Invoke(CoreFunction::kStringToInteger, large_input).rax, 9876543210ULL);
}

LUNA_KUNIT_TEST(LibraryCore, StringToFloat) {
  struct FloatCase {
    const char* text;
    std::size_t length;
    double expected;
  };
  const std::array<FloatCase, 5> kCases = {
      FloatCase{.text = "12", .length = 2, .expected = 12.0},
      FloatCase{.text = "12,34", .length = 5, .expected = 12.34},
      FloatCase{.text = "0,5", .length = 3, .expected = 0.5},
      FloatCase{.text = ",25", .length = 3, .expected = 0.25},
      FloatCase{.text = "", .length = 0, .expected = 0.0},
  };
  for (const FloatCase& test_case : kCases) {
    CoreRegisters input;
    input.rsi = AddressOf(test_case.text);
    input.rcx = test_case.length;
    const CoreRegisters output = Invoke(CoreFunction::kStringToFloat, input);
    const auto value = std::bit_cast<double>(output.rax);
    LUNA_KUNIT_EXPECT_TRUE(std::fabs(value - test_case.expected) < 1e-9);
  }
}

LUNA_KUNIT_TEST(LibraryCore, ValueToSize) {
  struct SizeCase {
    std::uint64_t value;
    std::uint64_t whole;
    std::uint64_t unit;
    std::uint64_t percent;
  };
  const std::array<SizeCase, 6> kCases = {
      SizeCase{.value = 0, .whole = 0, .unit = 0, .percent = 0},
      SizeCase{.value = 512, .whole = 512, .unit = 0, .percent = 0},
      SizeCase{.value = 1024, .whole = 1, .unit = 1, .percent = 0},
      SizeCase{.value = 1536, .whole = 1, .unit = 1, .percent = 50},
      SizeCase{.value = 1048576, .whole = 1, .unit = 2, .percent = 0},
      SizeCase{.value = 2621440, .whole = 2, .unit = 2, .percent = 50},
  };
  for (const SizeCase& test_case : kCases) {
    CoreRegisters input;
    input.rax = test_case.value;
    const CoreRegisters output = Invoke(CoreFunction::kValueToSize, input);
    LUNA_KUNIT_EXPECT_EQ(output.rax, test_case.whole);
    LUNA_KUNIT_EXPECT_EQ(output.rbx, test_case.unit);
    LUNA_KUNIT_EXPECT_EQ(output.rdx, test_case.percent);
  }
}

LUNA_KUNIT_TEST(LibraryCore, Xorshift32) {
  constexpr std::array<ValueCase, 4> kCases = {
      ValueCase{.input = 0, .expected = 0},
      ValueCase{.input = 1, .expected = 0x42021},
      ValueCase{.input = 0x12345678, .expected = 0x87985AA5},
      ValueCase{.input = 0xDEADBEEF, .expected = 0x477D20B7},
  };
  for (const ValueCase& test_case : kCases) {
    CoreRegisters input;
    input.rax = test_case.input;
    const CoreRegisters output = Invoke(CoreFunction::kXorshift32, input);
    LUNA_KUNIT_EXPECT_EQ(output.rax, test_case.expected);
  }
}

LUNA_KUNIT_TEST(LibraryCore, IntegerToString) {
  struct FormatCase {
    std::uint64_t value;
    std::uint64_t base;
    std::uint64_t width;
    char prefix;
    std::string expected;
  };
  const std::array<FormatCase, 5> kCases = {
      FormatCase{.value = 42, .base = 10, .width = 0, .prefix = '0', .expected = "42"},
      FormatCase{.value = 42, .base = 10, .width = 5, .prefix = '0', .expected = "00042"},
      FormatCase{.value = 255, .base = 16, .width = 0, .prefix = '0', .expected = "FF"},
      FormatCase{.value = 5, .base = 2, .width = 8, .prefix = '0', .expected = "00000101"},
      FormatCase{.value = 42, .base = 10, .width = 5, .prefix = ' ', .expected = "   42"},
  };
  for (const FormatCase& test_case : kCases) {
    std::array<char, 64> buffer = {};
    CoreRegisters input;
    input.rax = test_case.value;
    input.rbx = test_case.base;
    input.rcx = test_case.width;
    input.rdx = static_cast<std::uint64_t>(static_cast<std::uint8_t>(test_case.prefix));
    input.rdi = AddressOf(buffer.data());
    const CoreRegisters output = Invoke(CoreFunction::kIntegerToString, input);
    LUNA_KUNIT_EXPECT_EQ(CarryFlag(output), 0U);
    LUNA_KUNIT_EXPECT_EQ(output.rcx, test_case.expected.size());
    LUNA_KUNIT_EXPECT_EQ(std::string(buffer.data(), static_cast<std::size_t>(output.rcx)),
                         test_case.expected);
  }

  CoreRegisters invalid_low;
  invalid_low.rbx = 1;
  LUNA_KUNIT_EXPECT_EQ(CarryFlag(Invoke(CoreFunction::kIntegerToString, invalid_low)), 1U);

  CoreRegisters invalid_high;
  invalid_high.rbx = 37;
  LUNA_KUNIT_EXPECT_EQ(CarryFlag(Invoke(CoreFunction::kIntegerToString, invalid_high)), 1U);
}

LUNA_KUNIT_TEST(LibraryCore, BitFind) {
  alignas(8) std::array<std::uint64_t, 3> bitmap = {0, 0x10, 0};
  CoreRegisters input;
  input.rsi = AddressOf(bitmap.data());
  input.rdi = AddressOf(bitmap.data()) + sizeof(bitmap);
  const CoreRegisters output = Invoke(CoreFunction::kBitFind, input);
  LUNA_KUNIT_EXPECT_EQ(CarryFlag(output), 0U);
  LUNA_KUNIT_EXPECT_EQ(output.rax, 68U);
  LUNA_KUNIT_EXPECT_EQ(bitmap.at(0), 0U);
  LUNA_KUNIT_EXPECT_EQ(bitmap.at(1), 0U);

  alignas(8) std::array<std::uint64_t, 2> empty_bitmap = {0, 0};
  CoreRegisters empty_input;
  empty_input.rsi = AddressOf(empty_bitmap.data());
  empty_input.rdi = AddressOf(empty_bitmap.data()) + sizeof(empty_bitmap);
  LUNA_KUNIT_EXPECT_EQ(CarryFlag(Invoke(CoreFunction::kBitFind, empty_input)), 1U);
}

LUNA_KUNIT_TEST(LibraryCore, ColorAlpha) {
  struct ColorCase {
    std::uint32_t weighted;
    std::uint32_t base;
    std::uint32_t expected;
  };
  constexpr std::array<ColorCase, 5> kCases = {
      ColorCase{.weighted = 0x80402010U, .base = 0xFFEEDDCCU, .expected = 0x00967E6DU},
      ColorCase{.weighted = 0x00112233U, .base = 0x00000000U, .expected = 0x00000000U},
      ColorCase{.weighted = 0x00112233U, .base = 0xFFFFFFFFU, .expected = 0x00FFFFFFU},
      ColorCase{.weighted = 0x40102030U, .base = 0x80C0A0E0U, .expected = 0x003B3F5BU},
      ColorCase{.weighted = 0xFF112233U, .base = 0xFFEEDDCCU, .expected = 0x00EDDCCBU},
  };
  for (const ColorCase& test_case : kCases) {
    const std::array<std::uint8_t, 4> weighted = ColorBytes(test_case.weighted);
    const std::array<std::uint8_t, 4> base = ColorBytes(test_case.base);
    CoreRegisters input;
    input.rsi = AddressOf(weighted.data());
    input.rdi = AddressOf(base.data());
    const CoreRegisters output = Invoke(CoreFunction::kColorAlpha, input);
    LUNA_KUNIT_EXPECT_EQ(output.rax, static_cast<std::uint64_t>(test_case.expected));
  }
}

LUNA_KUNIT_TEST(LibraryCore, ColorAlphaInvert) {
  std::array<std::uint8_t, 12> pixels = {
      0x11, 0x22, 0x33, 0x00, 0x44, 0x55, 0x66, 0x02, 0x77, 0x88, 0x99, 0xFF,
  };
  CoreRegisters input;
  input.rsi = AddressOf(pixels.data());
  input.rcx = pixels.size();
  static_cast<void>(Invoke(CoreFunction::kColorAlphaInvert, input));
  LUNA_KUNIT_EXPECT_EQ(static_cast<std::uint64_t>(pixels.at(3)), 0xFFU);
  LUNA_KUNIT_EXPECT_EQ(static_cast<std::uint64_t>(pixels.at(2)), 0x33U);
  LUNA_KUNIT_EXPECT_EQ(static_cast<std::uint64_t>(pixels.at(7)), 0xFEU);
  LUNA_KUNIT_EXPECT_EQ(static_cast<std::uint64_t>(pixels.at(11)), 0x01U);
}

LUNA_KUNIT_TEST(LibraryCore, Bresenham) {
  auto reset_pixels = []() {
    luna_kunit_pixel_count = 0;
    luna_kunit_pixel_x.fill(0);
    luna_kunit_pixel_y.fill(0);
  };
  auto invoke_line = [](const Line& line) {
    CoreRegisters input;
    input.rbx = std::bit_cast<std::uint64_t>(&LunaPixelRecorder);
    input.r8 = line.x1;
    input.r9 = line.y1;
    input.r10 = line.x2;
    input.r11 = line.y2;
    static_cast<void>(Invoke(CoreFunction::kBresenham, input));
  };

  reset_pixels();
  invoke_line(Line{.x1 = 0, .y1 = 0, .x2 = 3, .y2 = 0});
  LUNA_KUNIT_EXPECT_EQ(luna_kunit_pixel_count, 4U);
  for (std::size_t index = 0; index < 4; ++index) {
    LUNA_KUNIT_EXPECT_EQ(luna_kunit_pixel_x.at(index), index);
    LUNA_KUNIT_EXPECT_EQ(luna_kunit_pixel_y.at(index), 0U);
  }

  reset_pixels();
  invoke_line(Line{.x1 = 0, .y1 = 0, .x2 = 2, .y2 = 2});
  LUNA_KUNIT_EXPECT_EQ(luna_kunit_pixel_count, 3U);
  for (std::size_t index = 0; index < 3; ++index) {
    LUNA_KUNIT_EXPECT_EQ(luna_kunit_pixel_x.at(index), index);
    LUNA_KUNIT_EXPECT_EQ(luna_kunit_pixel_y.at(index), index);
  }
}

LUNA_KUNIT_TEST(LibraryCore, TerminalInit) {
  TerminalState terminal{};
  TerminalPixels pixels{};
  InitializeTerminal(terminal, pixels);

  LUNA_KUNIT_EXPECT_EQ(terminal.width_char, 2U);
  LUNA_KUNIT_EXPECT_EQ(terminal.height_char, 2U);
  LUNA_KUNIT_EXPECT_EQ(terminal.scanline_char,
                       static_cast<std::uint64_t>(kFontHeightPixels * kTerminalWidthBytes));
  LUNA_KUNIT_EXPECT_EQ(terminal.cursor_x, 0U);
  LUNA_KUNIT_EXPECT_EQ(terminal.cursor_y, 0U);
  LUNA_KUNIT_EXPECT_EQ(terminal.lock, 0U);
  LUNA_KUNIT_EXPECT_EQ(terminal.pointer, AddressOf(pixels.data()));

  for (std::size_t row = 0; row < kTerminalHeightPixels; ++row) {
    for (std::size_t col = 0; col < kTerminalWidthPixels; ++col) {
      const std::uint32_t expected = (row < kFontHeightPixels && col == 0)
                                         ? kTerminalCursorBackgroundColor
                                         : kTerminalBackgroundColor;
      LUNA_KUNIT_EXPECT_EQ(pixels.at(row * kTerminalWidthPixels + col), expected);
    }
  }
}

LUNA_KUNIT_TEST(LibraryCore, TerminalChar) {
  TerminalState terminal{};
  TerminalPixels pixels{};
  InitializeTerminal(terminal, pixels);

  CoreRegisters input;
  input.rax = static_cast<std::uint64_t>('A');
  input.rcx = 1;
  input.r8 = AddressOf(&terminal);
  static_cast<void>(Invoke(CoreFunction::kTerminalChar, input));

  constexpr std::array<std::uint8_t, kFontHeightPixels> kGlyphA = {
      0x00, 0x00, 0x1C, 0x22, 0x22, 0x22, 0x3E, 0x22, 0x22, 0x22, 0x00, 0x00,
  };
  LUNA_KUNIT_EXPECT_EQ(terminal.cursor_x, 1U);
  LUNA_KUNIT_EXPECT_EQ(terminal.cursor_y, 0U);
  LUNA_KUNIT_EXPECT_EQ(terminal.pointer,
                       AddressOf(pixels.data()) + kFontWidthPixels * sizeof(std::uint32_t));
  LUNA_KUNIT_EXPECT_EQ(terminal.lock, 0U);

  for (std::size_t row = 0; row < kTerminalHeightPixels; ++row) {
    for (std::size_t col = 0; col < kTerminalWidthPixels; ++col) {
      std::uint32_t expected = kTerminalBackgroundColor;
      if (row < kFontHeightPixels && col < kFontWidthPixels) {
        const std::uint8_t row_bits = kGlyphA.at(row);
        const auto mask = static_cast<std::uint8_t>(1U << (kFontWidthPixels - 1 - col));
        if ((row_bits & mask) != 0U) {
          expected = kTerminalForegroundColor;
        }
      } else if (row < kFontHeightPixels && col == kFontWidthPixels) {
        expected = kTerminalCursorBackgroundColor;
      }
      LUNA_KUNIT_EXPECT_EQ(pixels.at(row * kTerminalWidthPixels + col), expected);
    }
  }
}

LUNA_KUNIT_TEST(LibraryCore, TerminalScroll) {
  TerminalState terminal{};
  TerminalPixels pixels{};
  InitializeTerminal(terminal, pixels);

  for (std::size_t row = 0; row < kTerminalHeightPixels; ++row) {
    for (std::size_t col = 0; col < kTerminalWidthPixels; ++col) {
      pixels.at(row * kTerminalWidthPixels + col) =
          static_cast<std::uint32_t>((row << 16U) | col);
    }
  }

  CoreRegisters input;
  input.r8 = AddressOf(&terminal);
  static_cast<void>(Invoke(CoreFunction::kTerminalScroll, input));

  for (std::size_t row = 0; row < kTerminalHeightPixels; ++row) {
    for (std::size_t col = 0; col < kTerminalWidthPixels; ++col) {
      std::uint32_t expected = kTerminalBackgroundColor;
      if (row < kFontHeightPixels) {
        const auto shifted =
            static_cast<std::uint32_t>(((row + kFontHeightPixels) << 16U) | col);
        expected = (col == 0) ? ((shifted & 0xFF000000U) | (~shifted & 0x00FFFFFFU)) : shifted;
      }
      LUNA_KUNIT_EXPECT_EQ(pixels.at(row * kTerminalWidthPixels + col), expected);
    }
  }
}
