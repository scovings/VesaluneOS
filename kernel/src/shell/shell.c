#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

#include "shell.h"

#include "../core/version.h"
#include "../console/console.h"
#include "../graphics/gfx.h"

#include "../memory/pmm.h"
#include "../memory/heap.h"
#include "../memory/vmm.h"

#include "../arch/x86_64/pit.h"
#include "../arch/x86_64/keyboard.h"

/*
 * VesaShell
 *
 * Native kernel command interpreter.
 */

#define SHELL_BUFFER_SIZE 256

#define SHELL_FG RGB(225, 231, 245)
#define SHELL_BG RGB(13, 18, 32)
#define SHELL_ACCENT RGB(146, 217, 255)
#define SHELL_SUCCESS RGB(138, 214, 174)
#define SHELL_ERROR RGB(255, 145, 163)

static char input[SHELL_BUFFER_SIZE];
static size_t input_length;

typedef void (*command_handler_t)(const char *);

typedef struct {
    const char *name;
    const char *description;
    command_handler_t handler;
} shell_command_t;

static void command_help(const char *args);
static void command_version(const char *args);
static void command_uptime(const char *args);
static void command_mem(const char *args);
static void command_heap(const char *args);
static void command_echo(const char *args);
static void command_clear(const char *args);
static void command_about(const char *args);
static void command_input(const char *args);
static void command_screen(const char *args);

static const shell_command_t commands[] = {
    {
        "help",
        "List available commands",
        command_help
    },
    {
        "version",
        "Display operating system version",
        command_version
    },
    {
        "uptime",
        "Display system uptime",
        command_uptime
    },
    {
        "mem",
        "Display physical memory statistics",
        command_mem
    },
    {
        "heap",
        "Display kernel heap statistics",
        command_heap
    },
    {
        "echo",
        "Print text to the console",
        command_echo
    },
    {
        "clear",
        "Clear the console",
        command_clear
    },
    {
        "about",
        "Information about VesaluneOS",
        command_about
    },
    {
        "input",
        "Display keyboard statistics",
        command_input
    },
    {
        "screen",
        "Display framebuffer information",
        command_screen
    }
};

#define COMMAND_COUNT \
    (sizeof(commands) / sizeof(commands[0]))

static bool strings_equal(
    const char *a,
    const char *b)
{
    while (*a && *b) {

        if (*a != *b)
            return false;

        a++;
        b++;
    }

    return *a == *b;
}

static void print_number(uint64_t value)
{
    char buffer[21];
    size_t length = 0;

    do {
        buffer[length++] =
            '0' + value % 10;

        value /= 10;

    } while (value);

    while (length)
        console_putchar(buffer[--length]);
}

static void print_value(
    const char *label,
    uint64_t value,
    const char *unit)
{
    console_write(label);
    print_number(value);

    if (unit)
        console_write(unit);

    console_putchar('\n');
}

static void print_error(const char *message)
{
    console_set_color(
        SHELL_ERROR,
        SHELL_BG
    );

    console_writeln(message);

    console_reset_color();
}

static void print_prompt(void)
{
    console_set_color(
        SHELL_ACCENT,
        SHELL_BG
    );

    console_write("vesa> ");

    console_reset_color();
}

static void command_help(const char *args)
{
    (void)args;

    console_set_color(
        SHELL_ACCENT,
        SHELL_BG
    );

    console_writeln("Available commands:");

    console_reset_color();

    console_putchar('\n');

    for (size_t i = 0;
         i < COMMAND_COUNT;
         i++) {

        console_write("  ");

        console_set_color(
            SHELL_ACCENT,
            SHELL_BG
        );

        console_write(commands[i].name);

        console_reset_color();

        size_t length = 0;

        while (commands[i].name[length])
            length++;

        while (length < 12) {
            console_putchar(' ');
            length++;
        }

        console_writeln(
            commands[i].description
        );
    }
}

static void command_version(const char *args)
{
    (void)args;

    console_writeln(VESA_FULL_NAME);

    console_write("Kernel: ");
    console_writeln(VESA_KERNEL_NAME);

    console_write("Architecture: ");
    console_writeln(VESA_ARCHITECTURE);
}

static void command_uptime(const char *args)
{
    (void)args;

    uint64_t seconds =
        pit_ticks() / PIT_FREQUENCY;

    uint64_t hours = seconds / 3600;
    uint64_t minutes = (seconds / 60) % 60;
    uint64_t remaining = seconds % 60;

    console_write("System uptime: ");

    print_number(hours);
    console_write("h ");

    print_number(minutes);
    console_write("m ");

    print_number(remaining);
    console_writeln("s");
}

