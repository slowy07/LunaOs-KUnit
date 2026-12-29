# LunaOs-KUnit

Unit-testing project for the LunaOS kernel core library, built with CMake and
Metis (Google C++ style, clang-tidy, warnings as errors).

## Running

Clone inside the LunaOS repository (default lookup is `../kernel/library.asm`,
with `../LunaOs/kernel/library.asm` accepted for a sibling checkout) or point
CMake at the tree with `-DLUNAOS_ROOT=/path/to/LunaOs`:

```sh
cmake -S . -B build -DLUNAOS_ROOT=/path/to/LunaOs
cmake --build build
metis test
```

`metis build && metis test` works too. CTest directly also works:

```sh
ctest --test-dir build --output-on-failure
```

Tests run:

- `core_library`: native C++ tests executing `kernel/library.asm` routines.
- `lunaos_qemu_selftests`: when the LunaOS tree provides `tests/qemu_smoke.py`
  and QEMU is installed, runs `make -C "$LUNAOS_ROOT" test` (kernel selftests).

The native `core_library` suite covers:

- Page helpers, bit search, string operations, integer and float parsing,
  integer formatting, value-to-size conversion, and xorshift32.
- Color alpha blending and inversion, and Bresenham line drawing.
- Terminal initialization, character rendering, scrolling, cursor locking and
  switching, and control sequences.
- Bosu border correction, header controls, labels, buttons, taskbar rendering,
  element hit-testing, and element bounds calculation.
- Kernel panic diagnostic formatting, including the error message fallback,
  bounded long-message truncation, and full register and stack snapshots.
