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

`metis build && metis test` works too. Tests run:

- `core_library`: native C++ tests executing `kernel/library.asm` routines.
- `lunaos_qemu_selftests`: when the LunaOS tree provides `tests/qemu_smoke.py`
  and QEMU is installed, runs `make -C "$LUNAOS_ROOT" test` (kernel selftests).