static void command_mem(const char *args)
{
    (void)args;

    uint64_t total = pmm_total_pages();
    uint64_t free = pmm_free_pages();
    uint64_t used = pmm_used_pages();

    console_writeln("Physical memory:");
    console_putchar('\n');

    print_value(
        "  Managed memory: ",
        total * PMM_PAGE_SIZE / 1048576,
        " MiB"
    );

    print_value(
        "  Available memory: ",
        free * PMM_PAGE_SIZE / 1048576,
        " MiB"
    );

    print_value(
        "  Managed pages: ",
        total,
        NULL
    );

    print_value(
        "  Free pages: ",
        free,
        NULL
    );

    print_value(
        "  Allocated pages: ",
        used,
        NULL
    );

    print_value(
        "  Page size: ",
        PMM_PAGE_SIZE,
        " bytes"
    );
}

static void command_heap(const char *args)
{
    (void)args;

    console_writeln("Kernel heap:");
    console_putchar('\n');

    print_value(
        "  Mapped capacity: ",
        heap_capacity(),
        " bytes"
    );

    print_value(
        "  Allocated payload: ",
        heap_used(),
        " bytes"
    );

    print_value(
        "  Virtual limit: ",
        VMM_HEAP_SIZE,
        " bytes"
    );
}

static void command_echo(const char *args)
{
    console_writeln(args);
}

static void command_clear(const char *args)
{
    (void)args;

    console_clear();
}

static void command_about(const char *args)
{
    (void)args;

    console_set_color(
        SHELL_ACCENT,
        SHELL_BG
    );

    console_writeln(VESA_FULL_NAME);
    console_writeln("Simply Everything.");

    console_reset_color();

    console_putchar('\n');

    console_writeln(
        "An independently developed operating system."
    );

    console_writeln(
        "Designed for simplicity, performance"
    );

    console_writeln(
        "and developer freedom."
    );

    console_putchar('\n');

    console_writeln(
        "Genesis is the first generation of VesaluneOS."
    );

    console_writeln(
        "This is an experimental Genesis release."
    );
}

static void command_input(const char *args)
{
    (void)args;

    console_writeln("Input subsystem:");

    console_writeln(
        "  Driver: PS/2 keyboard"
    );

    print_value(
        "  Dropped scancodes: ",
        keyboard_dropped_events(),
        NULL
    );
}

static void command_screen(const char *args)
{
    (void)args;

    console_writeln("Framebuffer:");

    print_value(
        "  Width: ",
        gfx_width(),
        " pixels"
    );

    print_value(
        "  Height: ",
        gfx_height(),
        " pixels"
    );

    print_value(
        "  Console columns: ",
        console_columns(),
        NULL
    );

    print_value(
        "  Console rows: ",
        console_rows(),
        NULL
    );
}

static void execute_command(char *line)
{
    /* Ignore leading spaces. */

    while (*line == ' ')
        line++;

    if (!*line)
        return;

    char *name = line;

    /* Separate command name from arguments. */

    while (*line && *line != ' ')
        line++;

    if (*line) {
        *line = '\0';
        line++;
    }

    while (*line == ' ')
        line++;

    const char *args = line;

    /*
     * Command names are case insensitive.
     * Arguments retain their original case.
     */

    for (char *p = name; *p; p++) {

        if (*p >= 'A' && *p <= 'Z')
            *p += 'a' - 'A';
    }

    for (size_t i = 0;
         i < COMMAND_COUNT;
         i++) {

        if (strings_equal(
                name,
                commands[i].name)) {

            commands[i].handler(args);

            return;
        }
    }

    print_error("Unknown command.");

    console_write("Command: ");
    console_writeln(name);

    console_writeln(
        "Type 'help' for available commands."
    );
}

void shell_init(void)
{
    input_length = 0;
    input[0] = '\0';

    console_set_color(
        SHELL_ACCENT,
        SHELL_BG
    );

    console_writeln(VESA_FULL_NAME);

    console_reset_color();

    console_writeln(
        "Welcome to VesaShell."
    );

    console_set_color(
        SHELL_SUCCESS,
        SHELL_BG
    );

    console_writeln(
        "VesaCore is online."
    );

    console_reset_color();

    console_writeln(
        "Type 'help' to get started."
    );

    console_putchar('\n');

    print_prompt();
}

void shell_handle_char(char character)
{
    if (character == '\n') {

        console_putchar('\n');

        input[input_length] = '\0';

        execute_command(input);

        input_length = 0;
        input[0] = '\0';

        print_prompt();

        return;
    }

    if (character == '\b') {

        /*
         * Prevent deletion of the prompt
         * or previous command output.
         */

        if (input_length > 0) {

            input_length--;
            input[input_length] = '\0';

            console_putchar('\b');
        }

        return;
    }

    if (character < 32 || character > 126)
        return;

    if (input_length >= SHELL_BUFFER_SIZE - 1)
        return;

    /*
     * Keep command editing on a single row.
     * Multiline editing will be added later.
     *
     * Reserve six cells for the prompt and
     * one for the cursor.
     */

    unsigned int columns = console_columns();

    if (columns <= 7 ||
        input_length >= columns - 7)
        return;

    input[input_length++] = character;
    input[input_length] = '\0';

    console_putchar(character);
}