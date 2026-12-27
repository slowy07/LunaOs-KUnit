file(GLOB TEST_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp")
target_sources(LunaOs-KUnit PRIVATE ${TEST_SOURCES})

add_test(NAME core_library COMMAND LunaOs-KUnit)

find_program(QEMU_SYSTEM_X86_64 NAMES qemu-system-x86_64)
if(QEMU_SYSTEM_X86_64
   AND EXISTS "${LUNAOS_ROOT}/Makefile"
   AND EXISTS "${LUNAOS_ROOT}/tests/qemu_smoke.py")
  find_program(MAKE_EXECUTABLE NAMES make REQUIRED)
  add_test(
    NAME lunaos_qemu_selftests
    COMMAND "${MAKE_EXECUTABLE}" -C "${LUNAOS_ROOT}" test
    WORKING_DIRECTORY "${LUNAOS_ROOT}"
  )
  set_tests_properties(lunaos_qemu_selftests PROPERTIES TIMEOUT 180)
endif()
