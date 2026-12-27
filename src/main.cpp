#include <cstdint>
#include <iostream>
#include <string>

#include "luna_kunit/library_loader.hpp"
#include "luna_kunit/test_runner.hpp"

#ifdef LUNA_KUNIT_LIBRARY_BIN
constexpr const char* kLibraryBinary = LUNA_KUNIT_LIBRARY_BIN;
#else
constexpr const char* kLibraryBinary = "library.bin";
#endif

#ifdef LUNA_KUNIT_LIBRARY_BASE
constexpr std::uintptr_t kLibraryBase = LUNA_KUNIT_LIBRARY_BASE;
#else
constexpr std::uintptr_t kLibraryBase = 0x0000700000000000ULL;
#endif

int main() {
  std::string error;
  if (!luna_kunit::LoadCoreLibrary(kLibraryBinary, kLibraryBase, error)) {
    std::cerr << "Failed to load LunaOS core library: " << error << '\n';
    return 2;
  }

  const luna_kunit::TestSummary summary = luna_kunit::RunAllTests();
  std::cout << "\nLunaOs-KUnit: " << summary.passed << "/" << summary.total << " passed, "
            << summary.failed << " failed\n";
  return summary.failed == 0 ? 0 : 1;
}
