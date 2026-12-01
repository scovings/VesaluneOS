#include "core/version.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdnoreturn.h>
#include <limine.h>

#include "graphics/gfx.h"
#include "arch/x86_64/serial.h"
#include "core/log.h"
#include "core/panic.h"
#include "memory/pmm.h"
#include "memory/hhdm.h"
#include "memory/vmm.h"
#include "memory/heap.h"
#include "arch/x86_64/pic.h"
#include "arch/x86_64/pit.h"
#include "core/runtime.h"
#include "arch/x86_64/apic.h"
#include "arch/x86_64/keyboard.h"

/* Limine boot protocol. */

__attribute__((used, section(".limine_requests")))
static volatile uint64_t limine_base_revision[] =
    LIMINE_BASE_REVISION(6);

__attribute__((used, section(".limine_requests")))
static volatile struct limine_framebuffer_request
framebuffer_request = {
    .id = LIMINE_FRAMEBUFFER_REQUEST_ID,
    .revision = 0
};

__attribute__((used, section(".limine_requests")))
static volatile struct limine_memmap_request
memmap_request = {
    .id = LIMINE_MEMMAP_REQUEST_ID,
    .revision = 0
};
 
__attribute__((used, section(".limine_requests")))
static volatile struct limine_hhdm_request
hhdm_request = {
    .id = LIMINE_HHDM_REQUEST_ID,
    .revision = 0
};


__attribute__((used, section(".limine_requests_start")))
static volatile uint64_t limine_requests_start_marker[] =
    LIMINE_REQUESTS_START_MARKER;

__attribute__((used, section(".limine_requests_end")))
static volatile uint64_t limine_requests_end_marker[] =
    LIMINE_REQUESTS_END_MARKER;

static void centered_text(int y, const char *text,
                          int scale, uint32_t color)
{
    int x = ((int)gfx_width()
             - gfx_text_width(text, scale)) / 2;

    gfx_text(x, y, text, scale, color);
}

static void draw_logo(int cx, int cy)
{
    /* VesaluneOS signature V-shaped emblem. */

    for (int y = 0; y < 100; y++) {
        int offset = (100 - y) * 48 / 100;
        int thickness = 14;

        uint32_t color = RGB(
            146 - y / 15,
            217 - y * 86 / 100,
            255
        );

        gfx_rect(cx - offset - thickness / 2,
                 cy + y, thickness, 1, color);

        gfx_rect(cx + offset - thickness / 2,
                 cy + y, thickness, 1, color);
    }

    /* Small star above the emblem. */

    for (int y = -8; y <= 8; y++) {
        int half = 8 - (y < 0 ? -y : y);

        gfx_rect(cx - half, cy - 20 + y,
                 half * 2 + 1, 1,
                 RGB(243, 245, 255));
    }
}

static void vesa_splash(void)
{
    int cx = gfx_width() / 2;
    int cy = gfx_height() / 2;

    gfx_gradient(
        RGB(10, 15, 29),
        RGB(30, 39, 66)
    );

    draw_logo(cx, cy - 150);

    centered_text(cy - 12, "VESALUNEOS", 5,
                  RGB(243, 245, 255));

    centered_text(cy + 48, "SIMPLY EVERYTHING", 2,
                  RGB(155, 169, 198));

    /* Completed graphics initialization indicator. */

    gfx_rect(cx - 100, cy + 100,
             200, 4, RGB(152, 149, 255));

    centered_text(cy + 122, "KERNEL READY", 2,
                  RGB(155, 169, 198));

    centered_text(gfx_height() - 42,
                  VESA_SPLASH_VERSION, 2,
                  RGB(112, 127, 158));
}

