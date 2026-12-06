file(READ "${CMAKE_CURRENT_SOURCE_DIR}/../VERSION" DESKTOPOS_VERSION_NUMBER)
string(STRIP "${DESKTOPOS_VERSION_NUMBER}" DESKTOPOS_VERSION_NUMBER)
file(MAKE_DIRECTORY "${CMAKE_BINARY_DIR}/generated")
configure_file("${CMAKE_CURRENT_SOURCE_DIR}/../include/generated/version.h.in"
               "${CMAKE_BINARY_DIR}/generated/version.h" @ONLY)

add_executable(host_tests
    test_utils.c
    ../kernel/format.c
    ../kernel/timezone.c
    ../graphics/surface.c
    ../kernel/string.c
    ../kernel/util.c
    ../mm/heap_math.c
    ../mm/pmm.c
    ../mm/vmm.c
    ../drivers/input_core.c
    ../fs/vfs.c
    ../fs/initramfs.c
    ../third_party/Unity/src/unity.c)
target_include_directories(host_tests PRIVATE
    ../include ${CMAKE_BINARY_DIR} ../fs ../third_party/Unity/src ../.tools/limine/limine-protocol/include)
target_compile_definitions(host_tests PRIVATE DESKTOPOS_HOST_TEST=1)
target_compile_options(host_tests PRIVATE -Wall -Wextra -Werror -fsanitize=address,undefined -fno-omit-frame-pointer)
target_link_options(host_tests PRIVATE -fsanitize=address,undefined)
add_test(NAME desktopos_host_tests COMMAND host_tests)
