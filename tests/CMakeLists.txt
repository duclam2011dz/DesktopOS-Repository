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
    ../apps/manifest.c
    ../kernel/process.c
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

add_executable(window_manager_tests window_manager_test.cpp ../gui/window_manager.cpp)
target_compile_options(window_manager_tests PRIVATE -Wall -Wextra -Werror -fsanitize=address,undefined -fno-omit-frame-pointer)
target_link_options(window_manager_tests PRIVATE -fsanitize=address,undefined)
add_test(NAME desktopos_window_manager_tests COMMAND window_manager_tests)

add_executable(button_widget_tests button_widget_test.cpp ../gui/widgets/button.cpp)
target_include_directories(button_widget_tests PRIVATE ../include)
target_compile_options(button_widget_tests PRIVATE -Wall -Wextra -Werror -ffunction-sections -fsanitize=address,undefined -fno-omit-frame-pointer)
target_link_options(button_widget_tests PRIVATE -Wl,--gc-sections -fsanitize=address,undefined)
add_test(NAME desktopos_button_widget_tests COMMAND button_widget_tests)

add_executable(list_widget_tests list_widget_test.cpp ../gui/widgets/list.cpp)
target_include_directories(list_widget_tests PRIVATE ../include ../gui)
target_compile_options(list_widget_tests PRIVATE -Wall -Wextra -Werror -ffunction-sections -fsanitize=address,undefined -fno-omit-frame-pointer)
target_link_options(list_widget_tests PRIVATE -Wl,--gc-sections -fsanitize=address,undefined)
add_test(NAME desktopos_list_widget_tests COMMAND list_widget_tests)

add_executable(text_field_widget_tests text_field_widget_test.cpp ../gui/widgets/text_field.cpp)
target_include_directories(text_field_widget_tests PRIVATE ../include)
target_compile_options(text_field_widget_tests PRIVATE -Wall -Wextra -Werror -fsanitize=address,undefined -fno-omit-frame-pointer)
target_link_options(text_field_widget_tests PRIVATE -Wl,--gc-sections -fsanitize=address,undefined)
add_test(NAME desktopos_text_field_widget_tests COMMAND text_field_widget_tests)

add_executable(context_menu_tests context_menu_test.cpp ../gui/controls/context_menu.cpp)
target_include_directories(context_menu_tests PRIVATE ../include)
target_compile_options(context_menu_tests PRIVATE -Wall -Wextra -Werror -fsanitize=address,undefined -fno-omit-frame-pointer)
target_link_options(context_menu_tests PRIVATE -fsanitize=address,undefined)
add_test(NAME desktopos_context_menu_tests COMMAND context_menu_tests)

add_executable(event_dispatcher_tests event_dispatcher_test.cpp ../gui/event_dispatcher.cpp)
target_include_directories(event_dispatcher_tests PRIVATE ../include)
target_compile_options(event_dispatcher_tests PRIVATE -Wall -Wextra -Werror -ffunction-sections -fsanitize=address,undefined -fno-omit-frame-pointer)
target_link_options(event_dispatcher_tests PRIVATE -Wl,--gc-sections -fsanitize=address,undefined)
add_test(NAME desktopos_event_dispatcher_tests COMMAND event_dispatcher_tests)

add_executable(start_menu_tests start_menu_test.cpp ../gui/start_menu.cpp)
target_include_directories(start_menu_tests PRIVATE ../include ../gui)
target_compile_options(start_menu_tests PRIVATE -Wall -Wextra -Werror -ffunction-sections -fsanitize=address,undefined -fno-omit-frame-pointer)
target_link_options(start_menu_tests PRIVATE -Wl,--gc-sections -fsanitize=address,undefined)
add_test(NAME desktopos_start_menu_tests COMMAND start_menu_tests)

add_executable(taskbar_tests taskbar_test.cpp ../gui/taskbar.cpp)
target_include_directories(taskbar_tests PRIVATE ../include ../gui)
target_compile_options(taskbar_tests PRIVATE -Wall -Wextra -Werror -ffunction-sections -fsanitize=address,undefined -fno-omit-frame-pointer)
target_link_options(taskbar_tests PRIVATE -Wl,--gc-sections -fsanitize=address,undefined)
add_test(NAME desktopos_taskbar_tests COMMAND taskbar_tests)

