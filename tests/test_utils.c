#include "../fs/vfs.h"
#include <kernel/log.h>
#include <kernel/memory.h>
#include <kernel/string.h>
#include <kernel/util.h>
#include <unity.h>

void log_write(log_level_t level, const char *message) {
    (void)level;
    (void)message;
}
uint64_t pmm_total_pages(void) { return 256; }
uint64_t pmm_free_pages(void) { return 128; }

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

static void test_vfs_read_only(void) {
    vfs_init();
    const vfs_node_t *n = vfs_lookup("/README.TXT");
    TEST_ASSERT_NOT_NULL(n);
    TEST_ASSERT_TRUE(n->size > 0);
    char b[32] = {0};
    size_t got = 0;
    TEST_ASSERT_EQUAL_INT(K_OK, vfs_read(n, 0, b, sizeof(b) - 1, &got));
    TEST_ASSERT_TRUE(got > 0);
    TEST_ASSERT_EQUAL_CHAR('D', b[0]);
    TEST_ASSERT_EQUAL_INT(K_EROFS, vfs_write((vfs_node_t *)n, 0, "x", 1));
    TEST_ASSERT_NULL(vfs_lookup("/missing"));
}

static void test_heap_alignment_and_reuse(void) {
    heap_init();
    void *a = kmalloc(31);
    void *b = kmalloc(128);
    TEST_ASSERT_NOT_NULL(a);
    TEST_ASSERT_NOT_NULL(b);
    TEST_ASSERT_EQUAL_UINT32(0, (uintptr_t)a & 15);
    memset(a, 0xa5, 31);
    kfree(a);
    kfree(b);
    TEST_ASSERT_NULL(kmalloc(0));
    uint64_t total, free_pages, used;
    memory_stats(&total, &free_pages, &used);
    TEST_ASSERT_EQUAL_UINT32(256, total);
    TEST_ASSERT_EQUAL_UINT32(128, free_pages);
    TEST_ASSERT_EQUAL_UINT32(0, used);
}

static void test_dynamic_array_and_bits(void) {
    heap_init();
    dynarray_t a = {0};
    TEST_ASSERT_TRUE(dynarray_push(&a, (void *)1));
    TEST_ASSERT_TRUE(dynarray_push(&a, (void *)2));
    TEST_ASSERT_EQUAL_UINT32(2, a.length);
    TEST_ASSERT_EQUAL_PTR((void *)2, a.items[1]);
    dynarray_destroy(&a);
    TEST_ASSERT_EQUAL_UINT32(0, a.length);
    TEST_ASSERT_TRUE(bit_test(bit_set(0, 5), 5));
    TEST_ASSERT_FALSE(bit_test(bit_clear(bit_set(0, 5), 5), 5));
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_string_functions);
    RUN_TEST(test_vfs_read_only);
    RUN_TEST(test_heap_alignment_and_reuse);
    RUN_TEST(test_dynamic_array_and_bits);
    return UNITY_END();
}