#include "arch/x86_64/gdt.h"
#include "arch/x86_64/idt.h"
void kmain(void)
{
    bool serial_ok = serial_init();

    log_write(LOG_INFO, "Vesa",
              VESA_FULL_NAME);

    log_write(LOG_INFO, "Serial",
              "COM1 initialized at 115200 baud");

    if (!LIMINE_BASE_REVISION_SUPPORTED(
            limine_base_revision)) {
        kernel_panic("Unsupported Limine revision");
    }

    log_write(LOG_INFO, "Boot",
              "Limine protocol validated");

    if (framebuffer_request.response == NULL ||
        framebuffer_request.response->framebuffer_count < 1) {
        kernel_panic("No framebuffer available");
    }

    struct limine_framebuffer *fb =
        framebuffer_request.response->framebuffers[0];

    if (!gfx_init(fb)) {
        kernel_panic("Graphics initialization failed");
    }

    log_write(LOG_INFO, "Graphics",
              "Framebuffer initialized");

    log_write(LOG_INFO, "Graphics",
              "VesaGFX ready");

    /* Keep hardware interrupts disabled until IDT setup. */
    asm volatile("cli" ::: "memory");

    log_write(LOG_INFO, "CPU",
              "Initializing Global Descriptor Table");

    gdt_init();

    if (!gdt_verify()) {
        kernel_panic("GDT verification failed");
    }

    log_write(LOG_INFO, "CPU",
              "Global Descriptor Table loaded");

    log_write(LOG_INFO, "CPU",
              "Kernel segment registers verified");

    log_write(LOG_INFO, "CPU",
              "Initializing Interrupt Descriptor Table");

    idt_init();

    if (!idt_verify()) {
        kernel_panic("IDT verification failed");
    }

    log_write(LOG_INFO, "CPU",
              "Interrupt Descriptor Table loaded");

    log_write(LOG_INFO, "CPU",
              "32 exception handlers installed");

    log_write(LOG_INFO, "PMM",
              "Initializing physical memory");

    if (!pmm_init(memmap_request.response)) {
        kernel_panic("Memory initialization failed");
    }

    pmm_print_stats();

    log_write(LOG_INFO, "PMM",
              "Running allocator self-test");

    if (!pmm_self_test()) {
        kernel_panic("Memory allocator test failed");
    }

    log_write(LOG_INFO, "PMM",
              "Allocator self-test passed");

    log_write(LOG_INFO, "HHDM",
              "Initializing direct memory map");

    if (!hhdm_init(hhdm_request.response)) {
        kernel_panic("HHDM initialization failed");
    }

    log_write(LOG_INFO, "HHDM",
              "Testing physical memory access");

    if (!hhdm_self_test()) {
        kernel_panic("Physical memory access test failed");
    }

    log_write(LOG_INFO, "HHDM",
              "Physical memory read-write test passed");

    pmm_print_stats();

    log_write(LOG_INFO, "VMM",
              "Initializing virtual memory");

    if (!vmm_init()) {
        kernel_panic("VMM initialization failed");
    }

    log_write(LOG_INFO, "VMM",
              "Running address translation test");

    if (!vmm_self_test()) {
        kernel_panic("Address translation failed");
    }

    log_write(LOG_INFO, "VMM",
              "Address translation test passed");

    log_write(LOG_INFO, "VMM",
              "Initializing kernel mapping region");

    if (!vmm_mapping_init()) {
        kernel_panic("Mapping region initialization failed");
    }

    log_write(LOG_INFO, "VMM",
              "Running virtual mapping self-test");

    if (!vmm_mapping_self_test()) {
        kernel_panic("Virtual mapping test failed");
    }

    log_write(LOG_INFO, "VMM",
              "Virtual mapping self-test passed");

    pmm_print_stats();

    log_write(LOG_INFO, "Heap",
              "Initializing kernel heap");

    if (!heap_init()) {
        kernel_panic("Kernel heap initialization failed");
    }

    heap_print_stats();

    log_write(LOG_INFO, "Heap",
              "Running heap self-test");

    if (!heap_self_test()) {
        kernel_panic("Kernel heap self-test failed");
    }

    log_write(LOG_INFO, "Heap",
              "Kernel heap self-test passed");

    heap_print_stats();
    pmm_print_stats();

    log_write(LOG_INFO, "CPU",
              "Initializing hardware interrupts");

    pic_init();

    if (!apic_init_virtual_wire()) {
        kernel_panic("APIC initialization failed");
    }

    if (!pit_init()) {
        kernel_panic("System timer initialization failed");
    }

    log_write(LOG_INFO, "Input",
              "Initializing keyboard");

    if (!keyboard_init()) {
        log_write(LOG_WARN, "Input",
                  "Keyboard initialization failed");
    }

    vesa_splash();

    if (!serial_ok) {
        gfx_text(
            16, 16,
            "SERIAL UNAVAILABLE",
            2, RGB(255, 190, 120)
        );
    }

    log_write(LOG_INFO, "Kernel",
              "Boot sequence completed");

    runtime_start();
}
