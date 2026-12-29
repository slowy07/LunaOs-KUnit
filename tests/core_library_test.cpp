#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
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

struct PanicState {
  const char* message;
  std::uint64_t rax;
  std::uint64_t rbx;
  std::uint64_t rcx;
  std::uint64_t rdx;
  std::uint64_t rsi;
  std::uint64_t rdi;
  std::uint64_t rbp;
  std::uint64_t rsp;
  std::uint64_t r8;
  std::uint64_t r9;
  std::uint64_t r10;
  std::uint64_t r11;
  std::uint64_t r12;
  std::uint64_t r13;
  std::uint64_t r14;
  std::uint64_t r15;
  std::uint64_t rip;
  std::uint64_t rflags;
  std::array<std::uint64_t, 8> stack;
};
static_assert(sizeof(PanicState) == 216);
static_assert(offsetof(PanicState, rsp) == 64);
static_assert(offsetof(PanicState, r8) == 72);
static_assert(offsetof(PanicState, rip) == 136);
static_assert(offsetof(PanicState, rflags) == 144);
static_assert(offsetof(PanicState, stack) == 152);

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
using Glyph = std::array<std::uint8_t, kFontHeightPixels>;

constexpr Glyph kGlyphA = {
    0x00, 0x00, 0x1C, 0x22, 0x22, 0x22, 0x3E, 0x22, 0x22, 0x22, 0x00, 0x00,
};
constexpr Glyph kGlyphB = {
    0x00, 0x00, 0x3C, 0x22, 0x22, 0x3C, 0x22, 0x22, 0x22, 0x3C, 0x00, 0x00,
};
constexpr Glyph kGlyphC = {
    0x00, 0x00, 0x1C, 0x22, 0x20, 0x20, 0x20, 0x20, 0x22, 0x1C, 0x00, 0x00,
};
constexpr Glyph kGlyph0 = {
    0x00, 0x00, 0x1C, 0x22, 0x26, 0x2A, 0x32, 0x22, 0x22, 0x1C, 0x00, 0x00,
};
constexpr Glyph kGlyph1 = {
    0x00, 0x00, 0x08, 0x18, 0x08, 0x08, 0x08, 0x08, 0x08, 0x1C, 0x00, 0x00,
};
constexpr Glyph kGlyphZ = {
    0x00, 0x00, 0x3E, 0x02, 0x04, 0x08, 0x10, 0x20, 0x20, 0x3E, 0x00, 0x00,
};


struct PixelPoint {
  std::size_t x;
  std::size_t y;
};

struct PixelSize {
  std::size_t width;
  std::size_t height;
};

struct RgbPalette {
  std::uint32_t foreground;
  std::uint32_t background;
};

constexpr RgbPalette kTerminalPalette{.foreground = kTerminalForegroundColor,
                                      .background = kTerminalBackgroundColor};

struct PixelCanvas {
  std::span<const std::uint32_t> pixels;
  std::size_t width;
  std::size_t height;

  [[nodiscard]] std::uint32_t At(std::size_t x, std::size_t y) const {
    return pixels.subspan(y * width + x, 1).front();
  }
};

template <std::size_t N>
PixelCanvas CanvasOf(const std::array<std::uint32_t, N>& pixels, std::size_t width) {
  return PixelCanvas{.pixels = std::span<const std::uint32_t>(pixels),
                     .width = width,
                     .height = N / width};
}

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

void CheckGlyphCell(const PixelCanvas& canvas, const Glyph& glyph, PixelPoint origin,
                    RgbPalette palette) {
  for (std::size_t row = 0; row < kFontHeightPixels; ++row) {
    for (std::size_t col = 0; col < kFontWidthPixels; ++col) {
      const auto mask = static_cast<std::uint8_t>(1U << (kFontWidthPixels - 1 - col));
      const std::uint32_t expected =
          (glyph.at(row) & mask) != 0U ? palette.foreground : palette.background;
      LUNA_KUNIT_EXPECT_EQ(canvas.At(origin.x + col, origin.y + row), expected);
    }
  }
}

void CheckRect(const PixelCanvas& canvas, PixelPoint origin, PixelSize size, std::uint32_t color) {
  for (std::size_t row = 0; row < size.height; ++row) {
    for (std::size_t col = 0; col < size.width; ++col) {
      LUNA_KUNIT_EXPECT_EQ(canvas.At(origin.x + col, origin.y + row), color);
    }
  }
}

constexpr std::uint32_t kBosuWindowBackground = 0x00141B1EU;
constexpr std::uint32_t kBosuWindowBorder = 0x00232A2DU;
constexpr std::uint32_t kBosuHeaderBackground = 0x00232A2DU;
constexpr std::uint32_t kBosuHeaderForeground = 0x00DADADAU;
constexpr std::uint32_t kBosuButtonBackground = 0x00232A2DU;
constexpr std::uint32_t kBosuButtonForeground = 0x00DADADAU;
constexpr std::uint32_t kBosuLabelBackground = 0x00141B1EU;
constexpr std::uint32_t kBosuLabelForeground = 0x00B3B9B8U;
constexpr std::uint32_t kBosuFlagBorder = 1U << 10U;
constexpr std::uint32_t kBosuFlagUnregistered = 1U << 8U;
constexpr std::uint32_t kBosuFlagButtonClose = 1U << 11U;
constexpr std::uint32_t kBosuFlagButtonMinimize = 1U << 12U;
constexpr std::uint8_t kBosuTypeNone = 0;
constexpr std::uint8_t kBosuTypeLabel = 1;
constexpr std::uint8_t kBosuTypeChain = 3;
constexpr std::uint8_t kBosuTypeButton = 4;
constexpr std::uint8_t kBosuTypeButtonClose = 6;
constexpr std::uint8_t kBosuTypeButtonMinimize = 7;
constexpr std::uint8_t kBosuAlignRight = 1;
constexpr std::uint8_t kBosuAlignCenter = 2;

#pragma pack(push, 1)
struct BosuWindowHeader {
  std::uint16_t x;
  std::uint16_t y;
  std::uint16_t width;
  std::uint16_t height;
  std::uint64_t address;
  std::uint32_t size;
  std::uint16_t flags;
  std::array<std::uint8_t, 8> id;
  std::uint8_t length;
  std::array<char, 31> name;
  std::uint32_t scanline_byte;
  std::uint32_t reserved;
};
static_assert(sizeof(BosuWindowHeader) == 70);
static_assert(offsetof(BosuWindowHeader, address) == 8);
static_assert(offsetof(BosuWindowHeader, size) == 16);
static_assert(offsetof(BosuWindowHeader, flags) == 20);
static_assert(offsetof(BosuWindowHeader, length) == 30);
static_assert(offsetof(BosuWindowHeader, name) == 31);
static_assert(offsetof(BosuWindowHeader, scanline_byte) == 62);

struct BosuTextElement {
  std::uint8_t type;
  std::uint16_t size;
  std::uint16_t x;
  std::uint16_t y;
  std::uint16_t width;
  std::uint16_t height;
  std::uint64_t event;
  std::uint8_t flags;
  std::uint8_t length;
  std::array<char, 8> text;
};
static_assert(sizeof(BosuTextElement) == 29);
static_assert(offsetof(BosuTextElement, x) == 3);
static_assert(offsetof(BosuTextElement, y) == 5);
static_assert(offsetof(BosuTextElement, width) == 7);
static_assert(offsetof(BosuTextElement, height) == 9);
static_assert(offsetof(BosuTextElement, event) == 11);
static_assert(offsetof(BosuTextElement, flags) == 19);
static_assert(offsetof(BosuTextElement, length) == 20);
static_assert(offsetof(BosuTextElement, text) == 21);

struct BosuChainElement {
  std::uint8_t type;
  std::uint16_t size;
  std::uint64_t address;
};
static_assert(sizeof(BosuChainElement) == 11);

struct BosuButtonControl {
  std::uint8_t type;
  std::uint16_t size;
  std::uint64_t event;
};
static_assert(sizeof(BosuButtonControl) == 11);

struct BosuDrawFixture {
  BosuWindowHeader header;
  BosuTextElement label;
  BosuTextElement button;
  std::uint8_t sentinel;
};
static_assert(sizeof(BosuDrawFixture) == 129);

struct BosuLabelFixture {
  BosuWindowHeader header;
  BosuTextElement label;
  std::uint8_t sentinel;
};
static_assert(sizeof(BosuLabelFixture) == 100);

struct BosuChainFixture {
  BosuTextElement label;
  std::uint8_t sentinel;
};
static_assert(sizeof(BosuChainFixture) == 30);

struct BosuHitFixture {
  BosuWindowHeader header;
  BosuTextElement label;
  BosuChainElement chain;
  BosuButtonControl close;
  BosuButtonControl minimize;
  std::uint8_t sentinel;
};
static_assert(sizeof(BosuHitFixture) == 133);

struct BosuSpecFixture {
  BosuWindowHeader header;
  BosuTextElement first;
  BosuChainElement chain;
  BosuTextElement second;
  std::uint8_t sentinel;
};
static_assert(sizeof(BosuSpecFixture) == 140);

struct BosuControlsFixture {
  BosuWindowHeader header;
  BosuButtonControl close;
  BosuButtonControl minimize;
  std::uint8_t sentinel;
};
static_assert(sizeof(BosuControlsFixture) == 93);

struct BosuTaskbarElement {
  std::uint8_t type;
  std::uint16_t size;
  std::uint16_t x;
  std::uint16_t y;
  std::uint16_t width;
  std::uint16_t height;
  std::uint64_t event;
  std::uint32_t background;
  std::uint8_t length;
  std::array<char, 8> text;
};
static_assert(sizeof(BosuTaskbarElement) == 32);
static_assert(offsetof(BosuTaskbarElement, background) == 19);
static_assert(offsetof(BosuTaskbarElement, length) == 23);
static_assert(offsetof(BosuTaskbarElement, text) == 24);

struct BosuTaskbarFixture {
  BosuWindowHeader header;
  BosuTaskbarElement taskbar;
  std::uint8_t sentinel;
};
static_assert(sizeof(BosuTaskbarFixture) == 103);
#pragma pack(pop)

}  // namespace

