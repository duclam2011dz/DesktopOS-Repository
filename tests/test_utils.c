#include "../fs/vfs.h"
#include "../fs/vfs_internal.h"
#include <kernel/graphics.h>
#include <kernel/input.h>
#include <kernel/log.h>
#include <kernel/memory.h>
#include <kernel/string.h>
#include <kernel/time.h>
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
void log_write(log_level_t level, const char *message) {
    (void)level;
    (void)message;
}
void klogf(log_level_t level, const char *format, ...) {
    (void)level;
    (void)format;
}
void panic(const char *message) {
    (void)message;
    abort();
}
void *kmalloc(size_t size) { return malloc(size); }
void kfree(void *pointer) { free(pointer); }
void heap_init(void) {}
bool rtc_read_utc(int64_t *epoch_seconds) {
    (void)epoch_seconds;
    return false;
}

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
    extern void vmm_test_set_root(uint64_t * root);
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
    input_keyboard_feed(0x12); /* left Shift make */
    input_keyboard_feed(0x1c); /* A make */
    input_keyboard_feed(0xf0);
    input_keyboard_feed(0x1c); /* A break */
    input_keyboard_feed(0xf0);
    input_keyboard_feed(0x12); /* left Shift break */
    keyboard_event_t key;
    TEST_ASSERT_TRUE(keyboard_event_pop(&key));
    TEST_ASSERT_EQUAL_UINT32(INPUT_KEY_LEFT_SHIFT, key.key);
    TEST_ASSERT_TRUE(key.pressed);
    TEST_ASSERT_TRUE(keyboard_event_pop(&key));
    TEST_ASSERT_EQUAL_UINT32(INPUT_KEY_A, key.key);
    TEST_ASSERT_EQUAL_UINT32('A', key.ascii);
    TEST_ASSERT_TRUE(key.pressed);
    TEST_ASSERT_TRUE(keyboard_event_pop(&key));
    TEST_ASSERT_FALSE(key.pressed);
    TEST_ASSERT_TRUE(keyboard_event_pop(&key));
    TEST_ASSERT_FALSE(key.pressed);

    input_core_reset();
    input_keyboard_feed(0x58); /* Caps Lock make */
    input_keyboard_feed(0xf0);
    input_keyboard_feed(0x58); /* Caps Lock break */
    input_keyboard_feed(0x1c); /* A */
    TEST_ASSERT_TRUE(keyboard_event_pop(&key));
    TEST_ASSERT_EQUAL_UINT32(INPUT_KEY_CAPS_LOCK, key.key);
    TEST_ASSERT_TRUE(keyboard_event_pop(&key));
    TEST_ASSERT_EQUAL_UINT32(INPUT_KEY_CAPS_LOCK, key.key);
    TEST_ASSERT_FALSE(key.pressed);
    TEST_ASSERT_TRUE(keyboard_event_pop(&key));
    TEST_ASSERT_EQUAL_CHAR('A', key.ascii);
    TEST_ASSERT_EQUAL_UINT32(INPUT_MOD_CAPS, key.modifiers);
    uint8_t leds = 0;
    TEST_ASSERT_TRUE(input_caps_led_update(&leds));
    TEST_ASSERT_EQUAL_UINT32(4, leds);
    TEST_ASSERT_FALSE(input_caps_led_update(&leds));
    input_keyboard_feed(0x12); /* Shift + Caps gives lowercase a */
    input_keyboard_feed(0x1c);
    TEST_ASSERT_TRUE(keyboard_event_pop(&key));
    TEST_ASSERT_EQUAL_UINT32(INPUT_KEY_LEFT_SHIFT, key.key);
    TEST_ASSERT_TRUE(keyboard_event_pop(&key));
    TEST_ASSERT_EQUAL_CHAR('a', key.ascii);
    input_keyboard_feed(0xf0);
    input_keyboard_feed(0x12);
    input_keyboard_feed(0x58); /* Caps Lock off */
    input_keyboard_feed(0xf0);
    input_keyboard_feed(0x58);
    TEST_ASSERT_TRUE(input_caps_led_update(&leds));
    TEST_ASSERT_EQUAL_UINT32(0, leds);
    TEST_ASSERT_TRUE(input_ps2_response_is_ack(0xfa));
    TEST_ASSERT_TRUE(input_ps2_response_is_resend(0xfe));

    input_mouse_feed(0x09);
    input_mouse_feed(0xfe);
    input_mouse_feed(0x01);
    mouse_event_t mouse;
    TEST_ASSERT_TRUE(mouse_event_pop(&mouse));
    TEST_ASSERT_EQUAL_INT(-2, mouse.dx);
    TEST_ASSERT_EQUAL_INT(-1, mouse.dy);
    TEST_ASSERT_EQUAL_UINT32(1, mouse.buttons);
    input_mouse_feed(0x0a);
    input_mouse_feed(0x00);
    input_mouse_feed(0x00);
    TEST_ASSERT_TRUE(mouse_event_pop(&mouse));
    TEST_ASSERT_EQUAL_UINT32(2, mouse.buttons);

    input_core_reset();
    for (unsigned i = 0; i < 140; i++)
        input_keyboard_feed(0x1c);
    while (keyboard_event_pop(&key)) {
    }
    TEST_ASSERT_EQUAL_UINT32(INPUT_KEY_RESET, key.key);
}

