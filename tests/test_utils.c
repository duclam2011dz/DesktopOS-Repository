#include "../fs/vfs.h"
#include "../fs/vfs_internal.h"
#include <kernel/input.h>
#include <kernel/log.h>
#include <kernel/memory.h>
#include <kernel/string.h>
#include <kernel/util.h>
#include <limine.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <unity.h>

volatile struct limine_memmap_request memmap_request;
volatile struct limine_module_request initramfs_request;
uint64_t hhdm_offset;
static uint8_t test_pages[256][4096] ALIGNED(4096);
static uint64_t test_root[512] ALIGNED(4096);

void *vmm_test_phys_to_ptr(uint64_t physical) {
    if ((physical & 4095) || physical / 4096 >= 256)
        return 0;
    return test_pages[physical / 4096];
}
void log_write(log_level_t level, const char *message) { (void)level; (void)message; }
void klogf(log_level_t level, const char *format, ...) { (void)level; (void)format; }
void panic(const char *message) { (void)message; abort(); }
void *kmalloc(size_t size) { return malloc(size); }
void kfree(void *pointer) { free(pointer); }
void heap_init(void) {}

void setUp(void) {}
void tearDown(void) {}

static void test_string_functions(void) {
    char a[16];
    TEST_ASSERT_EQUAL_UINT32(2, strlen("os"));
    strcpy(a, "DesktopOS");
    TEST_ASSERT_EQUAL_INT(0, strcmp(a, "DesktopOS"));
    TEST_ASSERT_TRUE(memcmp("ab", "ac", 2) < 0);
    TEST_ASSERT_EQUAL_PTR(a, memset(a, 'x', 3));
    TEST_ASSERT_EQUAL_CHAR('x', a[0]);
    TEST_ASSERT_EQUAL_CHAR('x', a[2]);
}

static void test_logger_formatter_bounds_and_types(void) {
    char output[128];
    int count = ksnprintf(output, sizeof(output), "%s %c %d %u %x %llx %p %%", "ok", 'Z', INT_MIN,
                          UINT_MAX, 0xabcU, ULLONG_MAX, (void *)(uintptr_t)0x1234);
    TEST_ASSERT_EQUAL_STRING("ok Z -2147483648 4294967295 abc ffffffffffffffff 0x1234 %", output);
    TEST_ASSERT_EQUAL_INT((int)strlen(output), count);
    TEST_ASSERT_EQUAL_INT(20, ksnprintf(output, sizeof(output), "%lld", LLONG_MIN));
    TEST_ASSERT_EQUAL_STRING("-9223372036854775808", output);
    TEST_ASSERT_EQUAL_INT(6, ksnprintf(output, 4, "%s", "abcdef"));
    TEST_ASSERT_EQUAL_STRING("abc", output);
    TEST_ASSERT_EQUAL_INT(3, ksnprintf(0, 0, "%s", "abc"));
    TEST_ASSERT_EQUAL_INT(9, ksnprintf(output, sizeof(output), "%s:%q", 0));
    TEST_ASSERT_EQUAL_STRING("(null):%q", output);
    TEST_ASSERT_EQUAL_INT(1, ksnprintf(output, sizeof(output), "%"));
    TEST_ASSERT_EQUAL_STRING("%", output);
}

static void test_heap_request_size_overflow(void) {
    size_t aligned = 0;
    TEST_ASSERT_TRUE(heap_request_size(1, &aligned));
    TEST_ASSERT_EQUAL_UINT32(16, aligned);
    TEST_ASSERT_TRUE(heap_request_size(16, &aligned));
    TEST_ASSERT_EQUAL_UINT32(16, aligned);
    TEST_ASSERT_FALSE(heap_request_size(0, &aligned));
    TEST_ASSERT_FALSE(heap_request_size(SIZE_MAX, &aligned));
    TEST_ASSERT_FALSE(heap_request_size(8, 0));
}

static void test_pmm_reserved_pages_and_double_free(void) {
    const pmm_range_t ranges[] = {
        {0, sizeof(test_pages), true},
        {3 * 4096, 2 * 4096, false},
    };
    pmm_init_ranges(ranges, sizeof(ranges) / sizeof(ranges[0]));
    uint64_t free_before = pmm_free_pages();
    pmm_free_page(3 * 4096);
    pmm_free_page(0);
    TEST_ASSERT_EQUAL_UINT32(free_before, pmm_free_pages());
    uint64_t allocated[250];
    size_t count = 0;
    uint64_t page;
    while ((page = pmm_alloc_page()) != 0 && count < 250)
        allocated[count++] = page;
    for (size_t i = 0; i < count; i++)
        TEST_ASSERT_NOT_EQUAL_UINT32(3 * 4096, allocated[i]);
    pmm_free_page(allocated[0]);
    uint64_t free_once = pmm_free_pages();
    pmm_free_page(allocated[0]);
    TEST_ASSERT_EQUAL_UINT32(free_once, pmm_free_pages());
}