LUNA_KUNIT_TEST(LibraryCore, PageAlignUp) {
  constexpr std::array<ValueCase, 9> kCases = {
      ValueCase{.input = 0, .expected = 0},
      ValueCase{.input = 1, .expected = 0x1000},
      ValueCase{.input = 0xFFF, .expected = 0x1000},
      ValueCase{.input = 0x1000, .expected = 0x1000},
      ValueCase{.input = 0x1001, .expected = 0x2000},
      ValueCase{.input = 0x1234, .expected = 0x2000},
      ValueCase{.input = 0xFFFF, .expected = 0x10000},
      ValueCase{.input = 0x0000700000001000ULL, .expected = 0x0000700000001000ULL},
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
  constexpr std::array<ValueCase, 11> kCases = {
      ValueCase{.input = 0, .expected = 0},       ValueCase{.input = 1, .expected = 1},
      ValueCase{.input = 4095, .expected = 1},    ValueCase{.input = 4096, .expected = 1},
      ValueCase{.input = 4097, .expected = 2},    ValueCase{.input = 8192, .expected = 2},
      ValueCase{.input = 12289, .expected = 4},   ValueCase{.input = 65536, .expected = 16},
      ValueCase{.input = 0x12345, .expected = 19}, ValueCase{.input = 0x20000, .expected = 32},
      ValueCase{.input = 0x21000, .expected = 33},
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
  const std::string kTail = "lung";
  const std::string kFirst = "xuna";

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

  CoreRegisters tail_input;
  tail_input.rsi = AddressOf(kLeft.c_str());
  tail_input.rdi = AddressOf(kTail.c_str());
  tail_input.rcx = 4;
  LUNA_KUNIT_EXPECT_EQ(CarryFlag(Invoke(CoreFunction::kStringCompare, tail_input)), 1U);

  CoreRegisters first_input;
  first_input.rsi = AddressOf(kLeft.c_str());
  first_input.rdi = AddressOf(kFirst.c_str());
  first_input.rcx = 4;
  LUNA_KUNIT_EXPECT_EQ(CarryFlag(Invoke(CoreFunction::kStringCompare, first_input)), 1U);

  CoreRegisters single_input;
  single_input.rsi = AddressOf(kLeft.c_str());
  single_input.rdi = AddressOf(kLeft.c_str());
  single_input.rcx = 1;
  LUNA_KUNIT_EXPECT_EQ(CarryFlag(Invoke(CoreFunction::kStringCompare, single_input)), 0U);
}

LUNA_KUNIT_TEST(LibraryCore, StringDigits) {
  const std::string kDigits = "0123456789";
  const std::string kMixed = "12a4";
  const std::string kZero = "0";
  const std::string kNine = "9";
  const std::string kBelow = "/";
  const std::string kAbove = ":";

  CoreRegisters digits_input;
  digits_input.rsi = AddressOf(kDigits.c_str());
  digits_input.rcx = 10;
  LUNA_KUNIT_EXPECT_EQ(CarryFlag(Invoke(CoreFunction::kStringDigits, digits_input)), 0U);

  CoreRegisters mixed_input;
  mixed_input.rsi = AddressOf(kMixed.c_str());
  mixed_input.rcx = 4;
  LUNA_KUNIT_EXPECT_EQ(CarryFlag(Invoke(CoreFunction::kStringDigits, mixed_input)), 1U);

  for (const std::string* valid : {&kZero, &kNine}) {
    CoreRegisters input;
    input.rsi = AddressOf(valid->c_str());
    input.rcx = 1;
    LUNA_KUNIT_EXPECT_EQ(CarryFlag(Invoke(CoreFunction::kStringDigits, input)), 0U);
  }

  for (const std::string* invalid : {&kBelow, &kAbove}) {
    CoreRegisters input;
    input.rsi = AddressOf(invalid->c_str());
    input.rcx = 1;
    LUNA_KUNIT_EXPECT_EQ(CarryFlag(Invoke(CoreFunction::kStringDigits, input)), 1U);
  }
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
  const std::array<FloatCase, 9> kCases = {
      FloatCase{.text = "12", .length = 2, .expected = 12.0},
      FloatCase{.text = "12,34", .length = 5, .expected = 12.34},
      FloatCase{.text = "0,5", .length = 3, .expected = 0.5},
      FloatCase{.text = ",25", .length = 3, .expected = 0.25},
      FloatCase{.text = "", .length = 0, .expected = 0.0},
      FloatCase{.text = "0,0", .length = 3, .expected = 0.0},
      FloatCase{.text = ",05", .length = 3, .expected = 0.05},
      FloatCase{.text = "12,50", .length = 5, .expected = 12.5},
      FloatCase{.text = "120,75", .length = 6, .expected = 120.75},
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
  const std::array<SizeCase, 8> kCases = {
      SizeCase{.value = 0, .whole = 0, .unit = 0, .percent = 0},
      SizeCase{.value = 512, .whole = 512, .unit = 0, .percent = 0},
      SizeCase{.value = 1024, .whole = 1, .unit = 1, .percent = 0},
      SizeCase{.value = 1536, .whole = 1, .unit = 1, .percent = 50},
      SizeCase{.value = 1048576, .whole = 1, .unit = 2, .percent = 0},
      SizeCase{.value = 2621440, .whole = 2, .unit = 2, .percent = 50},
      SizeCase{.value = 1073741824, .whole = 1, .unit = 3, .percent = 0},
      SizeCase{.value = 1610612736, .whole = 1, .unit = 3, .percent = 50},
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
  const std::array<FormatCase, 10> kCases = {
      FormatCase{.value = 42, .base = 10, .width = 0, .prefix = '0', .expected = "42"},
      FormatCase{.value = 42, .base = 10, .width = 5, .prefix = '0', .expected = "00042"},
      FormatCase{.value = 255, .base = 16, .width = 0, .prefix = '0', .expected = "FF"},
      FormatCase{.value = 5, .base = 2, .width = 8, .prefix = '0', .expected = "00000101"},
      FormatCase{.value = 42, .base = 10, .width = 5, .prefix = ' ', .expected = "   42"},
      FormatCase{.value = 0, .base = 10, .width = 0, .prefix = '0', .expected = "0"},
      FormatCase{.value = 0, .base = 10, .width = 3, .prefix = '0', .expected = "000"},
      FormatCase{.value = 18446744073709551615ULL,
                 .base = 10,
                 .width = 0,
                 .prefix = '0',
                 .expected = "18446744073709551615"},
      FormatCase{.value = 18446744073709551615ULL,
                 .base = 36,
                 .width = 0,
                 .prefix = '0',
                 .expected = "3W5E11264SGSF"},
      FormatCase{.value = 12345, .base = 10, .width = 3, .prefix = '0', .expected = "12345"},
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
  constexpr std::array<ColorCase, 7> kCases = {
      ColorCase{.weighted = 0x80402010U, .base = 0xFFEEDDCCU, .expected = 0x00967E6DU},
      ColorCase{.weighted = 0x00112233U, .base = 0x00000000U, .expected = 0x00000000U},
      ColorCase{.weighted = 0x00112233U, .base = 0xFFFFFFFFU, .expected = 0x00FFFFFFU},
      ColorCase{.weighted = 0x40102030U, .base = 0x80C0A0E0U, .expected = 0x003B3F5BU},
      ColorCase{.weighted = 0xFF112233U, .base = 0xFFEEDDCCU, .expected = 0x00EDDCCBU},
      ColorCase{.weighted = 0x00112233U, .base = 0xAABBCCDD, .expected = 0x00BBCCDD},
      ColorCase{.weighted = 0x01112233U, .base = 0xAABBCCDD, .expected = 0x00112233},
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
  std::array<std::uint8_t, 16> pixels = {
      0x11, 0x22, 0x33, 0x00, 0x44, 0x55, 0x66, 0x02,
      0x77, 0x88, 0x99, 0xFF, 0xAA, 0xBB, 0xCC, 0x01,
  };
  CoreRegisters input;
  input.rsi = AddressOf(pixels.data());
  input.rcx = pixels.size();
  static_cast<void>(Invoke(CoreFunction::kColorAlphaInvert, input));
  LUNA_KUNIT_EXPECT_EQ(static_cast<std::uint64_t>(pixels.at(3)), 0xFFU);
  LUNA_KUNIT_EXPECT_EQ(static_cast<std::uint64_t>(pixels.at(2)), 0x33U);
  LUNA_KUNIT_EXPECT_EQ(static_cast<std::uint64_t>(pixels.at(7)), 0xFEU);
  LUNA_KUNIT_EXPECT_EQ(static_cast<std::uint64_t>(pixels.at(11)), 0x01U);
  LUNA_KUNIT_EXPECT_EQ(static_cast<std::uint64_t>(pixels.at(12)), 0xAAU);
  LUNA_KUNIT_EXPECT_EQ(static_cast<std::uint64_t>(pixels.at(15)), 0xFFU);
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

  const std::array<PixelPoint, 5> kSteep = {
      PixelPoint{.x = 0, .y = 0}, PixelPoint{.x = 1, .y = 1}, PixelPoint{.x = 1, .y = 2},
      PixelPoint{.x = 2, .y = 3}, PixelPoint{.x = 2, .y = 4},
  };
  reset_pixels();
  invoke_line(Line{.x1 = 0, .y1 = 0, .x2 = 2, .y2 = 4});
  LUNA_KUNIT_EXPECT_EQ(luna_kunit_pixel_count, kSteep.size());
  for (std::size_t index = 0; index < kSteep.size(); ++index) {
    LUNA_KUNIT_EXPECT_EQ(luna_kunit_pixel_x.at(index), kSteep.at(index).x);
    LUNA_KUNIT_EXPECT_EQ(luna_kunit_pixel_y.at(index), kSteep.at(index).y);
  }

  const std::array<PixelPoint, 5> kReverse = {
      PixelPoint{.x = 3, .y = 4}, PixelPoint{.x = 2, .y = 3}, PixelPoint{.x = 1, .y = 2},
      PixelPoint{.x = 1, .y = 1}, PixelPoint{.x = 0, .y = 0},
  };
  reset_pixels();
  invoke_line(Line{.x1 = 3, .y1 = 4, .x2 = 0, .y2 = 0});
  LUNA_KUNIT_EXPECT_EQ(luna_kunit_pixel_count, kReverse.size());
  for (std::size_t index = 0; index < kReverse.size(); ++index) {
    LUNA_KUNIT_EXPECT_EQ(luna_kunit_pixel_x.at(index), kReverse.at(index).x);
    LUNA_KUNIT_EXPECT_EQ(luna_kunit_pixel_y.at(index), kReverse.at(index).y);
  }

  reset_pixels();
  invoke_line(Line{.x1 = 5, .y1 = 7, .x2 = 5, .y2 = 7});
  LUNA_KUNIT_EXPECT_EQ(luna_kunit_pixel_count, 1U);
  LUNA_KUNIT_EXPECT_EQ(luna_kunit_pixel_x.at(0), 5U);
  LUNA_KUNIT_EXPECT_EQ(luna_kunit_pixel_y.at(0), 7U);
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

LUNA_KUNIT_TEST(LibraryCore, TerminalCursorLock) {
  TerminalState terminal{};
  TerminalPixels pixels{};
  InitializeTerminal(terminal, pixels);
  const PixelCanvas canvas = CanvasOf(pixels, kTerminalWidthPixels);

  auto invoke = [&](CoreFunction function) {
    CoreRegisters input;
    input.r8 = AddressOf(&terminal);
    static_cast<void>(Invoke(function, input));
  };

  LUNA_KUNIT_EXPECT_EQ(canvas.At(0, 0), kTerminalCursorBackgroundColor);
  LUNA_KUNIT_EXPECT_EQ(canvas.At(0, 11), kTerminalCursorBackgroundColor);
  LUNA_KUNIT_EXPECT_EQ(canvas.At(1, 0), kTerminalBackgroundColor);

  invoke(CoreFunction::kTerminalCursorDisable);
  LUNA_KUNIT_EXPECT_EQ(terminal.lock, 1U);
  LUNA_KUNIT_EXPECT_EQ(canvas.At(0, 0), kTerminalBackgroundColor);

  invoke(CoreFunction::kTerminalCursorDisable);
  LUNA_KUNIT_EXPECT_EQ(terminal.lock, 2U);
  LUNA_KUNIT_EXPECT_EQ(canvas.At(0, 0), kTerminalBackgroundColor);

  invoke(CoreFunction::kTerminalCursorEnable);
  LUNA_KUNIT_EXPECT_EQ(terminal.lock, 1U);
  LUNA_KUNIT_EXPECT_EQ(canvas.At(0, 0), kTerminalBackgroundColor);

  invoke(CoreFunction::kTerminalCursorEnable);
  LUNA_KUNIT_EXPECT_EQ(terminal.lock, 0U);
  LUNA_KUNIT_EXPECT_EQ(canvas.At(0, 0), kTerminalCursorBackgroundColor);

  invoke(CoreFunction::kTerminalCursorEnable);
  LUNA_KUNIT_EXPECT_EQ(terminal.lock, 0U);
  LUNA_KUNIT_EXPECT_EQ(canvas.At(0, 0), kTerminalCursorBackgroundColor);
}

LUNA_KUNIT_TEST(LibraryCore, TerminalCursorSwitch) {
  TerminalState terminal{};
  TerminalPixels pixels{};
  InitializeTerminal(terminal, pixels);
  for (std::size_t row = 0; row < kTerminalHeightPixels; ++row) {
    for (std::size_t col = 0; col < kTerminalWidthPixels; ++col) {
      pixels.at(row * kTerminalWidthPixels + col) =
          0xA5000000U | (static_cast<std::uint32_t>(row) << 16U) |
          (static_cast<std::uint32_t>(col) << 8U) | static_cast<std::uint32_t>(row + col);
    }
  }
  terminal.pointer = AddressOf(pixels.data()) +
                     ((2 * kTerminalWidthPixels) + 3) * sizeof(std::uint32_t);
  CoreRegisters input;
  input.r8 = AddressOf(&terminal);
  static_cast<void>(Invoke(CoreFunction::kTerminalCursorSwitch, input));

  const PixelCanvas canvas = CanvasOf(pixels, kTerminalWidthPixels);
  for (std::size_t row = 0; row < kTerminalHeightPixels; ++row) {
    for (std::size_t col = 0; col < kTerminalWidthPixels; ++col) {
      std::uint32_t expected =
          0xA5000000U | (static_cast<std::uint32_t>(row) << 16U) |
          (static_cast<std::uint32_t>(col) << 8U) | static_cast<std::uint32_t>(row + col);
      if (col == 3 && row >= 2 && row < 14) {
        expected ^= 0x00FFFFFFU;
      }
      LUNA_KUNIT_EXPECT_EQ(canvas.At(col, row), expected);
    }
  }
}

LUNA_KUNIT_TEST(LibraryCore, TerminalCursorSet) {
  TerminalState terminal{};
  TerminalPixels pixels{};
  InitializeTerminal(terminal, pixels);
  terminal.cursor_x = 1;
  terminal.cursor_y = 1;

  CoreRegisters input;
  input.r8 = AddressOf(&terminal);
  static_cast<void>(Invoke(CoreFunction::kTerminalCursorSet, input));

  LUNA_KUNIT_EXPECT_EQ(terminal.lock, 0U);
  LUNA_KUNIT_EXPECT_EQ(terminal.pointer,
                       AddressOf(pixels.data()) + terminal.scanline_char +
                           kFontWidthPixels * sizeof(std::uint32_t));
  const PixelCanvas canvas = CanvasOf(pixels, kTerminalWidthPixels);
  for (std::size_t row = 0; row < kTerminalHeightPixels; ++row) {
    for (std::size_t col = 0; col < kTerminalWidthPixels; ++col) {
      const std::uint32_t expected =
          (col == kFontWidthPixels && row >= kFontHeightPixels)
              ? kTerminalCursorBackgroundColor
              : kTerminalBackgroundColor;
      LUNA_KUNIT_EXPECT_EQ(canvas.At(col, row), expected);
    }
  }
}

LUNA_KUNIT_TEST(LibraryCore, TerminalClear) {
  TerminalState terminal{};
  TerminalPixels pixels{};
  InitializeTerminal(terminal, pixels);
  pixels.fill(0x55667788U);
  terminal.cursor_x = 1;
  terminal.cursor_y = 1;

  CoreRegisters input;
  input.r8 = AddressOf(&terminal);
  static_cast<void>(Invoke(CoreFunction::kTerminalClear, input));

  LUNA_KUNIT_EXPECT_EQ(terminal.cursor_x, 0U);
  LUNA_KUNIT_EXPECT_EQ(terminal.cursor_y, 0U);
  LUNA_KUNIT_EXPECT_EQ(terminal.pointer, AddressOf(pixels.data()));
  LUNA_KUNIT_EXPECT_EQ(terminal.lock, 0U);
  const PixelCanvas canvas = CanvasOf(pixels, kTerminalWidthPixels);
  for (std::size_t row = 0; row < kTerminalHeightPixels; ++row) {
    for (std::size_t col = 0; col < kTerminalWidthPixels; ++col) {
      const std::uint32_t expected = (col == 0 && row < kFontHeightPixels)
                                         ? kTerminalCursorBackgroundColor
                                         : kTerminalBackgroundColor;
      LUNA_KUNIT_EXPECT_EQ(canvas.At(col, row), expected);
    }
  }
}

LUNA_KUNIT_TEST(LibraryCore, TerminalEmptyChar) {
  TerminalState terminal{};
  TerminalPixels pixels{};
  InitializeTerminal(terminal, pixels);
  CoreRegisters disable_input;
  disable_input.r8 = AddressOf(&terminal);
  static_cast<void>(Invoke(CoreFunction::kTerminalCursorDisable, disable_input));
  pixels.fill(0x55667788U);

  CoreRegisters input;
  input.rdi = AddressOf(pixels.data()) + kFontWidthPixels * sizeof(std::uint32_t);
  input.r8 = AddressOf(&terminal);
  static_cast<void>(Invoke(CoreFunction::kTerminalEmptyChar, input));

  const PixelCanvas canvas = CanvasOf(pixels, kTerminalWidthPixels);
  for (std::size_t row = 0; row < kTerminalHeightPixels; ++row) {
    for (std::size_t col = 0; col < kTerminalWidthPixels; ++col) {
      const std::uint32_t expected =
          (col >= kFontWidthPixels && col < 2 * kFontWidthPixels && row < kFontHeightPixels)
              ? kTerminalBackgroundColor
              : 0x55667788U;
      LUNA_KUNIT_EXPECT_EQ(canvas.At(col, row), expected);
    }
  }
  LUNA_KUNIT_EXPECT_EQ(terminal.lock, 1U);
}

LUNA_KUNIT_TEST(LibraryCore, TerminalEmptyLine) {
  TerminalState terminal{};
  TerminalPixels pixels{};
  InitializeTerminal(terminal, pixels);
  CoreRegisters disable_input;
  disable_input.r8 = AddressOf(&terminal);
  static_cast<void>(Invoke(CoreFunction::kTerminalCursorDisable, disable_input));

  const PixelCanvas canvas = CanvasOf(pixels, kTerminalWidthPixels);
  for (std::uint64_t line = 0; line < 2; ++line) {
    pixels.fill(0x55667788U);
    CoreRegisters input;
    input.rbx = line;
    input.r8 = AddressOf(&terminal);
    static_cast<void>(Invoke(CoreFunction::kTerminalEmptyLine, input));
    for (std::size_t row = 0; row < kTerminalHeightPixels; ++row) {
      for (std::size_t col = 0; col < kTerminalWidthPixels; ++col) {
        const bool cleared =
            row >= line * kFontHeightPixels && row < (line + 1) * kFontHeightPixels;
        LUNA_KUNIT_EXPECT_EQ(canvas.At(col, row),
                             cleared ? kTerminalBackgroundColor : 0x55667788U);
      }
    }
    LUNA_KUNIT_EXPECT_EQ(terminal.lock, 1U);
  }
}

LUNA_KUNIT_TEST(LibraryCore, TerminalMatrix) {
  constexpr std::uint32_t kUntouchedColor = 0x55667788U;
  TerminalState terminal{};
  TerminalPixels pixels{};
  InitializeTerminal(terminal, pixels);
  pixels.fill(kUntouchedColor);

  CoreRegisters input;
  input.rax = static_cast<std::uint64_t>('A' - ' ');
  input.rdi = AddressOf(pixels.data()) + kFontWidthPixels * sizeof(std::uint32_t);
  input.r8 = AddressOf(&terminal);
  static_cast<void>(Invoke(CoreFunction::kTerminalMatrix, input));

  const PixelCanvas canvas = CanvasOf(pixels, kTerminalWidthPixels);
  CheckGlyphCell(canvas, kGlyphA, PixelPoint{.x = kFontWidthPixels, .y = 0},
                 RgbPalette{.foreground = kTerminalForegroundColor,
                            .background = kUntouchedColor});
  LUNA_KUNIT_EXPECT_EQ(canvas.At(0, 0), kUntouchedColor);
  LUNA_KUNIT_EXPECT_EQ(canvas.At(0, kFontHeightPixels), kUntouchedColor);
  LUNA_KUNIT_EXPECT_EQ(canvas.At(2 * kFontWidthPixels, 0), kUntouchedColor);
}

LUNA_KUNIT_TEST(LibraryCore, TerminalCharWrapAndNewline) {
  {
    TerminalState terminal{};
    TerminalPixels pixels{};
    InitializeTerminal(terminal, pixels);
    CoreRegisters input;
    input.rax = static_cast<std::uint64_t>('A');
    input.rcx = 1;
    input.r8 = AddressOf(&terminal);
    static_cast<void>(Invoke(CoreFunction::kTerminalChar, input));
    input.rax = static_cast<std::uint64_t>('B');
    static_cast<void>(Invoke(CoreFunction::kTerminalChar, input));

    LUNA_KUNIT_EXPECT_EQ(terminal.cursor_x, 0U);
    LUNA_KUNIT_EXPECT_EQ(terminal.cursor_y, 1U);
    LUNA_KUNIT_EXPECT_EQ(terminal.pointer,
                         AddressOf(pixels.data()) + terminal.scanline_char);
    const PixelCanvas canvas = CanvasOf(pixels, kTerminalWidthPixels);
    CheckGlyphCell(canvas, kGlyphA, PixelPoint{.x = 0, .y = 0}, kTerminalPalette);
    CheckGlyphCell(canvas, kGlyphB, PixelPoint{.x = kFontWidthPixels, .y = 0},
                   kTerminalPalette);
    for (std::size_t row = kFontHeightPixels; row < kTerminalHeightPixels; ++row) {
      LUNA_KUNIT_EXPECT_EQ(canvas.At(0, row), kTerminalCursorBackgroundColor);
      LUNA_KUNIT_EXPECT_EQ(canvas.At(1, row), kTerminalBackgroundColor);
    }
  }
  {
    TerminalState terminal{};
    TerminalPixels pixels{};
    InitializeTerminal(terminal, pixels);
    CoreRegisters input;
    input.rax = static_cast<std::uint64_t>('\n');
    input.rcx = 1;
    input.r8 = AddressOf(&terminal);
    static_cast<void>(Invoke(CoreFunction::kTerminalChar, input));

    LUNA_KUNIT_EXPECT_EQ(terminal.cursor_x, 0U);
    LUNA_KUNIT_EXPECT_EQ(terminal.cursor_y, 1U);
    const PixelCanvas canvas = CanvasOf(pixels, kTerminalWidthPixels);
    LUNA_KUNIT_EXPECT_EQ(canvas.At(0, kFontHeightPixels), kTerminalCursorBackgroundColor);
    LUNA_KUNIT_EXPECT_EQ(canvas.At(1, kFontHeightPixels), kTerminalBackgroundColor);
    LUNA_KUNIT_EXPECT_EQ(canvas.At(kFontWidthPixels, 0), kTerminalBackgroundColor);
  }
  {
    TerminalState terminal{};
    TerminalPixels pixels{};
    InitializeTerminal(terminal, pixels);
    CoreRegisters input;
    input.r8 = AddressOf(&terminal);
    for (const std::uint64_t character :
         {static_cast<unsigned char>('A'), static_cast<unsigned char>('B'),
          static_cast<unsigned char>('C')}) {
      input.rax = character;
      input.rcx = 1;
      static_cast<void>(Invoke(CoreFunction::kTerminalChar, input));
    }
    input.rax = static_cast<std::uint64_t>('\n');
    static_cast<void>(Invoke(CoreFunction::kTerminalChar, input));

    LUNA_KUNIT_EXPECT_EQ(terminal.cursor_x, 0U);
    LUNA_KUNIT_EXPECT_EQ(terminal.cursor_y, 1U);
    const PixelCanvas canvas = CanvasOf(pixels, kTerminalWidthPixels);
    CheckGlyphCell(canvas, kGlyphC, PixelPoint{.x = 0, .y = 0}, kTerminalPalette);
    CheckRect(canvas, PixelPoint{.x = kFontWidthPixels, .y = 0},
              PixelSize{.width = kFontWidthPixels, .height = kFontHeightPixels},
              kTerminalBackgroundColor);
    for (std::size_t row = kFontHeightPixels; row < kTerminalHeightPixels; ++row) {
      LUNA_KUNIT_EXPECT_EQ(canvas.At(0, row), kTerminalCursorBackgroundColor);
      LUNA_KUNIT_EXPECT_EQ(canvas.At(2, row), kTerminalBackgroundColor);
    }
  }
}

LUNA_KUNIT_TEST(LibraryCore, TerminalCharReturnAndBackspace) {
  {
    TerminalState terminal{};
    TerminalPixels pixels{};
    InitializeTerminal(terminal, pixels);
    CoreRegisters input;
    input.rax = static_cast<std::uint64_t>('A');
    input.rcx = 1;
    input.r8 = AddressOf(&terminal);
    static_cast<void>(Invoke(CoreFunction::kTerminalChar, input));
    input.rax = static_cast<std::uint64_t>('\r');
    static_cast<void>(Invoke(CoreFunction::kTerminalChar, input));

    LUNA_KUNIT_EXPECT_EQ(terminal.cursor_x, 0U);
    LUNA_KUNIT_EXPECT_EQ(terminal.cursor_y, 0U);
    LUNA_KUNIT_EXPECT_EQ(terminal.pointer, AddressOf(pixels.data()));
    const PixelCanvas canvas = CanvasOf(pixels, kTerminalWidthPixels);
    LUNA_KUNIT_EXPECT_EQ(canvas.At(kFontWidthPixels, 0), kTerminalBackgroundColor);
  }
  {
    TerminalState terminal{};
    TerminalPixels pixels{};
    InitializeTerminal(terminal, pixels);
    CoreRegisters input;
    input.rax = static_cast<std::uint64_t>('A');
    input.rcx = 1;
    input.r8 = AddressOf(&terminal);
    static_cast<void>(Invoke(CoreFunction::kTerminalChar, input));
    input.rax = static_cast<std::uint64_t>(0x08);
    static_cast<void>(Invoke(CoreFunction::kTerminalChar, input));

    LUNA_KUNIT_EXPECT_EQ(terminal.cursor_x, 0U);
    LUNA_KUNIT_EXPECT_EQ(terminal.cursor_y, 0U);
    LUNA_KUNIT_EXPECT_EQ(terminal.pointer, AddressOf(pixels.data()));
    const PixelCanvas canvas = CanvasOf(pixels, kTerminalWidthPixels);
    for (std::size_t row = 0; row < kTerminalHeightPixels; ++row) {
      for (std::size_t col = 0; col < kTerminalWidthPixels; ++col) {
        const std::uint32_t expected = (col == 0 && row < kFontHeightPixels)
                                           ? kTerminalCursorBackgroundColor
                                           : kTerminalBackgroundColor;
        LUNA_KUNIT_EXPECT_EQ(canvas.At(col, row), expected);
      }
    }
  }
  {
    TerminalState terminal{};
    TerminalPixels pixels{};
    InitializeTerminal(terminal, pixels);
    CoreRegisters input;
    input.rax = static_cast<std::uint64_t>('A');
    input.rcx = 2;
    input.r8 = AddressOf(&terminal);
    static_cast<void>(Invoke(CoreFunction::kTerminalChar, input));
    input.rax = static_cast<std::uint64_t>(0x08);
    input.rcx = 1;
    static_cast<void>(Invoke(CoreFunction::kTerminalChar, input));

    LUNA_KUNIT_EXPECT_EQ(terminal.cursor_x, 1U);
    LUNA_KUNIT_EXPECT_EQ(terminal.cursor_y, 0U);
    LUNA_KUNIT_EXPECT_EQ(terminal.pointer,
                         AddressOf(pixels.data()) + kFontWidthPixels * sizeof(std::uint32_t));
    const PixelCanvas canvas = CanvasOf(pixels, kTerminalWidthPixels);
    CheckGlyphCell(canvas, kGlyphA, PixelPoint{.x = 0, .y = 0}, kTerminalPalette);
    for (std::size_t row = 0; row < kFontHeightPixels; ++row) {
      LUNA_KUNIT_EXPECT_EQ(canvas.At(kFontWidthPixels, row), kTerminalCursorBackgroundColor);
      LUNA_KUNIT_EXPECT_EQ(canvas.At(kFontWidthPixels + 1, row), kTerminalBackgroundColor);
    }
  }
  {
    TerminalState terminal{};
    TerminalPixels pixels{};
    InitializeTerminal(terminal, pixels);
    const TerminalPixels baseline = pixels;
    CoreRegisters input;
    input.rax = static_cast<std::uint64_t>(0x08);
    input.rcx = 1;
    input.r8 = AddressOf(&terminal);
    static_cast<void>(Invoke(CoreFunction::kTerminalChar, input));
    LUNA_KUNIT_EXPECT_EQ(terminal.cursor_x, 0U);
    LUNA_KUNIT_EXPECT_EQ(terminal.cursor_y, 0U);
    LUNA_KUNIT_EXPECT_TRUE(pixels == baseline);
  }
}

LUNA_KUNIT_TEST(LibraryCore, TerminalCharOmit) {
  TerminalState terminal{};
  TerminalPixels pixels{};
  InitializeTerminal(terminal, pixels);
  const TerminalPixels baseline = pixels;
  for (const std::uint64_t code : {0x07ULL, 0x09ULL, 0x1FULL, 0x7FULL}) {
    CoreRegisters input;
    input.rax = code;
    input.rcx = 1;
    input.r8 = AddressOf(&terminal);
    static_cast<void>(Invoke(CoreFunction::kTerminalChar, input));
  }
  LUNA_KUNIT_EXPECT_EQ(terminal.cursor_x, 0U);
  LUNA_KUNIT_EXPECT_EQ(terminal.cursor_y, 0U);
  LUNA_KUNIT_EXPECT_EQ(terminal.pointer, AddressOf(pixels.data()));
  LUNA_KUNIT_EXPECT_EQ(terminal.lock, 0U);
  LUNA_KUNIT_EXPECT_TRUE(pixels == baseline);
}

LUNA_KUNIT_TEST(LibraryCore, TerminalString) {
  {
    TerminalState terminal{};
    TerminalPixels pixels{};
    InitializeTerminal(terminal, pixels);
    const std::string kText = "AB";
    CoreRegisters input;
    input.rsi = AddressOf(kText.c_str());
    input.rcx = kText.size();
    input.r8 = AddressOf(&terminal);
    static_cast<void>(Invoke(CoreFunction::kTerminalString, input));

    LUNA_KUNIT_EXPECT_EQ(terminal.cursor_x, 0U);
    LUNA_KUNIT_EXPECT_EQ(terminal.cursor_y, 1U);
    const PixelCanvas canvas = CanvasOf(pixels, kTerminalWidthPixels);
    CheckGlyphCell(canvas, kGlyphA, PixelPoint{.x = 0, .y = 0}, kTerminalPalette);
    CheckGlyphCell(canvas, kGlyphB, PixelPoint{.x = kFontWidthPixels, .y = 0},
                   kTerminalPalette);
    LUNA_KUNIT_EXPECT_EQ(canvas.At(0, kFontHeightPixels), kTerminalCursorBackgroundColor);
    LUNA_KUNIT_EXPECT_EQ(canvas.At(1, kFontHeightPixels), kTerminalBackgroundColor);
  }
  {
    TerminalState terminal{};
    TerminalPixels pixels{};
    InitializeTerminal(terminal, pixels);
    const std::string kText = "ABC";
    CoreRegisters input;
    input.rsi = AddressOf(kText.c_str());
    input.rcx = 2;
    input.r8 = AddressOf(&terminal);
    static_cast<void>(Invoke(CoreFunction::kTerminalString, input));

    LUNA_KUNIT_EXPECT_EQ(terminal.cursor_x, 0U);
    LUNA_KUNIT_EXPECT_EQ(terminal.cursor_y, 1U);
    const PixelCanvas canvas = CanvasOf(pixels, kTerminalWidthPixels);
    CheckGlyphCell(canvas, kGlyphA, PixelPoint{.x = 0, .y = 0}, kTerminalPalette);
    CheckGlyphCell(canvas, kGlyphB, PixelPoint{.x = kFontWidthPixels, .y = 0},
                   kTerminalPalette);
    CheckRect(canvas, PixelPoint{.x = 1, .y = kFontHeightPixels},
              PixelSize{.width = kTerminalWidthPixels - 1,
                        .height = kTerminalHeightPixels - kFontHeightPixels},
              kTerminalBackgroundColor);
  }
  {
    TerminalState terminal{};
    TerminalPixels pixels{};
    InitializeTerminal(terminal, pixels);
    const std::array<char, 3> kText = {'A', '\0', 'B'};
    CoreRegisters input;
    input.rsi = AddressOf(kText.data());
    input.rcx = 3;
    input.r8 = AddressOf(&terminal);
    static_cast<void>(Invoke(CoreFunction::kTerminalString, input));

    LUNA_KUNIT_EXPECT_EQ(terminal.cursor_x, 1U);
    LUNA_KUNIT_EXPECT_EQ(terminal.cursor_y, 0U);
    LUNA_KUNIT_EXPECT_EQ(terminal.pointer,
                         AddressOf(pixels.data()) + kFontWidthPixels * sizeof(std::uint32_t));
    const PixelCanvas canvas = CanvasOf(pixels, kTerminalWidthPixels);
    CheckGlyphCell(canvas, kGlyphA, PixelPoint{.x = 0, .y = 0}, kTerminalPalette);
    for (std::size_t row = 0; row < kFontHeightPixels; ++row) {
      LUNA_KUNIT_EXPECT_EQ(canvas.At(kFontWidthPixels, row), kTerminalCursorBackgroundColor);
      LUNA_KUNIT_EXPECT_EQ(canvas.At(kFontWidthPixels + 1, row), kTerminalBackgroundColor);
    }
    LUNA_KUNIT_EXPECT_EQ(canvas.At(0, kFontHeightPixels), kTerminalBackgroundColor);
  }
  {
    TerminalState terminal{};
    TerminalPixels pixels{};
    InitializeTerminal(terminal, pixels);
    const TerminalPixels baseline = pixels;
    const std::string kText = "A";
    CoreRegisters input;
    input.rsi = AddressOf(kText.c_str());
    input.rcx = 0;
    input.r8 = AddressOf(&terminal);
    static_cast<void>(Invoke(CoreFunction::kTerminalString, input));
    LUNA_KUNIT_EXPECT_EQ(terminal.lock, 0U);
    LUNA_KUNIT_EXPECT_TRUE(pixels == baseline);
  }
}

LUNA_KUNIT_TEST(LibraryCore, TerminalNumber) {
  struct NumberArgs {
    std::uint64_t value;
    std::uint64_t base;
    std::uint64_t prefix_count;
    char prefix;
  };
  auto run_number = [](TerminalState& terminal, TerminalPixels& pixels, NumberArgs args) {
    InitializeTerminal(terminal, pixels);
    CoreRegisters input;
    input.rax = args.value;
    input.rbx = args.base;
    input.rcx = args.prefix_count;
    input.rdx = static_cast<std::uint64_t>(static_cast<std::uint8_t>(args.prefix));
    input.r8 = AddressOf(&terminal);
    return Invoke(CoreFunction::kTerminalNumber, input);
  };

  {
    TerminalState terminal{};
    TerminalPixels pixels{};
    static_cast<void>(
        run_number(terminal, pixels, NumberArgs{.value = 5, .base = 2, .prefix_count = 0,
                                                .prefix = '0'}));
    LUNA_KUNIT_EXPECT_EQ(terminal.cursor_x, 1U);
    LUNA_KUNIT_EXPECT_EQ(terminal.cursor_y, 1U);
    LUNA_KUNIT_EXPECT_EQ(terminal.lock, 0U);
    const PixelCanvas canvas = CanvasOf(pixels, kTerminalWidthPixels);
    CheckGlyphCell(canvas, kGlyph1, PixelPoint{.x = 0, .y = 0}, kTerminalPalette);
    CheckGlyphCell(canvas, kGlyph0, PixelPoint{.x = kFontWidthPixels, .y = 0},
                   kTerminalPalette);
    CheckGlyphCell(canvas, kGlyph1, PixelPoint{.x = 0, .y = kFontHeightPixels},
                   kTerminalPalette);
    for (std::size_t row = kFontHeightPixels; row < kTerminalHeightPixels; ++row) {
      LUNA_KUNIT_EXPECT_EQ(canvas.At(kFontWidthPixels, row),
                           kTerminalCursorBackgroundColor);
    }
  }
  {
    TerminalState terminal{};
    TerminalPixels pixels{};
    static_cast<void>(
        run_number(terminal, pixels, NumberArgs{.value = 1, .base = 2, .prefix_count = 2,
                                                .prefix = '0'}));
    LUNA_KUNIT_EXPECT_EQ(terminal.cursor_x, 0U);
    LUNA_KUNIT_EXPECT_EQ(terminal.cursor_y, 1U);
    const PixelCanvas canvas = CanvasOf(pixels, kTerminalWidthPixels);
    CheckGlyphCell(canvas, kGlyph0, PixelPoint{.x = 0, .y = 0}, kTerminalPalette);
    CheckGlyphCell(canvas, kGlyph1, PixelPoint{.x = kFontWidthPixels, .y = 0},
                   kTerminalPalette);
    LUNA_KUNIT_EXPECT_EQ(canvas.At(0, kFontHeightPixels), kTerminalCursorBackgroundColor);
    LUNA_KUNIT_EXPECT_EQ(canvas.At(1, kFontHeightPixels), kTerminalBackgroundColor);
  }
  {
    TerminalState terminal{};
    TerminalPixels pixels{};
    static_cast<void>(
        run_number(terminal, pixels, NumberArgs{.value = 35, .base = 36, .prefix_count = 0,
                                                .prefix = '0'}));
    LUNA_KUNIT_EXPECT_EQ(terminal.cursor_x, 1U);
    LUNA_KUNIT_EXPECT_EQ(terminal.cursor_y, 0U);
    LUNA_KUNIT_EXPECT_EQ(terminal.pointer,
                         AddressOf(pixels.data()) + kFontWidthPixels * sizeof(std::uint32_t));
    const PixelCanvas canvas = CanvasOf(pixels, kTerminalWidthPixels);
    CheckGlyphCell(canvas, kGlyphZ, PixelPoint{.x = 0, .y = 0}, kTerminalPalette);
    for (std::size_t row = 0; row < kFontHeightPixels; ++row) {
      LUNA_KUNIT_EXPECT_EQ(canvas.At(kFontWidthPixels, row), kTerminalCursorBackgroundColor);
    }
  }
  {
    TerminalState terminal{};
    TerminalPixels pixels{};
    static_cast<void>(
        run_number(terminal, pixels, NumberArgs{.value = 10, .base = 0x10AULL,
                                                .prefix_count = 0, .prefix = '0'}));
    LUNA_KUNIT_EXPECT_EQ(terminal.cursor_x, 0U);
    LUNA_KUNIT_EXPECT_EQ(terminal.cursor_y, 1U);
    const PixelCanvas canvas = CanvasOf(pixels, kTerminalWidthPixels);
    CheckGlyphCell(canvas, kGlyph1, PixelPoint{.x = 0, .y = 0}, kTerminalPalette);
    CheckGlyphCell(canvas, kGlyph0, PixelPoint{.x = kFontWidthPixels, .y = 0},
                   kTerminalPalette);
  }
  for (const std::uint64_t invalid_base : {1ULL, 37ULL, 0x101ULL}) {
    TerminalState terminal{};
    TerminalPixels pixels{};
    InitializeTerminal(terminal, pixels);
    const TerminalPixels baseline = pixels;
    CoreRegisters input;
    input.rax = 42;
    input.rbx = invalid_base;
    input.rcx = 0;
    input.rdx = static_cast<std::uint64_t>('0');
    input.r8 = AddressOf(&terminal);
    static_cast<void>(Invoke(CoreFunction::kTerminalNumber, input));
    LUNA_KUNIT_EXPECT_EQ(terminal.cursor_x, 0U);
    LUNA_KUNIT_EXPECT_EQ(terminal.cursor_y, 0U);
    LUNA_KUNIT_EXPECT_EQ(terminal.pointer, AddressOf(pixels.data()));
    LUNA_KUNIT_EXPECT_EQ(terminal.lock, 0U);
    LUNA_KUNIT_EXPECT_TRUE(pixels == baseline);
  }
}

LUNA_KUNIT_TEST(LibraryCore, TerminalScrollDirections) {
  TerminalState terminal{};
  TerminalPixels pixels{};
  InitializeTerminal(terminal, pixels);
  CoreRegisters disable_input;
  disable_input.r8 = AddressOf(&terminal);
  static_cast<void>(Invoke(CoreFunction::kTerminalCursorDisable, disable_input));
  auto fill_encoded = [&pixels]() {
    for (std::size_t row = 0; row < kTerminalHeightPixels; ++row) {
      for (std::size_t col = 0; col < kTerminalWidthPixels; ++col) {
        pixels.at(row * kTerminalWidthPixels + col) =
            0xA0000000U | (static_cast<std::uint32_t>(row) << 16U) |
            static_cast<std::uint32_t>(col);
      }
    }
  };
  auto encoded = [](std::size_t row, std::size_t col) {
    return 0xA0000000U | (static_cast<std::uint32_t>(row) << 16U) |
           static_cast<std::uint32_t>(col);
  };

  fill_encoded();
  CoreRegisters input;
  input.rbx = 1;
  input.rcx = 1;
  input.r8 = AddressOf(&terminal);
  static_cast<void>(Invoke(CoreFunction::kTerminalScrollUp, input));
  const PixelCanvas canvas = CanvasOf(pixels, kTerminalWidthPixels);
  for (std::size_t row = 0; row < kTerminalHeightPixels; ++row) {
    for (std::size_t col = 0; col < kTerminalWidthPixels; ++col) {
      const auto expected = row < kFontHeightPixels
                                ? encoded(row + kFontHeightPixels, col)
                                : encoded(row, col);
      LUNA_KUNIT_EXPECT_EQ(canvas.At(col, row), expected);
    }
  }
  LUNA_KUNIT_EXPECT_EQ(terminal.lock, 1U);

  fill_encoded();
  input.rbx = 1;
  input.rcx = 0;
  static_cast<void>(Invoke(CoreFunction::kTerminalScrollDown, input));
  for (std::size_t row = 0; row < kTerminalHeightPixels; ++row) {
    for (std::size_t col = 0; col < kTerminalWidthPixels; ++col) {
      const auto expected = row >= kFontHeightPixels
                                ? encoded(row - kFontHeightPixels, col)
                                : encoded(row, col);
      LUNA_KUNIT_EXPECT_EQ(canvas.At(col, row), expected);
    }
  }
  LUNA_KUNIT_EXPECT_EQ(terminal.lock, 1U);
}

namespace {
void SetupTextElement(BosuTextElement& element, PixelPoint position, char character) {
  element.type = kBosuTypeLabel;
  element.size = sizeof(BosuTextElement);
  element.x = static_cast<std::uint16_t>(position.x);
  element.y = static_cast<std::uint16_t>(position.y);
  element.width = 6;
  element.height = 12;
  element.length = 1;
  element.text.at(0) = character;
}
}  // namespace

LUNA_KUNIT_TEST(LibraryCore, BosuBorderCorrection) {
  constexpr std::size_t kWidth = 42;
  constexpr std::size_t kHeight = 34;
  std::array<std::uint32_t, kWidth * kHeight> pixels{};
  pixels.fill(0xDEADBEEFU);
  BosuDrawFixture fixture{};
  fixture.header.width = 40;
  fixture.header.height = 32;
  fixture.header.address = AddressOf(pixels.data());
  fixture.header.flags = kBosuFlagUnregistered | kBosuFlagBorder;
  SetupTextElement(fixture.label, PixelPoint{.x = 3, .y = 20}, 'A');
  SetupTextElement(fixture.button, PixelPoint{.x = 22, .y = 20}, 'C');
  fixture.sentinel = kBosuTypeNone;

  CoreRegisters input;
  input.rsi = AddressOf(&fixture);
  static_cast<void>(Invoke(CoreFunction::kBosu, input));

  LUNA_KUNIT_EXPECT_EQ(fixture.header.width, 42U);
  LUNA_KUNIT_EXPECT_EQ(fixture.header.height, 34U);
  LUNA_KUNIT_EXPECT_EQ(fixture.header.scanline_byte, 168U);
  LUNA_KUNIT_EXPECT_EQ(fixture.header.size, 5712U);
  LUNA_KUNIT_EXPECT_EQ(fixture.label.x, 4U);
  LUNA_KUNIT_EXPECT_EQ(fixture.label.y, 21U);
  LUNA_KUNIT_EXPECT_EQ(fixture.button.x, 23U);
  LUNA_KUNIT_EXPECT_EQ(fixture.button.y, 21U);
  LUNA_KUNIT_EXPECT_EQ(fixture.sentinel, kBosuTypeNone);

  const PixelCanvas canvas = CanvasOf(pixels, kWidth);
  CheckRect(canvas, PixelPoint{.x = 0, .y = 0}, PixelSize{.width = kWidth, .height = 1},
            kBosuWindowBorder);
  CheckRect(canvas, PixelPoint{.x = 0, .y = kHeight - 1},
            PixelSize{.width = kWidth, .height = 1}, kBosuWindowBorder);
  CheckRect(canvas, PixelPoint{.x = 0, .y = 0}, PixelSize{.width = 1, .height = kHeight},
            kBosuWindowBorder);
  CheckRect(canvas, PixelPoint{.x = kWidth - 1, .y = 0},
            PixelSize{.width = 1, .height = kHeight}, kBosuWindowBorder);
  CheckRect(canvas, PixelPoint{.x = 1, .y = 1}, PixelSize{.width = 40, .height = 18},
            kBosuHeaderBackground);
  CheckGlyphCell(canvas, kGlyphA, PixelPoint{.x = 4, .y = 21},
                 RgbPalette{.foreground = kBosuLabelForeground,
                            .background = kBosuLabelBackground});
  CheckGlyphCell(canvas, kGlyphC, PixelPoint{.x = 23, .y = 21},
                 RgbPalette{.foreground = kBosuLabelForeground,
                            .background = kBosuLabelBackground});
  LUNA_KUNIT_EXPECT_EQ(canvas.At(30, 30), kBosuWindowBackground);
}

LUNA_KUNIT_TEST(LibraryCore, BosuChainHandler) {
  constexpr std::size_t kWidth = 50;
  constexpr std::size_t kHeight = 40;
  constexpr std::uint32_t kSentinel = 0xDEADBEEFU;
  std::array<std::uint32_t, kWidth * kHeight> pixels{};
  pixels.fill(kSentinel);
  BosuSpecFixture fixture{};
  BosuChainFixture chain{};
  fixture.header.width = kWidth;
  fixture.header.height = kHeight;
  fixture.header.address = AddressOf(pixels.data());
  fixture.header.scanline_byte = kWidth * sizeof(std::uint32_t);
  fixture.chain.type = kBosuTypeChain;
  fixture.chain.size = sizeof(BosuChainFixture);
  fixture.chain.address = AddressOf(&chain);
  SetupTextElement(chain.label, PixelPoint{.x = 4, .y = 6}, 'B');
  chain.label.width = 12;
  chain.sentinel = kBosuTypeNone;

  CoreRegisters input;
  input.rsi = AddressOf(&fixture.chain);
  input.rdi = AddressOf(&fixture.header);
  static_cast<void>(Invoke(CoreFunction::kBosuElementChain, input));

  const PixelCanvas canvas = CanvasOf(pixels, kWidth);
  CheckGlyphCell(canvas, kGlyphB, PixelPoint{.x = 4, .y = 6},
                 RgbPalette{.foreground = kBosuLabelForeground,
                            .background = kBosuLabelBackground});
  CheckRect(canvas, PixelPoint{.x = 10, .y = 6}, PixelSize{.width = 6, .height = 12},
            kBosuLabelBackground);
  LUNA_KUNIT_EXPECT_EQ(canvas.At(0, 0), kSentinel);
}

LUNA_KUNIT_TEST(LibraryCore, BosuBorderOverflow) {
  std::array<std::uint32_t, 16> pixels{};
  pixels.fill(0xDEADBEEFU);
  const auto baseline = pixels;

  {
    BosuControlsFixture fixture{};
    fixture.header.width = 0xFFFFU;
    fixture.header.height = 20;
    fixture.header.address = AddressOf(pixels.data());
    fixture.header.flags = kBosuFlagUnregistered | kBosuFlagBorder;
    fixture.sentinel = kBosuTypeNone;
    CoreRegisters input;
    input.rsi = AddressOf(&fixture);
    const CoreRegisters output = Invoke(CoreFunction::kBosu, input);
    LUNA_KUNIT_EXPECT_EQ(CarryFlag(output), 1U);
    LUNA_KUNIT_EXPECT_EQ(fixture.header.width, 1U);
    LUNA_KUNIT_EXPECT_EQ(fixture.header.height, 20U);
    LUNA_KUNIT_EXPECT_EQ(fixture.header.scanline_byte, 0U);
    LUNA_KUNIT_EXPECT_EQ(fixture.header.size, 0U);
  }
  {
    BosuControlsFixture fixture{};
    fixture.header.width = 20;
    fixture.header.height = 0xFFFFU;
    fixture.header.address = AddressOf(pixels.data());
    fixture.header.flags = kBosuFlagUnregistered | kBosuFlagBorder;
    fixture.sentinel = kBosuTypeNone;
    CoreRegisters input;
    input.rsi = AddressOf(&fixture);
    const CoreRegisters output = Invoke(CoreFunction::kBosu, input);
    LUNA_KUNIT_EXPECT_EQ(CarryFlag(output), 1U);
    LUNA_KUNIT_EXPECT_EQ(fixture.header.width, 22U);
    LUNA_KUNIT_EXPECT_EQ(fixture.header.height, 1U);
    LUNA_KUNIT_EXPECT_EQ(fixture.header.scanline_byte, 0U);
    LUNA_KUNIT_EXPECT_EQ(fixture.header.size, 0U);
  }
  LUNA_KUNIT_EXPECT_TRUE(pixels == baseline);
}

LUNA_KUNIT_TEST(LibraryCore, BosuHeaderAndControls) {
  constexpr std::size_t kWidth = 54;
  constexpr std::size_t kHeight = 50;
  std::array<std::uint32_t, kWidth * kHeight> pixels{};
  pixels.fill(0xDEADBEEFU);
  BosuControlsFixture fixture{};
  fixture.header.width = 52;
  fixture.header.height = 48;
  fixture.header.address = AddressOf(pixels.data());
  fixture.header.flags =
      kBosuFlagUnregistered | kBosuFlagBorder | kBosuFlagButtonClose |
      kBosuFlagButtonMinimize;
  fixture.header.length = 1;
  fixture.header.name.at(0) = 'A';
  fixture.close.type = kBosuTypeButtonClose;
  fixture.close.size = sizeof(BosuButtonControl);
  fixture.minimize.type = kBosuTypeButtonMinimize;
  fixture.minimize.size = sizeof(BosuButtonControl);
  fixture.sentinel = kBosuTypeNone;

  CoreRegisters input;
  input.rsi = AddressOf(&fixture);
  static_cast<void>(Invoke(CoreFunction::kBosu, input));

  LUNA_KUNIT_EXPECT_EQ(fixture.header.width, 54U);
  LUNA_KUNIT_EXPECT_EQ(fixture.header.height, 50U);
  LUNA_KUNIT_EXPECT_EQ(fixture.header.scanline_byte, 216U);
  LUNA_KUNIT_EXPECT_EQ(fixture.header.size, 10800U);
  const PixelCanvas canvas = CanvasOf(pixels, kWidth);
  CheckRect(canvas, PixelPoint{.x = 0, .y = 0}, PixelSize{.width = kWidth, .height = 1},
            kBosuWindowBorder);
  CheckRect(canvas, PixelPoint{.x = 0, .y = kHeight - 1},
            PixelSize{.width = kWidth, .height = 1}, kBosuWindowBorder);
  CheckRect(canvas, PixelPoint{.x = 0, .y = 0}, PixelSize{.width = 1, .height = kHeight},
            kBosuWindowBorder);
  CheckRect(canvas, PixelPoint{.x = kWidth - 1, .y = 0},
            PixelSize{.width = 1, .height = kHeight}, kBosuWindowBorder);
  CheckRect(canvas, PixelPoint{.x = 1, .y = 1}, PixelSize{.width = 4, .height = 18},
            kBosuHeaderBackground);
  CheckGlyphCell(canvas, kGlyphA, PixelPoint{.x = 5, .y = 4},
                 RgbPalette{.foreground = kBosuHeaderForeground,
                            .background = kBosuHeaderBackground});
  CheckRect(canvas, PixelPoint{.x = 11, .y = 1}, PixelSize{.width = 6, .height = 18},
            kBosuHeaderBackground);
  for (std::size_t index = 0; index < 8; ++index) {
    LUNA_KUNIT_EXPECT_EQ(canvas.At(40 + index, 6 + index), kBosuButtonForeground);
    LUNA_KUNIT_EXPECT_EQ(canvas.At(40 + index, 13 - index), kBosuButtonForeground);
    LUNA_KUNIT_EXPECT_EQ(canvas.At(22 + index, 12), kBosuButtonForeground);
  }
  LUNA_KUNIT_EXPECT_EQ(canvas.At(48, 6), kBosuWindowBackground);
  LUNA_KUNIT_EXPECT_EQ(canvas.At(40, 14), kBosuWindowBackground);
  LUNA_KUNIT_EXPECT_EQ(canvas.At(22, 11), kBosuWindowBackground);
  LUNA_KUNIT_EXPECT_EQ(canvas.At(30, 12), kBosuWindowBackground);
  LUNA_KUNIT_EXPECT_EQ(canvas.At(30, 30), kBosuWindowBackground);
}

LUNA_KUNIT_TEST(LibraryCore, BosuLabelAndButton) {
  constexpr std::size_t kWidth = 42;
  constexpr std::size_t kHeight = 42;
  std::array<std::uint32_t, kWidth * kHeight> pixels{};
  pixels.fill(0xDEADBEEFU);
  BosuDrawFixture fixture{};
  fixture.header.width = 40;
  fixture.header.height = 40;
  fixture.header.address = AddressOf(pixels.data());
  fixture.header.flags = kBosuFlagUnregistered | kBosuFlagBorder;
  SetupTextElement(fixture.label, PixelPoint{.x = 2, .y = 20}, 'A');
  fixture.label.width = 12;
  SetupTextElement(fixture.button, PixelPoint{.x = 16, .y = 20}, 'B');
  fixture.button.type = kBosuTypeButton;
  fixture.button.width = 24;
  fixture.button.flags = kBosuAlignRight;
  fixture.sentinel = kBosuTypeNone;

  CoreRegisters input;
  input.rsi = AddressOf(&fixture);
  static_cast<void>(Invoke(CoreFunction::kBosu, input));

  LUNA_KUNIT_EXPECT_EQ(fixture.label.x, 3U);
  LUNA_KUNIT_EXPECT_EQ(fixture.label.y, 21U);
  LUNA_KUNIT_EXPECT_EQ(fixture.button.x, 17U);
  LUNA_KUNIT_EXPECT_EQ(fixture.button.y, 21U);
  const PixelCanvas canvas = CanvasOf(pixels, kWidth);
  CheckGlyphCell(canvas, kGlyphA, PixelPoint{.x = 3, .y = 21},
                 RgbPalette{.foreground = kBosuLabelForeground,
                            .background = kBosuLabelBackground});
  CheckGlyphCell(canvas, kGlyphB, PixelPoint{.x = 26, .y = 21},
                 RgbPalette{.foreground = kBosuButtonForeground,
                            .background = kBosuButtonBackground});
  CheckRect(canvas, PixelPoint{.x = 9, .y = 21}, PixelSize{.width = 6, .height = 12},
            kBosuLabelBackground);
  CheckRect(canvas, PixelPoint{.x = 17, .y = 27}, PixelSize{.width = 6, .height = 6},
            kBosuButtonBackground);
  LUNA_KUNIT_EXPECT_EQ(canvas.At(17, 21), kBosuButtonBackground);
  LUNA_KUNIT_EXPECT_EQ(canvas.At(40, 32), kBosuButtonBackground);
  LUNA_KUNIT_EXPECT_EQ(canvas.At(30, 35), kBosuWindowBackground);
}

LUNA_KUNIT_TEST(LibraryCore, BosuLabelAlignment) {
  constexpr std::size_t kWidth = 60;
  constexpr std::size_t kHeight = 20;
  constexpr std::uint32_t kSentinel = 0xDEADBEEFU;
  std::array<std::uint32_t, kWidth * kHeight> pixels{};
  pixels.fill(kSentinel);
  BosuWindowHeader header{};
  header.width = kWidth;
  header.height = kHeight;
  header.address = AddressOf(pixels.data());
  header.scanline_byte = kWidth * sizeof(std::uint32_t);
  BosuTextElement label{};
  SetupTextElement(label, PixelPoint{.x = 10, .y = 4}, 'A');
  label.width = 30;
  const PixelCanvas canvas = CanvasOf(pixels, kWidth);

  CoreRegisters input;
  input.rsi = AddressOf(&label);
  input.rdi = AddressOf(&header);
  static_cast<void>(Invoke(CoreFunction::kBosuElementLabel, input));
  CheckGlyphCell(canvas, kGlyphA, PixelPoint{.x = 10, .y = 4},
                 RgbPalette{.foreground = kBosuLabelForeground,
                            .background = kBosuLabelBackground});
  LUNA_KUNIT_EXPECT_EQ(canvas.At(0, 0), kSentinel);
  LUNA_KUNIT_EXPECT_EQ(canvas.At(40, 4), kSentinel);

  label.flags = kBosuAlignCenter;
  static_cast<void>(Invoke(CoreFunction::kBosuElementLabel, input));
  CheckGlyphCell(canvas, kGlyphA, PixelPoint{.x = 22, .y = 4},
                 RgbPalette{.foreground = kBosuLabelForeground,
                            .background = kBosuLabelBackground});
  LUNA_KUNIT_EXPECT_EQ(canvas.At(12, 6), kBosuLabelBackground);

  label.flags = kBosuAlignRight;
  static_cast<void>(Invoke(CoreFunction::kBosuElementLabel, input));
  CheckGlyphCell(canvas, kGlyphA, PixelPoint{.x = 34, .y = 4},
                 RgbPalette{.foreground = kBosuLabelForeground,
                            .background = kBosuLabelBackground});
  LUNA_KUNIT_EXPECT_EQ(canvas.At(24, 6), kBosuLabelBackground);
  LUNA_KUNIT_EXPECT_EQ(canvas.At(0, 0), kSentinel);
  LUNA_KUNIT_EXPECT_EQ(canvas.At(40, 4), kSentinel);
}

LUNA_KUNIT_TEST(LibraryCore, BosuTaskbar) {
  constexpr std::size_t kWidth = 40;
  constexpr std::size_t kHeight = 24;
  constexpr std::uint32_t kTaskbarBackground = 0x00112233U;
  constexpr std::uint32_t kTaskbarLine = 0x008CCF7EU;
  std::array<std::uint32_t, kWidth * kHeight> pixels{};
  pixels.fill(0xDEADBEEFU);
  BosuTaskbarFixture fixture{};
  fixture.header.width = kWidth;
  fixture.header.height = kHeight;
  fixture.header.address = AddressOf(pixels.data());
  fixture.header.flags =
      kBosuFlagUnregistered | kBosuFlagButtonClose | kBosuFlagButtonMinimize;
  fixture.taskbar.type = 5;
  fixture.taskbar.size = sizeof(BosuTaskbarElement);
  fixture.taskbar.x = 0;
  fixture.taskbar.y = 0;
  fixture.taskbar.width = kWidth;
  fixture.taskbar.height = kHeight;
  fixture.taskbar.background = kTaskbarBackground;
  fixture.taskbar.length = 1;
  fixture.taskbar.text.at(0) = 'A';
  fixture.sentinel = kBosuTypeNone;

  CoreRegisters input;
  input.rsi = AddressOf(&fixture);
  static_cast<void>(Invoke(CoreFunction::kBosu, input));

  LUNA_KUNIT_EXPECT_EQ(fixture.header.scanline_byte, 160U);
  LUNA_KUNIT_EXPECT_EQ(fixture.header.size, 3840U);
  const PixelCanvas canvas = CanvasOf(pixels, kWidth);
  for (std::size_t row = 0; row < kHeight; ++row) {
    for (std::size_t col = 0; col < kWidth; ++col) {
      std::uint32_t expected = kTaskbarBackground;
      if (row == kHeight - 1) {
        expected = kTaskbarLine;
      } else if (row >= 6 && row < 18 && col >= 4 && col < 10) {
        const std::uint8_t bits = kGlyphA.at(row - 6);
        if ((bits & (1U << (kFontWidthPixels - 1 - (col - 4)))) != 0U) {
          expected = kBosuButtonForeground;
        }
      }
      LUNA_KUNIT_EXPECT_EQ(canvas.At(col, row), expected);
    }
  }
}

LUNA_KUNIT_TEST(LibraryCore, BosuHitTest) {
  BosuHitFixture fixture{};
  BosuChainFixture chain{};
  fixture.header.width = 40;
  fixture.header.height = 30;
  SetupTextElement(fixture.label, PixelPoint{.x = 4, .y = 20}, 'A');
  fixture.label.width = 10;
  fixture.label.height = 8;
  fixture.chain.type = kBosuTypeChain;
  fixture.chain.size = sizeof(BosuChainElement);
  fixture.chain.address = AddressOf(&chain);
  SetupTextElement(chain.label, PixelPoint{.x = 30, .y = 20}, 'B');
  chain.label.width = 5;
  chain.label.height = 5;
  chain.sentinel = kBosuTypeNone;
  fixture.close.type = kBosuTypeButtonClose;
  fixture.close.size = sizeof(BosuButtonControl);
  fixture.minimize.type = kBosuTypeButtonMinimize;
  fixture.minimize.size = sizeof(BosuButtonControl);
  fixture.sentinel = kBosuTypeNone;

  auto hit = [&](PixelPoint point) {
    CoreRegisters input;
    input.rsi = AddressOf(&fixture);
    input.r8 = point.x;
    input.r9 = point.y;
    return Invoke(CoreFunction::kBosuElement, input);
  };
  auto expect_hit = [&](PixelPoint point, std::uint64_t element) {
    const CoreRegisters output = hit(point);
    LUNA_KUNIT_EXPECT_EQ(CarryFlag(output), 0U);
    LUNA_KUNIT_EXPECT_EQ(output.rsi, element);
  };
  auto expect_miss = [&](PixelPoint point) {
    LUNA_KUNIT_EXPECT_EQ(CarryFlag(hit(point)), 1U);
  };

  const std::uint64_t label_address = AddressOf(&fixture.label);
  const std::uint64_t chain_label_address = AddressOf(&chain.label);
  const std::uint64_t close_address = AddressOf(&fixture.close);
  const std::uint64_t minimize_address = AddressOf(&fixture.minimize);
  expect_hit(PixelPoint{.x = 4, .y = 20}, label_address);
  expect_hit(PixelPoint{.x = 13, .y = 27}, label_address);
  expect_miss(PixelPoint{.x = 3, .y = 20});
  expect_miss(PixelPoint{.x = 14, .y = 20});
  expect_miss(PixelPoint{.x = 4, .y = 19});
  expect_miss(PixelPoint{.x = 4, .y = 28});
  expect_hit(PixelPoint{.x = 30, .y = 20}, chain_label_address);
  expect_hit(PixelPoint{.x = 34, .y = 24}, chain_label_address);
  expect_miss(PixelPoint{.x = 29, .y = 20});
  expect_miss(PixelPoint{.x = 35, .y = 20});
  expect_miss(PixelPoint{.x = 30, .y = 19});
  expect_miss(PixelPoint{.x = 30, .y = 25});
  expect_hit(PixelPoint{.x = 35, .y = 5}, close_address);
  expect_hit(PixelPoint{.x = 22, .y = 0}, close_address);
  expect_hit(PixelPoint{.x = 39, .y = 17}, close_address);
  expect_hit(PixelPoint{.x = 21, .y = 0}, minimize_address);
  expect_hit(PixelPoint{.x = 4, .y = 0}, minimize_address);
  expect_hit(PixelPoint{.x = 21, .y = 17}, minimize_address);
  expect_miss(PixelPoint{.x = 40, .y = 0});
  expect_miss(PixelPoint{.x = 30, .y = 18});
  expect_miss(PixelPoint{.x = 3, .y = 0});
  expect_miss(PixelPoint{.x = 21, .y = 18});

  fixture.header.flags = kBosuFlagBorder;
  expect_hit(PixelPoint{.x = 4, .y = 20}, label_address);
  expect_hit(PixelPoint{.x = 30, .y = 20}, chain_label_address);
  expect_hit(PixelPoint{.x = 23, .y = 1}, close_address);
  expect_hit(PixelPoint{.x = 40, .y = 18}, close_address);
  expect_hit(PixelPoint{.x = 5, .y = 1}, minimize_address);
  expect_hit(PixelPoint{.x = 22, .y = 18}, minimize_address);
  expect_miss(PixelPoint{.x = 41, .y = 1});
  expect_miss(PixelPoint{.x = 30, .y = 19});
  expect_miss(PixelPoint{.x = 4, .y = 1});
  expect_miss(PixelPoint{.x = 23, .y = 19});
}

LUNA_KUNIT_TEST(LibraryCore, BosuElementsSpecification) {
  BosuSpecFixture fixture{};
  SetupTextElement(fixture.first, PixelPoint{.x = 3, .y = 4}, 'A');
  fixture.first.width = 10;
  fixture.first.height = 10;
  fixture.chain.type = kBosuTypeChain;
  fixture.chain.size = sizeof(BosuChainElement);
  SetupTextElement(fixture.second, PixelPoint{.x = 20, .y = 6}, 'B');
  fixture.second.width = 12;
  fixture.second.height = 9;
  fixture.sentinel = kBosuTypeNone;
  CoreRegisters input;
  input.rsi = AddressOf(&fixture);
  const CoreRegisters output = Invoke(CoreFunction::kBosuElementsSpecification, input);
  LUNA_KUNIT_EXPECT_EQ(output.r8, 32U);
  LUNA_KUNIT_EXPECT_EQ(output.r9, 15U);

  fixture.first.type = kBosuTypeNone;
  const CoreRegisters empty_output =
      Invoke(CoreFunction::kBosuElementsSpecification, input);
  LUNA_KUNIT_EXPECT_EQ(empty_output.r8, 0U);
  LUNA_KUNIT_EXPECT_EQ(empty_output.r9, 0U);
}

LUNA_KUNIT_TEST(LibraryCore, PanicFormat) {
  const std::string message = "Error: test panic";
  PanicState state{};
  state.message = message.c_str();
  state.rax = 0x0123456789ABCDEFULL;
  state.rbx = 0x0011223344556677ULL;
  state.rcx = 0x8899AABBCCDDEEFFULL;
  state.rdx = 0x0000000000000000ULL;
  state.rsi = 0x0000000000000001ULL;
  state.rdi = 0xFFFFFFFFFFFFFFFFULL;
  state.rbp = 0x0000700000000FFFULL;
  state.rsp = 0x000070000000F000ULL;
  state.r8 = 0x1000000000000000ULL;
  state.r9 = 0xDEADBEEFCAFEBABEULL;
  state.r10 = 0x1111111111111111ULL;
  state.r11 = 0x2222222222222222ULL;
  state.r12 = 0x3333333333333333ULL;
  state.r13 = 0x4444444444444444ULL;
  state.r14 = 0x5555555555555555ULL;
  state.r15 = 0x6666666666666666ULL;
  state.rip = 0x0000000000101234ULL;
  state.rflags = 0x0000000000000246ULL;
  state.stack = {
      0x0123456789ABCDEFULL, 0x0123456789ABCDF0ULL,
      0x0123456789ABCDF1ULL, 0x0123456789ABCDF2ULL,
      0x0123456789ABCDF3ULL, 0x0123456789ABCDF4ULL,
      0x0123456789ABCDF5ULL, 0x0123456789ABCDF6ULL,
  };

  std::array<char, 1024> buffer{};
  buffer.fill('X');
  CoreRegisters input;
  input.rdi = AddressOf(&state);
  input.rsi = AddressOf(buffer.data());
  const CoreRegisters output = Invoke(CoreFunction::kPanicFormat, input);
  const std::string expected =
      "*** KERNEL PANIC ***\n"
      "message: Error: test panic\n"
      "rax=0123456789ABCDEF rbx=0011223344556677 rcx=8899AABBCCDDEEFF "
      "rdx=0000000000000000\n"
      "rsi=0000000000000001 rdi=FFFFFFFFFFFFFFFF rbp=0000700000000FFF "
      "rsp=000070000000F000\n"
      "r8 =1000000000000000 r9 =DEADBEEFCAFEBABE r10=1111111111111111 "
      "r11=2222222222222222\n"
      "r12=3333333333333333 r13=4444444444444444 r14=5555555555555555 "
      "r15=6666666666666666\n"
      "rip=0000000000101234 rflags=0000000000000246\n"
      "stack: 0123456789ABCDEF 0123456789ABCDF0 0123456789ABCDF1 "
      "0123456789ABCDF2 0123456789ABCDF3 0123456789ABCDF4 "
      "0123456789ABCDF5 0123456789ABCDF6\n"
      "system halted\n";
  LUNA_KUNIT_EXPECT_EQ(output.rax, expected.size());
  LUNA_KUNIT_EXPECT_EQ(std::string(buffer.data()), expected);
  LUNA_KUNIT_EXPECT_EQ(buffer.at(expected.size()), '\0');
  LUNA_KUNIT_EXPECT_EQ(buffer.at(expected.size() + 1), 'X');

  PanicState empty_state{};
  empty_state.message = nullptr;
  buffer.fill('X');
  input.rdi = AddressOf(&empty_state);
  input.rsi = AddressOf(buffer.data());
  const CoreRegisters empty_output = Invoke(CoreFunction::kPanicFormat, input);
  const std::string empty_expected =
      "*** KERNEL PANIC ***\n"
      "message: (no message)\n"
      "rax=0000000000000000 rbx=0000000000000000 rcx=0000000000000000 "
      "rdx=0000000000000000\n"
      "rsi=0000000000000000 rdi=0000000000000000 rbp=0000000000000000 "
      "rsp=0000000000000000\n"
      "r8 =0000000000000000 r9 =0000000000000000 r10=0000000000000000 "
      "r11=0000000000000000\n"
      "r12=0000000000000000 r13=0000000000000000 r14=0000000000000000 "
      "r15=0000000000000000\n"
      "rip=0000000000000000 rflags=0000000000000000\n"
      "stack: 0000000000000000 0000000000000000 0000000000000000 "
      "0000000000000000 0000000000000000 0000000000000000 "
      "0000000000000000 0000000000000000\n"
      "system halted\n";
  LUNA_KUNIT_EXPECT_EQ(empty_output.rax, empty_expected.size());
  LUNA_KUNIT_EXPECT_EQ(std::string(buffer.data()), empty_expected);
  LUNA_KUNIT_EXPECT_EQ(buffer.at(empty_expected.size()), '\0');

  std::string long_message(300, 'A');
  PanicState long_state{};
  long_state.message = long_message.c_str();
  buffer.fill('X');
  input.rdi = AddressOf(&long_state);
  input.rsi = AddressOf(buffer.data());
  const CoreRegisters long_output = Invoke(CoreFunction::kPanicFormat, input);
  const std::string long_report(buffer.data());
  LUNA_KUNIT_EXPECT_EQ(long_output.rax, long_report.size());
  LUNA_KUNIT_EXPECT_EQ(buffer.at(long_output.rax), '\0');
  LUNA_KUNIT_EXPECT_EQ(buffer.at(long_output.rax + 1), 'X');
  LUNA_KUNIT_EXPECT_EQ(
      long_report.find("message: " + std::string(256, 'A') + "\n"),
      std::string("*** KERNEL PANIC ***\n").size());
  LUNA_KUNIT_EXPECT_EQ(long_report.find(std::string(257, 'A')), std::string::npos);
  LUNA_KUNIT_EXPECT_NE(long_report.find("stack: "), std::string::npos);
  LUNA_KUNIT_EXPECT_EQ(
      long_report.size() - std::string("system halted\n").size(),
      long_report.find("system halted\n"));
}
