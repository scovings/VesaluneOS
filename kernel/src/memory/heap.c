#include "heap.h"
#include "pmm.h"
#include "vmm.h"

#include "../core/log.h"
#include "../core/panic.h"
#include "../arch/x86_64/serial.h"

/*
 * Vela Core - Kernel Heap
 *
 * Dynamically expanding, first-fit allocator.
 * Backed by the PMM and VMM.
 */

#define HEAP_ALIGNMENT 16ULL
#define HEAP_MAGIC 0x56454C4148454150ULL
#define HEAP_INITIAL_PAGES 4

typedef struct heap_block {
    uint64_t magic;
    size_t size;
    struct heap_block *next;
    uint64_t used;
} heap_block_t;

_Static_assert(
    sizeof(heap_block_t) % HEAP_ALIGNMENT == 0,
    "Invalid heap header alignment"
);

static heap_block_t *head;
static size_t mapped_bytes;
static size_t allocated_bytes;
static bool initialized;

static size_t align_size(size_t size)
{
    return (size + HEAP_ALIGNMENT - 1)
           & ~(HEAP_ALIGNMENT - 1);
}

static void print_number(uint64_t value)
{
    char buffer[21];
    size_t length = 0;

    do {
        buffer[length++] = '0' + value % 10;
        value /= 10;
    } while (value);

    while (length)
        serial_putchar(buffer[--length]);
}

static void print_stat(
    const char *name,
    uint64_t value)
{
    serial_write("[HEAP ] ");
    serial_write(name);
    serial_write(": ");
    print_number(value);
    serial_write("\n");
}

static void verify_block(heap_block_t *block)
{
    if (block->magic != HEAP_MAGIC)
        kernel_panic("Heap metadata corrupted");
}

static void merge_free_blocks(void)
{
    heap_block_t *block = head;

    while (block && block->next) {
        verify_block(block);
        verify_block(block->next);

        heap_block_t *next = block->next;

        uintptr_t end =
            (uintptr_t)(block + 1) + block->size;

        if (!block->used &&
            !next->used &&
            end == (uintptr_t)next) {

            block->size +=
                sizeof(heap_block_t) + next->size;

            block->next = next->next;
            next->magic = 0;

        } else {
            block = next;
        }
    }
}

static bool heap_expand(size_t pages)
{
    if (!pages)
        return false;

    size_t remaining =
        (VMM_REGION_SIZE - mapped_bytes)
        / PMM_PAGE_SIZE;

    if (pages > remaining)
        return false;

    uintptr_t start =
        VMM_REGION_BASE + mapped_bytes;

    size_t completed = 0;

    /*
     * Allocate physical frames and map them into
     * a contiguous virtual address range.
     */

    for (; completed < pages; completed++) {
        uint64_t physical = pmm_alloc_page();

        if (!physical)
            break;

        uintptr_t address =
            start + completed * PMM_PAGE_SIZE;

        if (!vmm_map_page(address, physical)) {
            pmm_free_page(physical);
            break;
        }

        /* Clear newly mapped memory. */

        volatile uint64_t *memory =
            (volatile uint64_t *)address;

        for (size_t i = 0;
             i < PMM_PAGE_SIZE / sizeof(uint64_t);
             i++) {

            memory[i] = 0;
        }
    }

    /*
     * Roll back partial expansions on failure.
     */

    if (completed != pages) {
        while (completed) {
            completed--;

            uintptr_t address =
                start + completed * PMM_PAGE_SIZE;

            uint64_t physical;

            if (!vmm_translate(address, &physical))
                kernel_panic("Heap rollback failed");

            if (!vmm_unmap_page(address))
                kernel_panic("Heap unmapping failed");

            if (!pmm_free_page(physical))
                kernel_panic("Heap frame release failed");
        }

        return false;
    }

    size_t added_bytes = pages * PMM_PAGE_SIZE;

    heap_block_t *block =
        (heap_block_t *)start;

    block->magic = HEAP_MAGIC;
    block->size = added_bytes - sizeof(heap_block_t);
    block->next = NULL;
    block->used = false;

    if (!head) {
        head = block;
    } else {
        heap_block_t *last = head;

        while (last->next) {
            verify_block(last);
            last = last->next;
        }

        verify_block(last);
        last->next = block;
    }

    mapped_bytes += added_bytes;

    merge_free_blocks();

    return true;
}

bool heap_init(void)
{
    if (initialized)
        return false;

    head = NULL;
    mapped_bytes = 0;
    allocated_bytes = 0;

    if (!heap_expand(HEAP_INITIAL_PAGES))
        return false;

    initialized = true;

    log_write(LOG_INFO, "Heap",
              "Kernel heap initialized");

    return true;
}

static void split_block(
    heap_block_t *block,
    size_t size)
{
    size_t remaining = block->size - size;

    if (remaining <
        sizeof(heap_block_t) + HEAP_ALIGNMENT)
        return;

    heap_block_t *split =
        (heap_block_t *)
        ((uintptr_t)(block + 1) + size);

    split->magic = HEAP_MAGIC;

    split->size =
        remaining - sizeof(heap_block_t);

    split->used = false;
    split->next = block->next;

    block->size = size;
    block->next = split;
}

static heap_block_t *find_free_block(size_t size)
{
    heap_block_t *block = head;

    while (block) {
        verify_block(block);

        if (!block->used && block->size >= size)
            return block;

        block = block->next;
    }

    return NULL;
}