static void put_be32(uint8_t *destination, uint32_t value) {
    destination[0] = (uint8_t)(value >> 24);
    destination[1] = (uint8_t)(value >> 16);
    destination[2] = (uint8_t)(value >> 8);
    destination[3] = (uint8_t)value;
}

static size_t make_tzif_header(uint8_t *destination, uint8_t version) {
    memset(destination, 0, 44);
    memcpy(destination, "TZif", 4);
    destination[4] = version;
    put_be32(destination + 36, 1);
    put_be32(destination + 40, 4);
    return 44;
}

static void test_tzif_transition_and_timezone_conversion(void) {
    uint8_t tzif[80] = {0};
    memcpy(tzif, "TZif", 4);
    put_be32(tzif + 32, 2); /* transition count */
    put_be32(tzif + 36, 2); /* type count */
    put_be32(tzif + 40, 8); /* abbreviation bytes */
    size_t offset = 44;
    put_be32(tzif + offset, 1000000000);
    offset += 4;
    put_be32(tzif + offset, 2000000000);
    offset += 4;
    tzif[offset++] = 1;
    tzif[offset++] = 0;
    put_be32(tzif + offset, 0);
    tzif[offset + 4] = 0;
    tzif[offset + 5] = 0;
    offset += 6;
    put_be32(tzif + offset, 3600);
    tzif[offset + 4] = 1;
    tzif[offset + 5] = 4;
    offset += 6;
    memcpy(tzif + offset, "UTC\0DST\0", 8);
    offset += 8;
    TEST_ASSERT_TRUE(timezone_load_tzif("Test/zone", tzif, offset));
    TEST_ASSERT_EQUAL_STRING("Test/zone", timezone_current());
    kernel_datetime_t local;
    TEST_ASSERT_TRUE(timezone_local_time(1000000000, &local));
    TEST_ASSERT_EQUAL_INT(2001, local.year);
    TEST_ASSERT_EQUAL_INT(9, local.month);
    TEST_ASSERT_EQUAL_INT(9, local.day);
    TEST_ASSERT_EQUAL_INT(2, local.hour);
    TEST_ASSERT_EQUAL_INT(3600, local.utc_offset_seconds);
    TEST_ASSERT_TRUE(local.daylight_saving);
    TEST_ASSERT_TRUE(timezone_local_time(2000000000, &local));
    TEST_ASSERT_EQUAL_INT(0, local.utc_offset_seconds);
    TEST_ASSERT_FALSE(local.daylight_saving);
    TEST_ASSERT_FALSE(timezone_set("../../etc/passwd"));

    uint8_t posix_tzif[160] = {0};
    offset = make_tzif_header(posix_tzif, '2');
    offset += 10; /* Empty first 32-bit block: one ttinfo and four abbreviation bytes. */
    offset += make_tzif_header(posix_tzif + offset, '2');
    put_be32(posix_tzif + offset, (uint32_t)-18000);
    posix_tzif[offset + 4] = 0;
    posix_tzif[offset + 5] = 0;
    offset += 6;
    memcpy(posix_tzif + offset, "EST\0", 4);
    offset += 4;
    static const char posix_tail[] = "\nEST5EDT,M3.2.0,M11.1.0\n";
    memcpy(posix_tzif + offset, posix_tail, sizeof(posix_tail) - 1);
    offset += sizeof(posix_tail) - 1;
    TEST_ASSERT_TRUE(timezone_load_tzif("America/New_York", posix_tzif, offset));
    TEST_ASSERT_TRUE(timezone_local_time(1710055800, &local)); /* 2024 spring transition */
    TEST_ASSERT_EQUAL_INT(-14400, local.utc_offset_seconds);
    TEST_ASSERT_TRUE(local.daylight_saving);
    TEST_ASSERT_EQUAL_INT(3, local.hour);
    TEST_ASSERT_TRUE(timezone_local_time(1730615400, &local)); /* 2024 fall transition */
    TEST_ASSERT_EQUAL_INT(-18000, local.utc_offset_seconds);
    TEST_ASSERT_FALSE(local.daylight_saving);
    TEST_ASSERT_EQUAL_INT(1, local.hour);
}

