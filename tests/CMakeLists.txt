add_executable(host_tests
    test_utils.c
    ../kernel/format.c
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
    ../include ../fs ../third_party/Unity/src ../.tools/limine/limine-protocol/include)
target_compile_definitions(host_tests PRIVATE DESKTOPOS_HOST_TEST=1)
target_compile_options(host_tests PRIVATE -Wall -Wextra -Werror -fsanitize=address,undefined -fno-omit-frame-pointer)
target_link_options(host_tests PRIVATE -fsanitize=address,undefined)
add_test(NAME desktopos_host_tests COMMAND host_tests)