add_executable(desktop_shell_tests
    desktop_shell_test.cpp
    ../gui/desktop_shell.cpp
    ../gui/desktop_icons.cpp
    ../gui/start_menu.cpp
    ../gui/taskbar.cpp
    ../gui/taskbar_clock.cpp
    ../gui/controls/context_menu.cpp
    ../gui/window_manager.cpp
    ../kernel/string.c)
target_include_directories(desktop_shell_tests PRIVATE ../include ../gui)
target_compile_options(desktop_shell_tests PRIVATE -Wall -Wextra -Werror -fsanitize=address,undefined -fno-omit-frame-pointer)
target_link_options(desktop_shell_tests PRIVATE -fsanitize=address,undefined)
add_test(NAME desktopos_desktop_shell_tests COMMAND desktop_shell_tests)

add_executable(desktop_input_tests
    desktop_input_test.cpp
    ../gui/desktop_input.cpp
    ../gui/window_manager.cpp
    ../gui/start_menu.cpp
    ../gui/taskbar.cpp
    ../gui/controls/context_menu.cpp
    ../gui/widgets/button.cpp
    ../gui/widgets/text_field.cpp)
target_include_directories(desktop_input_tests PRIVATE ../include ../gui)
target_compile_options(desktop_input_tests PRIVATE -Wall -Wextra -Werror -ffunction-sections -fsanitize=address,undefined -fno-omit-frame-pointer)
target_link_options(desktop_input_tests PRIVATE -Wl,--gc-sections -fsanitize=address,undefined)
add_test(NAME desktopos_desktop_input_tests COMMAND desktop_input_tests)

add_executable(desktop_icons_tests desktop_icons_test.cpp ../gui/desktop_icons.cpp ../kernel/string.c)
target_include_directories(desktop_icons_tests PRIVATE ../include ../gui)
target_compile_options(desktop_icons_tests PRIVATE -Wall -Wextra -Werror -fsanitize=address,undefined -fno-omit-frame-pointer)
target_link_options(desktop_icons_tests PRIVATE -fsanitize=address,undefined)
add_test(NAME desktopos_desktop_icons_tests COMMAND desktop_icons_tests)

add_executable(taskbar_clock_tests taskbar_clock_test.cpp ../gui/taskbar_clock.cpp)
target_include_directories(taskbar_clock_tests PRIVATE ../include ../gui)
target_compile_options(taskbar_clock_tests PRIVATE -Wall -Wextra -Werror -ffunction-sections -fsanitize=address,undefined -fno-omit-frame-pointer)
target_link_options(taskbar_clock_tests PRIVATE -Wl,--gc-sections -fsanitize=address,undefined)
add_test(NAME desktopos_taskbar_clock_tests COMMAND taskbar_clock_tests)

add_executable(terminal_app_tests
    terminal_app_test.cpp
    ../apps/terminal.cpp
    ../kernel/format.c
    ../kernel/string.c)
target_include_directories(terminal_app_tests PRIVATE ../include ../apps)
target_compile_options(terminal_app_tests PRIVATE -Wall -Wextra -Werror -fsanitize=address,undefined -fno-omit-frame-pointer)
target_link_options(terminal_app_tests PRIVATE -fsanitize=address,undefined)
add_test(NAME desktopos_terminal_app_tests COMMAND terminal_app_tests)

add_executable(user_app_view_tests
    user_app_view_test.cpp
    ../gui/user_app_view.cpp)
target_include_directories(user_app_view_tests PRIVATE ../include ../gui)
target_compile_options(user_app_view_tests PRIVATE -Wall -Wextra -Werror -fsanitize=address,undefined -fno-omit-frame-pointer)
target_link_options(user_app_view_tests PRIVATE -fsanitize=address,undefined)
add_test(NAME desktopos_user_app_view_tests COMMAND user_app_view_tests)
