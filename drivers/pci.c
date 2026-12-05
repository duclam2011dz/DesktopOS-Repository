#include <kernel/log.h>
#include <kernel/types.h>
static uint32_t pci_read(uint8_t bus, uint8_t slot, uint8_t fn, uint8_t off) {
    uint32_t a = 0x80000000u | ((uint32_t)bus << 16) | ((uint32_t)slot << 11) |
                 ((uint32_t)fn << 8) | (off & 0xfc);
    uint32_t v;
    __asm__ volatile("outl %0,%w1" ::"a"(a), "Nd"((uint16_t)0xcf8));
    __asm__ volatile("inl %w1,%0" : "=a"(v) : "Nd"((uint16_t)0xcfc));
    return v;
}
void pci_init(void) {
    unsigned found = 0;
    for (unsigned b = 0; b < 256; b++)
        for (unsigned s = 0; s < 32; s++) {
            uint32_t id = pci_read(b, s, 0, 0);
            if ((id & 0xffff) == 0xffff)
                continue;
            found++;
            uint32_t cls = pci_read(b, s, 0, 8);
            klogf(LOG_DEBUG, "PCI %u:%u vendor=%x device=%x class=%x", b, s, id & 0xffff, id >> 16,
                  cls >> 24);
            uint32_t hdr = pci_read(b, s, 0, 0x0c);
            if ((hdr >> 16) & 0x80)
                for (unsigned f = 1; f < 8; f++) {
                    id = pci_read(b, s, f, 0);
                    if ((id & 0xffff) != 0xffff)
                        found++;
                }
        }
    klogf(LOG_INFO, "PCI enumeration found %u functions", found);
}