void *kmalloc(size_t size)
{
    if (!initialized || !size)
        return NULL;

    if (size >
        VMM_REGION_SIZE - sizeof(heap_block_t))
        return NULL;

    size = align_size(size);

    heap_block_t *block =
        find_free_block(size);

    if (!block) {
        /*
         * Account for any free space at the
         * end of the existing heap.
         */

        heap_block_t *last = head;

        while (last && last->next) {
            verify_block(last);
            last = last->next;
        }

        size_t required = size + sizeof(heap_block_t);

        if (last) {
            verify_block(last);

            if (!last->used)
                required = size - last->size;
        }

        size_t pages =
            (required + PMM_PAGE_SIZE - 1)
            / PMM_PAGE_SIZE;

        if (!heap_expand(pages))
            return NULL;

        block = find_free_block(size);

        if (!block)
            return NULL;
    }

    split_block(block, size);

    block->used = true;
    allocated_bytes += block->size;

    return (void *)(block + 1);
}

void *kcalloc(size_t count, size_t size)
{
    if (!count || !size)
        return NULL;

    /* Prevent multiplication overflow. */

    if (count > SIZE_MAX / size)
        return NULL;

    size_t bytes = count * size;

    uint8_t *memory = kmalloc(bytes);

    if (!memory)
        return NULL;

    for (size_t i = 0; i < bytes; i++)
        memory[i] = 0;

    return memory;
}

bool kfree(void *pointer)
{
    if (!pointer)
        return true;

    if (!initialized)
        return false;

    uintptr_t address = (uintptr_t)pointer;

    if (address < VMM_REGION_BASE ||
        address - VMM_REGION_BASE >= mapped_bytes)
        return false;

    heap_block_t *block = head;

    while (block) {
        verify_block(block);

        if ((void *)(block + 1) == pointer) {
            if (!block->used)
                return false;

            allocated_bytes -= block->size;

            block->used = false;

            merge_free_blocks();

            return true;
        }

        block = block->next;
    }

    return false;
}

size_t heap_capacity(void)
{
    return mapped_bytes;
}

size_t heap_used(void)
{
    return allocated_bytes;
}

void heap_print_stats(void)
{
    print_stat("Mapped bytes", mapped_bytes);
    print_stat("Allocated payload bytes",
               allocated_bytes);

    print_stat("Mapped pages",
               mapped_bytes / PMM_PAGE_SIZE);

    print_stat("Virtual limit bytes",
               VMM_REGION_SIZE);
}

bool heap_self_test(void)
{
    if (!initialized)
        return false;

    size_t before = heap_used();
    size_t capacity_before = heap_capacity();

    uint8_t *a = kmalloc(32);
    uint8_t *b = kmalloc(128);
    uint8_t *c = kcalloc(64, 4);

    if (!a || !b || !c)
        return false;

    if (a == b || a == c || b == c)
        return false;

    if ((uintptr_t)a % HEAP_ALIGNMENT ||
        (uintptr_t)b % HEAP_ALIGNMENT ||
        (uintptr_t)c % HEAP_ALIGNMENT)
        return false;

    /* Verify zero-initialized memory. */

    for (size_t i = 0; i < 256; i++) {
        if (c[i] != 0)
            return false;
    }

    /* Verify independent allocations. */

    for (size_t i = 0; i < 32; i++)
        a[i] = 0xA5;

    for (size_t i = 0; i < 128; i++)
        b[i] = 0x5A;

    for (size_t i = 0; i < 32; i++) {
        if (a[i] != 0xA5)
            return false;
    }

    for (size_t i = 0; i < 128; i++) {
        if (b[i] != 0x5A)
            return false;
    }

    if (kfree(a + 1))
        return false;

    if (!kfree(a))
        return false;

    if (kfree(a))
        return false;

    /* Verify reuse of released memory. */

    uint8_t *reused = kmalloc(32);

    if (reused != a)
        return false;

    if (!kfree(reused))
        return false;

    if (!kfree(b))
        return false;

    if (!kfree(c))
        return false;

    log_write(LOG_INFO, "Heap",
              "Allocation and reuse tests passed");

    /*
     * Force expansion beyond the initial heap.
     */

    size_t large_size = 64 * 1024;

    uint8_t *large = kmalloc(large_size);

    if (!large)
        return false;

    if (heap_capacity() <= capacity_before)
        return false;

    for (size_t i = 0; i < large_size; i++)
        large[i] = (uint8_t)(i ^ 0xA5);

    for (size_t i = 0; i < large_size; i++) {
        if (large[i] != (uint8_t)(i ^ 0xA5))
            return false;
    }

    if (!kfree(large))
        return false;

    log_write(LOG_INFO, "Heap",
              "Dynamic expansion test passed");

    /* Verify invalid allocation rejection. */

    if (kmalloc(0) != NULL)
        return false;

    if (kmalloc(SIZE_MAX) != NULL)
        return false;

    if (kcalloc(SIZE_MAX, 2) != NULL)
        return false;

    if (heap_used() != before)
        return false;

    /* All free blocks should have merged. */

    if (before == 0) {
        if (!head || head->used || head->next)
            return false;

        if (head->size !=
            mapped_bytes - sizeof(heap_block_t))
            return false;
    }

    log_write(LOG_INFO, "Heap",
              "Block coalescing test passed");

    return true;
}