static void test_surface_alpha_blur_clipping_and_dirty_rects(void) {
    uint32_t pixels[64], workspace[64];
    graphics_surface_t surface;
    TEST_ASSERT_TRUE(graphics_surface_init(&surface, pixels, 8, 8, 8 * 4));
    graphics_surface_clear(&surface, 0x0000ffff);
    graphics_surface_fill(&surface, (graphics_rect_t){2, 2, 2, 2}, 0xff000080);
    TEST_ASSERT_EQUAL_HEX32(0xff7f0080, pixels[2 * 8 + 2]);
    graphics_surface_set_clip(&surface, (graphics_rect_t){0, 0, 4, 4});
    graphics_surface_fill(&surface, (graphics_rect_t){4, 0, 4, 8}, 0xffffffff);
    TEST_ASSERT_EQUAL_HEX32(0xffff0000, pixels[0 * 8 + 4]);

    graphics_surface_clear(&surface, 0x00000000);
    graphics_surface_fill_rounded(&surface, (graphics_rect_t){1, 1, 6, 6}, 1, 0xffffffff);
    TEST_ASSERT_EQUAL_HEX32(0, pixels[1 * 8 + 1]);
    TEST_ASSERT_EQUAL_HEX32(0xffffffff, pixels[1 * 8 + 2]);

    graphics_surface_set_clip(&surface, (graphics_rect_t){0, 0, 8, 8});
    graphics_surface_clear(&surface, 0x000000ff);
    graphics_surface_gradient(&surface, (graphics_rect_t){0, 0, 1, 2}, 0xff0000ff, 0x0000ffff);
    TEST_ASSERT_EQUAL_HEX32(0xff0000ff, pixels[0]);
    TEST_ASSERT_EQUAL_HEX32(0xffff0000, pixels[8]);

    graphics_surface_clear(&surface, 0x000000ff);
    pixels[3 * 8 + 3] = 0xffffffff;
    TEST_ASSERT_TRUE(
        graphics_surface_blur_gaussian(&surface, (graphics_rect_t){1, 1, 5, 5}, 1, workspace, 64));
    TEST_ASSERT_TRUE(pixels[3 * 8 + 3] < 0xffffffff);
    TEST_ASSERT_TRUE(pixels[3 * 8 + 2] > 0xff000000);

    graphics_dirty_reset(100, 100);
    graphics_rect_t output[32];
    bool full;
    (void)graphics_take_dirty(output, 32, &full); /* Consume initial full-screen invalidation. */
    graphics_invalidate((graphics_rect_t){1, 1, 10, 10});
    graphics_invalidate((graphics_rect_t){9, 9, 5, 5});
    TEST_ASSERT_EQUAL_UINT32(1, graphics_take_dirty(output, 32, &full));
    TEST_ASSERT_FALSE(full);
    TEST_ASSERT_EQUAL_INT(1, output[0].x);
    TEST_ASSERT_EQUAL_INT(13, output[0].width);
    graphics_dirty_reset(100, 100);
    (void)graphics_take_dirty(output, 32, &full);
    for (int i = 0; i < 33; i++)
        graphics_invalidate((graphics_rect_t){i * 3, 0, 1, 1});
    (void)graphics_take_dirty(output, 32, &full);
    TEST_ASSERT_TRUE(full);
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
    RUN_TEST(test_tzif_transition_and_timezone_conversion);
    RUN_TEST(test_surface_alpha_blur_clipping_and_dirty_rects);
    RUN_TEST(test_initramfs_and_vfs_paths);
    return UNITY_END();
}