static void test_vmm_map_translate_unmap(void) {
    const pmm_range_t range = {0, sizeof(test_pages), true};
    pmm_init_ranges(&range, 1);
    memset(test_pages, 0, sizeof(test_pages));
    memset(test_root, 0, sizeof(test_root));
    /* The host test build installs this root through its test-only hook. */
    extern void vmm_test_set_root(uint64_t *root);
    vmm_test_set_root(test_root);
    TEST_ASSERT_TRUE(vmm_map(0x400000, 0x90000, 3));
    TEST_ASSERT_FALSE(vmm_map(0x400000, 0x91000, 3));
    uint64_t physical = 0, flags = 0;
    TEST_ASSERT_TRUE(vmm_translate(0x400123, &physical, &flags));
    TEST_ASSERT_EQUAL_HEX64(0x90123, physical);
    TEST_ASSERT_EQUAL_HEX64(3, flags & 3);
    uint64_t before_unmap = pmm_free_pages();
    TEST_ASSERT_TRUE(vmm_unmap(0x400000, &physical, &flags));
    TEST_ASSERT_EQUAL_HEX64(0x90000, physical);
    TEST_ASSERT_EQUAL_UINT32(before_unmap, pmm_free_pages());
    TEST_ASSERT_FALSE(vmm_translate(0x400000, &physical, &flags));
}

static void test_input_decode_and_overflow_resync(void) {
    input_core_reset();
    input_keyboard_feed(0x2a);
    input_keyboard_feed(0x1e);
    input_keyboard_feed(0x9e);
    input_keyboard_feed(0xaa);
    keyboard_event_t key;
    TEST_ASSERT_TRUE(keyboard_event_pop(&key));
    TEST_ASSERT_EQUAL_UINT32(INPUT_KEY_SHIFT, key.key);
    TEST_ASSERT_TRUE(key.pressed);
    TEST_ASSERT_TRUE(keyboard_event_pop(&key));
    TEST_ASSERT_EQUAL_UINT32('A', key.ascii);
    TEST_ASSERT_TRUE(key.pressed);
    TEST_ASSERT_TRUE(keyboard_event_pop(&key));
    TEST_ASSERT_FALSE(key.pressed);

    input_mouse_feed(0x09);
    input_mouse_feed(0xfe);
    input_mouse_feed(0x01);
    mouse_event_t mouse;
    TEST_ASSERT_TRUE(mouse_event_pop(&mouse));
    TEST_ASSERT_EQUAL_INT(-2, mouse.dx);
    TEST_ASSERT_EQUAL_INT(-1, mouse.dy);
    TEST_ASSERT_EQUAL_UINT32(1, mouse.buttons);

    input_core_reset();
    for (unsigned i = 0; i < 140; i++)
        input_keyboard_feed(0x1e);
    while (keyboard_event_pop(&key)) {}
    TEST_ASSERT_EQUAL_UINT32(INPUT_KEY_RESET, key.key);
}

static void put_hex8(char *destination, uint32_t value) {
    static const char digits[] = "0123456789abcdef";
    for (int i = 7; i >= 0; i--) {
        destination[i] = digits[value & 15];
        value >>= 4;
    }
}

static void append_cpio(uint8_t *buffer, size_t *offset, const char *name, uint32_t mode,
                        const char *data) {
    size_t name_size = strlen(name) + 1;
    size_t file_size = data ? strlen(data) : 0;
    uint8_t *header = buffer + *offset;
    memset(header, '0', 110);
    memcpy(header, "070701", 6);
    put_hex8((char *)header + 14, mode);
    put_hex8((char *)header + 54, (uint32_t)file_size);
    put_hex8((char *)header + 94, (uint32_t)name_size);
    *offset += 110;
    memcpy(buffer + *offset, name, name_size);
    *offset += name_size;
    *offset = (*offset + 3) & ~(size_t)3;
    if (file_size) {
        memcpy(buffer + *offset, data, file_size);
        *offset += file_size;
    }
    *offset = (*offset + 3) & ~(size_t)3;
}

static void test_initramfs_and_vfs_paths(void) {
    uint8_t archive[1024] = {0};
    size_t size = 0;
    append_cpio(archive, &size, "./docs", 0040755, 0);
    append_cpio(archive, &size, "./docs/README.TXT", 0100644, "newc-data");
    append_cpio(archive, &size, "TRAILER!!!", 0, 0);
    TEST_ASSERT_TRUE(vfs_archive_validate(archive, size));
    vfs_init(archive, size);
    const vfs_node_t *file = vfs_lookup("docs//./README.TXT");
    TEST_ASSERT_NOT_NULL(file);
    TEST_ASSERT_EQUAL_UINT32(VFS_FILE, file->type);
    TEST_ASSERT_EQUAL_PTR(file, vfs_lookup("/docs/child/../README.TXT"));
    TEST_ASSERT_NULL(vfs_lookup("../../docs/README.TXT"));
    TEST_ASSERT_NULL(vfs_lookup("docs/README.TXT/"));
    TEST_ASSERT_NOT_NULL(vfs_lookup("docs/"));
    char contents[16] = {0};
    size_t read_size = 0;
    TEST_ASSERT_EQUAL_INT(K_OK, vfs_read(file, 0, contents, sizeof(contents), &read_size));
    TEST_ASSERT_EQUAL_STRING("newc-data", contents);
    TEST_ASSERT_EQUAL_UINT32(9, read_size);
    TEST_ASSERT_EQUAL_INT(K_EROFS, vfs_write((vfs_node_t *)file, 0, "x", 1));

    vfs_init("bad", 3);
    TEST_ASSERT_NOT_NULL(vfs_lookup("README.TXT"));
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_string_functions);
    RUN_TEST(test_logger_formatter_bounds_and_types);
    RUN_TEST(test_heap_request_size_overflow);
    RUN_TEST(test_pmm_reserved_pages_and_double_free);
    RUN_TEST(test_vmm_map_translate_unmap);
    RUN_TEST(test_input_decode_and_overflow_resync);
    RUN_TEST(test_initramfs_and_vfs_paths);
    return UNITY_END();
}
