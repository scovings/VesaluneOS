#include "keyboard.h"
#include "idt.h"
#include "pic.h"
#include "io.h"

#include "../../core/log.h"

/*
 * Vela Input
 * PS/2 keyboard driver
 *
 * IRQ-driven input with a single-producer,
 * single-consumer scancode ring buffer.
 */

#define PS2_DATA    0x60
#define PS2_STATUS  0x64
#define PS2_COMMAND 0x64

#define PS2_TIMEOUT 1000000
#define QUEUE_SIZE  128
#define QUEUE_MASK  (QUEUE_SIZE - 1)

static uint8_t queue[QUEUE_SIZE];

static volatile unsigned int queue_head;
static volatile unsigned int queue_tail;

static volatile uint64_t dropped_events;

static bool left_shift;
static bool right_shift;
static bool caps_lock;
static bool caps_pressed;
static bool extended;
static unsigned int pause_remaining;

extern void keyboard_irq_entry(void);

static const char normal_keys[128] = {
    [0x02] = '1', [0x03] = '2',
    [0x04] = '3', [0x05] = '4',
    [0x06] = '5', [0x07] = '6',
    [0x08] = '7', [0x09] = '8',
    [0x0A] = '9', [0x0B] = '0',

    [0x0C] = '-', [0x0D] = '=',
    [0x0E] = '\b', [0x0F] = '\t',

    [0x10] = 'q', [0x11] = 'w',
    [0x12] = 'e', [0x13] = 'r',
    [0x14] = 't', [0x15] = 'y',
    [0x16] = 'u', [0x17] = 'i',
    [0x18] = 'o', [0x19] = 'p',

    [0x1A] = '[', [0x1B] = ']',
    [0x1C] = '\n',

    [0x1E] = 'a', [0x1F] = 's',
    [0x20] = 'd', [0x21] = 'f',
    [0x22] = 'g', [0x23] = 'h',
    [0x24] = 'j', [0x25] = 'k',
    [0x26] = 'l',

    [0x27] = ';', [0x28] = '\'',
    [0x29] = '`', [0x2B] = '#',

    [0x2C] = 'z', [0x2D] = 'x',
    [0x2E] = 'c', [0x2F] = 'v',
    [0x30] = 'b', [0x31] = 'n',
    [0x32] = 'm',

    [0x33] = ',', [0x34] = '.',
    [0x35] = '/', [0x39] = ' ',
    [0x56] = '\\'
};

static const char shifted_keys[128] = {
    [0x02] = '!', [0x03] = '"',
    [0x05] = '$',
    [0x06] = '%', [0x07] = '^',
    [0x08] = '&', [0x09] = '*',
    [0x0A] = '(', [0x0B] = ')',

    [0x0C] = '_', [0x0D] = '+',
    [0x1A] = '{', [0x1B] = '}',
    [0x27] = ':', [0x28] = '@',
    [0x29] = '~', [0x2B] = '~',
    [0x33] = '<', [0x34] = '>',
    [0x35] = '?', [0x56] = '|'
};

static bool wait_write(void)
{
    for (unsigned int i = 0;
         i < PS2_TIMEOUT; i++) {

        if (!(inb(PS2_STATUS) & 2))
            return true;
    }

    return false;
}

static bool wait_read(void)
{
    for (unsigned int i = 0;
         i < PS2_TIMEOUT; i++) {

        if (inb(PS2_STATUS) & 1)
            return true;
    }

    return false;
}

static bool controller_command(uint8_t command)
{
    if (!wait_write())
        return false;

    outb(PS2_COMMAND, command);

    return true;
}

static bool controller_data(uint8_t data)
{
    if (!wait_write())
        return false;

    outb(PS2_DATA, data);

    return true;
}

static bool keyboard_command(uint8_t command)
{
    for (unsigned int attempt = 0;
         attempt < 3; attempt++) {

        if (!controller_data(command))
            return false;

        if (!wait_read())
            return false;

        uint8_t response = inb(PS2_DATA);

        if (response == 0xFA)
            return true;

        if (response != 0xFE)
            return false;
    }

    return false;
}

/* Called from the assembly IRQ handler. */

void keyboard_irq_handler(void)
{
    uint8_t status = inb(PS2_STATUS);

    if (status & 1) {
        uint8_t scancode = inb(PS2_DATA);

        /* Ignore auxiliary and corrupted data. */

        if (!(status & 0xE0)) {
            unsigned int head =
                __atomic_load_n(
                    &queue_head,
                    __ATOMIC_RELAXED
                );

            unsigned int next =
                (head + 1) & QUEUE_MASK;

            unsigned int tail =
                __atomic_load_n(
                    &queue_tail,
                    __ATOMIC_ACQUIRE
                );

            if (next != tail) {
                queue[head] = scancode;

                __atomic_store_n(
                    &queue_head,
                    next,
                    __ATOMIC_RELEASE
                );
            } else {
                dropped_events++;
            }
        }
    }

    pic_eoi(1);
}

