#include "luna_kunit/library_loader.hpp"

#include <sys/mman.h>

#include <bit>
#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <span>
#include <utility>
#include <vector>

namespace luna_kunit {
namespace {

struct LibraryState {
  std::vector<char> image;
  void* mapping = nullptr;
  std::size_t size = 0;
};

LibraryState& State() {
  static LibraryState state;
  return state;
}

}  // namespace

extern "C" void LunaInvokeCore(void* function, CoreRegisters* registers);

bool LoadCoreLibrary(const std::string& path, std::uintptr_t base_address, std::string& error) {
  LibraryState& state = State();
  if (!state.image.empty()) {
    return true;
  }
  if (path.empty() || base_address == 0) {
    error = "library path and base address must be non-empty";
    return false;
  }

  std::ifstream input(path, std::ios::binary | std::ios::ate);
  if (!input) {
    error = "cannot open " + path;
    return false;
  }
  const std::streamsize file_size = input.tellg();
  if (file_size <= 0) {
    error = "empty library binary: " + path;
    return false;
  }
  input.seekg(0, std::ios::beg);
  std::vector<char> image(static_cast<std::size_t>(file_size));
  if (!input.read(image.data(), file_size)) {
    error = "cannot read " + path;
    return false;
  }

  void* requested = std::bit_cast<void*>(base_address);
  void* mapped = mmap(requested, image.size(), PROT_READ | PROT_WRITE,
                      MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
  if (mapped == MAP_FAILED) {
    error = std::string("mmap failed at requested base address: ") + std::strerror(errno);
    return false;
  }
  std::memcpy(mapped, image.data(), image.size());
  if (mprotect(mapped, image.size(), PROT_READ | PROT_EXEC) != 0) {
    error = std::string("mprotect failed: ") + std::strerror(errno);
    munmap(mapped, image.size());
    return false;
  }
  state.image = std::move(image);
  state.mapping = mapped;
  state.size = state.image.size();
  return true;
}

CoreRegisters InvokeCoreFunction(CoreFunction function, const CoreRegisters& input) {
  const LibraryState& state = State();
  if (state.image.empty() || state.mapping == nullptr) {
    std::abort();
  }
  const auto index = static_cast<std::size_t>(function);
  const std::size_t offset = index * sizeof(std::uint64_t);
  const std::span<const char> image(state.image.data(), state.image.size());
  if (offset + sizeof(std::uint64_t) > image.size()) {
    std::abort();
  }
  std::uint64_t address = 0;
  std::memcpy(&address, image.subspan(offset, sizeof(address)).data(), sizeof(address));
  CoreRegisters output = input;
  LunaInvokeCore(std::bit_cast<void*>(address), &output);
  return output;
}

}  // namespace luna_kunit
