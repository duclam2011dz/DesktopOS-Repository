#include <limine.h>

__attribute__((used, section(".limine_requests_start"))) static volatile uint64_t req_start[] =
    LIMINE_REQUESTS_START_MARKER;
__attribute__((used, section(".limine_requests"))) static volatile uint64_t base_revision[] =
    LIMINE_BASE_REVISION(3);
__attribute__((used, section(".limine_requests"))) volatile struct limine_framebuffer_request
    framebuffer_request = {.id = LIMINE_FRAMEBUFFER_REQUEST_ID, .revision = 0};
__attribute__((
    used, section(".limine_requests"))) volatile struct limine_memmap_request memmap_request = {
    .id = LIMINE_MEMMAP_REQUEST_ID, .revision = 0};
__attribute__((used,
               section(".limine_requests"))) volatile struct limine_hhdm_request hhdm_request = {
    .id = LIMINE_HHDM_REQUEST_ID, .revision = 0};
__attribute__((used, section(".limine_requests"))) volatile struct limine_executable_file_request
    executable_file_request = {.id = LIMINE_EXECUTABLE_FILE_REQUEST_ID, .revision = 0};
__attribute__((
    used, section(".limine_requests"))) volatile struct limine_module_request initramfs_request = {
    .id = LIMINE_MODULE_REQUEST_ID, .revision = 0};
__attribute__((used, section(".limine_requests_end"))) static volatile uint64_t req_end[] =
    LIMINE_REQUESTS_END_MARKER;