/* Preserve interrupted CPU state. */

__asm__(
    ".text\n"
    ".global keyboard_irq_entry\n"
    ".type keyboard_irq_entry, @function\n"

    "keyboard_irq_entry:\n"
    "    pushq %rax\n"
    "    pushq %rbx\n"
    "    pushq %rcx\n"
    "    pushq %rdx\n"
    "    pushq %rsi\n"
    "    pushq %rdi\n"
    "    pushq %r8\n"
    "    pushq %r9\n"
    "    pushq %r10\n"
    "    pushq %r11\n"

    "    cld\n"
    "    movq %rsp, %rbx\n"
    "    andq $-16, %rsp\n"

    "    call keyboard_irq_handler\n"

    "    movq %rbx, %rsp\n"

    "    popq %r11\n"
    "    popq %r10\n"
    "    popq %r9\n"
    "    popq %r8\n"
    "    popq %rdi\n"
    "    popq %rsi\n"
    "    popq %rdx\n"
    "    popq %rcx\n"
    "    popq %rbx\n"
    "    popq %rax\n"

    "    iretq\n"

    ".size keyboard_irq_entry, "
    ".-keyboard_irq_entry\n"
);

bool keyboard_init(void)
{
    queue_head = 0;
    queue_tail = 0;
    dropped_events = 0;

    left_shift = false;
    right_shift = false;
    caps_lock = false;
    caps_pressed = false;
    extended = false;
    pause_remaining = 0;

    pic_mask(1);

    /* Disable both PS/2 ports temporarily. */

    if (!controller_command(0xAD))
        return false;

    if (!controller_command(0xA7))
        return false;

    /* Flush pending controller output. */

    for (unsigned int i = 0; i < 256; i++) {
        if (!(inb(PS2_STATUS) & 1))
            break;

        (void)inb(PS2_DATA);
    }

    if (inb(PS2_STATUS) & 1)
        return false;

    /* Read controller configuration. */

    if (!controller_command(0x20))
        return false;

    if (!wait_read())
        return false;

    uint8_t config = inb(PS2_DATA);

    /* Disable IRQs and enable translation. */

    config &= ~0x03U;
    config |= 0x40;

    if (!controller_command(0x60))
        return false;

    if (!controller_data(config))
        return false;

    /* Enable first PS/2 port. */

    if (!controller_command(0xAE))
        return false;

    /* Disable scanning and select set 2. */

    if (!keyboard_command(0xF5))
        return false;

    if (!keyboard_command(0xF0))
        return false;

    if (!keyboard_command(0x02))
        return false;

    if (!keyboard_command(0xF4))
        return false;

    /* Install IRQ1 at interrupt vector 33. */

    if (!idt_register_irq(
            33, keyboard_irq_entry))
        return false;

    /* Enable keyboard interrupts. */

    config |= 0x01;
    config &= ~0x10U;

    if (!controller_command(0x60))
        return false;

    if (!controller_data(config))
        return false;

    pic_unmask(1);

    log_write(LOG_INFO, "Keyboard",
              "PS/2 keyboard initialized");

    log_write(LOG_INFO, "Keyboard",
              "IRQ1 handler installed");

    return true;
}

static bool read_scancode(uint8_t *scancode)
{
    unsigned int tail =
        __atomic_load_n(
            &queue_tail,
            __ATOMIC_RELAXED
        );

    unsigned int head =
        __atomic_load_n(
            &queue_head,
            __ATOMIC_ACQUIRE
        );

    if (tail == head)
        return false;

    *scancode = queue[tail];

    __atomic_store_n(
        &queue_tail,
        (tail + 1) & QUEUE_MASK,
        __ATOMIC_RELEASE
    );

    return true;
}

bool keyboard_read_char(char *character)
{
    if (!character)
        return false;

    uint8_t code;

    while (read_scancode(&code)) {

        if (pause_remaining) {
            pause_remaining--;
            continue;
        }

        if (code == 0xE1) {
            pause_remaining = 5;
            extended = false;
            continue;
        }

        if (code == 0xE0) {
            extended = true;
            continue;
        }

        if (extended) {
            extended = false;
            continue;
        }

        bool released = (code & 0x80) != 0;

        code &= 0x7F;

        if (code == 0x2A) {
            left_shift = !released;
            continue;
        }

        if (code == 0x36) {
            right_shift = !released;
            continue;
        }

        if (code == 0x3A) {
            if (!released && !caps_pressed)
                caps_lock = !caps_lock;

            caps_pressed = !released;
            continue;
        }

        if (released)
            continue;

        char result = normal_keys[code];

        if (!result)
            continue;

        bool shift = left_shift || right_shift;

        if (result >= 'a' && result <= 'z') {
            if (shift != caps_lock)
                result -= 'a' - 'A';
        } else if (shift && shifted_keys[code]) {
            result = shifted_keys[code];
        }

        *character = result;

        return true;
    }

    return false;
}

uint64_t keyboard_dropped_events(void)
{
    return dropped_events;
}