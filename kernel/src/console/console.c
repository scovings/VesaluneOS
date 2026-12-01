#include "../core/version.h"
#include "console.h"
#include "../graphics/gfx.h"

/*
 * Vela Console
 *
 * Framebuffer-backed text console with
 * wrapping, scrolling and colored cells.
 */

#define CONSOLE_MAX_COLUMNS 160
#define CONSOLE_MAX_ROWS 100

#define CONSOLE_SCALE 2
#define CELL_WIDTH (6 * CONSOLE_SCALE)
#define CELL_HEIGHT (9 * CONSOLE_SCALE)

#define HEADER_HEIGHT 48
#define FOOTER_HEIGHT 32
#define CONSOLE_MARGIN 16

#define DEFAULT_FG RGB(225, 231, 245)
#define DEFAULT_BG RGB(13, 18, 32)
#define ACCENT_COLOR RGB(146, 217, 255)

typedef struct {
    char character;
    uint32_t foreground;
    uint32_t background;
} console_cell_t;

static console_cell_t cells
    [CONSOLE_MAX_ROWS]
    [CONSOLE_MAX_COLUMNS];

static unsigned int columns;
static unsigned int rows;

static unsigned int cursor_x;
static unsigned int cursor_y;

static uint32_t foreground = DEFAULT_FG;
static uint32_t background = DEFAULT_BG;

static bool initialized;
static bool cursor_visible = true;

static int cell_x(unsigned int x)
{
    return CONSOLE_MARGIN + x * CELL_WIDTH;
}

static int cell_y(unsigned int y)
{
    return HEADER_HEIGHT + y * CELL_HEIGHT;
}

static void draw_cell(
    unsigned int x,
    unsigned int y)
{
    if (x >= columns || y >= rows)
        return;

    console_cell_t *cell = &cells[y][x];

    gfx_rect(
        cell_x(x),
        cell_y(y),
        CELL_WIDTH,
        CELL_HEIGHT,
        cell->background
    );

    char text[2] = {
        cell->character,
        '\0'
    };

    gfx_text(
        cell_x(x),
        cell_y(y),
        text,
        CONSOLE_SCALE,
        cell->foreground
    );
}

static void blank_cell(
    unsigned int x,
    unsigned int y)
{
    cells[y][x].character = ' ';
    cells[y][x].foreground = foreground;
    cells[y][x].background = background;
}

static void draw_cursor(void)
{
    if (!initialized || !cursor_visible)
        return;

    gfx_rect(
        cell_x(cursor_x),
        cell_y(cursor_y) + CELL_HEIGHT - 3,
        CELL_WIDTH - 2,
        2,
        ACCENT_COLOR
    );
}

static void erase_cursor(void)
{
    if (!initialized)
        return;

    draw_cell(cursor_x, cursor_y);
}

static void redraw_console(void)
{
    for (unsigned int y = 0; y < rows; y++) {
        for (unsigned int x = 0; x < columns; x++) {
            draw_cell(x, y);
        }
    }

    draw_cursor();
}

static void draw_chrome(void)
{
    int width = (int)gfx_width();
    int height = (int)gfx_height();

    gfx_clear(DEFAULT_BG);

    gfx_rect(
        0, 0,
        width, 36,
        RGB(23, 30, 51)
    );

    gfx_text(
        16, 11,
        "Vela Console",
        2,
        ACCENT_COLOR
    );

    const char *version = VELA_CODENAME " " VELA_VERSION;

    int version_x =
        width - gfx_text_width(version, 1) - 16;

    if (version_x > 180) {
        gfx_text(
            version_x, 14,
            version, 1,
            RGB(155, 169, 198)
        );
    }

    gfx_rect(
        0, 36,
        width, 2,
        RGB(90, 88, 155)
    );

    gfx_rect(
        0, height - FOOTER_HEIGHT,
        width, FOOTER_HEIGHT,
        RGB(23, 30, 51)
    );

    gfx_text(
        16, height - 24,
        "System online",
        2,
        RGB(138, 214, 174)
    );
}

bool console_init(void)
{
    int width = (int)gfx_width();
    int height = (int)gfx_height();

    if (width <= CONSOLE_MARGIN * 2 ||
        height <= HEADER_HEIGHT + FOOTER_HEIGHT)
        return false;

    columns =
        (width - CONSOLE_MARGIN * 2)
        / CELL_WIDTH;

    rows =
        (height - HEADER_HEIGHT - FOOTER_HEIGHT)
        / CELL_HEIGHT;

    if (columns > CONSOLE_MAX_COLUMNS)
        columns = CONSOLE_MAX_COLUMNS;

    if (rows > CONSOLE_MAX_ROWS)
        rows = CONSOLE_MAX_ROWS;

    if (!columns || !rows)
        return false;

    initialized = true;

    cursor_x = 0;
    cursor_y = 0;

    console_clear();

    return true;
}

void console_clear(void)
{
    if (!initialized)
        return;

    cursor_x = 0;
    cursor_y = 0;

    draw_chrome();

    for (unsigned int y = 0; y < rows; y++) {
        for (unsigned int x = 0; x < columns; x++) {
            blank_cell(x, y);
        }
    }

    redraw_console();
}

static void scroll_up(void)
{
    for (unsigned int y = 1; y < rows; y++) {
        for (unsigned int x = 0; x < columns; x++) {

            cells[y - 1][x] = cells[y][x];
        }
    }

    for (unsigned int x = 0; x < columns; x++) {
        blank_cell(x, rows - 1);
    }

    cursor_y = rows - 1;

    redraw_console();
}

static void newline(void)
{
    cursor_x = 0;
    cursor_y++;

    if (cursor_y >= rows)
        scroll_up();
}

void console_putchar(char character)
{
    if (!initialized)
        return;

    erase_cursor();

    if (character == '\n') {

        newline();

    } else if (character == '\r') {

        cursor_x = 0;

    } else if (character == '\b') {

        if (cursor_x > 0) {
            cursor_x--;
        } else if (cursor_y > 0) {
            cursor_y--;
            cursor_x = columns - 1;
        }

        blank_cell(cursor_x, cursor_y);
        draw_cell(cursor_x, cursor_y);

    } else if (character == '\t') {

        unsigned int spaces =
            4 - (cursor_x % 4);

        for (unsigned int i = 0; i < spaces; i++) {
            console_putchar(' ');
        }

    } else if ((unsigned char)character >= 32 &&
               (unsigned char)character <= 126) {

        console_cell_t *cell =
            &cells[cursor_y][cursor_x];

        cell->character = character;
        cell->foreground = foreground;
        cell->background = background;

        draw_cell(cursor_x, cursor_y);

        cursor_x++;

        if (cursor_x >= columns)
            newline();
    }

    draw_cursor();
}

void console_write(const char *text)
{
    if (!text)
        return;

    while (*text) {
        console_putchar(*text++);
    }
}

void console_writeln(const char *text)
{
    console_write(text);
    console_putchar('\n');
}

void console_set_color(
    uint32_t fg,
    uint32_t bg)
{
    foreground = fg;
    background = bg;
}

void console_reset_color(void)
{
    foreground = DEFAULT_FG;
    background = DEFAULT_BG;
}

void console_cursor_visible(bool visible)
{
    erase_cursor();

    cursor_visible = visible;

    draw_cursor();
}

unsigned int console_columns(void)
{
    return columns;
}

unsigned int console_rows(void)
{
    return rows;
}