/*
 * TinyKernel - x86 paging
 *
 * The kernel runs identity mapped.  The start code maps the low 4 GiB with
 * large pages (2 MiB on x86-64, 4 MiB PSE pages on 32-bit).  Here the map
 * is tightened so that stray pointers fault instead of silently hitting
 * something:
 *   - page 0 is unmapped (null pointer dereferences trap)
 *   - everything above the top of RAM is unmapped, except device ranges
 *     the platform explicitly asks for
 */
#include <arch/x86.h>
#include <tk/compiler.h>
#include <tk/types.h>

#if ARCH_X86_64
typedef uint64_t pte_t;
#define LARGE_SHIFT 21
#define NUM_LARGE   2048u
#define PT_ENTRIES  512u
#else
typedef uint32_t pte_t;
#define LARGE_SHIFT 22
#define NUM_LARGE   1024u
#define PT_ENTRIES  1024u
#endif
#define LARGE_SIZE  (1ULL << LARGE_SHIFT)

#define PTE_PRESENT 0x01
#define PTE_WRITE   0x02
#define PTE_LARGE   0x80

extern pte_t x86_pd[NUM_LARGE];
/* 4 KiB granular table for the first large page, so page 0 can be left out */
static pte_t low_pt[PT_ENTRIES] __ALIGNED(4096);

static void flush_tlb(void) {
    x86_set_cr3(x86_get_cr3());
}

void x86_mmu_init(void) {
    low_pt[0] = 0;
    for (unsigned i = 1; i < PT_ENTRIES; i++)
        low_pt[i] = ((pte_t)i << 12) | PTE_PRESENT | PTE_WRITE;
    x86_pd[0] = (pte_t)(uintptr_t)low_pt | PTE_PRESENT | PTE_WRITE;
    flush_tlb();
}

void x86_mmu_set_ram_top(uint64_t top) {
    uint64_t first = (top + LARGE_SIZE - 1) >> LARGE_SHIFT;
    if (first == 0)
        first = 1;
    for (uint64_t i = first; i < NUM_LARGE; i++)
        x86_pd[i] = 0;
    flush_tlb();
}

void x86_mmu_map_device(uint64_t paddr, uint64_t len) {
    uint64_t first = paddr >> LARGE_SHIFT;
    uint64_t last = (paddr + len - 1) >> LARGE_SHIFT;
    for (uint64_t i = first; i <= last && i < NUM_LARGE; i++) {
        if (i != 0)
            x86_pd[i] = (pte_t)(i << LARGE_SHIFT) | PTE_PRESENT | PTE_WRITE | PTE_LARGE;
    }
    flush_tlb();
}
