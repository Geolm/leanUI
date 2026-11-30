// leanUI manual playground (macOS only) : a live window built with sokol_app (window + input)
// and onedraw (Metal rendering) where every widget is drawn each frame, so you can click, drag,
// scroll and double-click for real. No screenshots, just poke at the widgets.
//
// Build and run :
//     cmake --build build --target leanui_manual && ./build/leanui_manual
//
// The app renders into the full-resolution framebuffer (high_dpi) but lays everything out in
// logical pixels via onedraw's canvas, so the layout below is written in 1440x900 logical
// coordinates with a 16px font, whatever the display scale is.

#include "sokol_app.h"
#include "onedraw.h"

#define LEAN_UI_IMPLEMENTATION   // single-header library : compile the implementation into this translation unit
#include "../lean_ui.h"

#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <math.h>

#define FONT_HEIGHT (16.f)
#define BG_COLOR    (0xFFECEEF2)   // a neutral grey-blue so the light-palette windows stand out

//-----------------------------------------------------------------------------------------------------------------------------
// state

struct ui_backend
{
    struct onedraw* r;
};

static struct onedraw* renderer;
static ui_context* ctx;
static struct ui_backend backend;
static void* od_buffer;
static void* ui_buffer;

static float app_time = 0.f;
static float mouse_x = -1000.f;    // framebuffer pixels, from sapp events
static float mouse_y = -1000.f;
static float wheel_accum = 0.f;
static enum ui_button_state button_event = button_idle;
static uint32_t click_count = 0;

static bool demo_toggle = false;
static bool demo_toggle2 = true;
static uint32_t demo_segmented = 2;
static float demo_slider = 5.f;
static float demo_drive = 1.f;
static float demo_pan = 0.f;
static float demo_volume = .7f;
static bool demo_chips[4] = {true, false, true, false};
static uint32_t demo_tab = 0;

//-----------------------------------------------------------------------------------------------------------------------------
// lean_ui renderer callbacks -> onedraw, colors are passed through unchanged

static void app_draw_box(float x, float y, float width, float height, float radius, uint32_t srgb_color, void* user)
{
    struct ui_backend* b = (struct ui_backend*) user;
    od_draw_box(b->r, x, y, x + width, y + height, radius, (draw_color)srgb_color);
}

// lean_ui starts every text line at the top of a row that is 1.5 * font_height tall ; the baked
// font's line box is taller than font_height, so center the line box in the row
static void app_draw_text(float x, float y, const char* text, size_t length, uint32_t srgb_color, void* user)
{
    struct ui_backend* b = (struct ui_backend*) user;
    float line_height = od_text_line_height(b->r, od_font_regular, FONT_HEIGHT);
    od_draw_string_view(b->r, x, y + (FONT_HEIGHT * 1.5f - line_height) * .5f, text, length, od_font_regular, FONT_HEIGHT, (draw_color)srgb_color);
}

static void app_draw_line(float x0, float y0, float x1, float y1, float width, uint32_t srgb_color, void* user)
{
    struct ui_backend* b = (struct ui_backend*) user;
    od_draw_line(b->r, x0, y0, x1, y1, width, (draw_color)srgb_color);
}

// lean_ui pushes one clip per window (ui_begin_window) and "resets" it to the full screen in
// ui_end_window() : the reset maps to a pop, the windows being the only clips of the frame.
// The app draws through a canvas, so the clip is pushed in canvas (logical) coordinates
static void app_set_clip_rect(uint16_t min_x, uint16_t min_y, uint16_t max_x, uint16_t max_y, void* user)
{
    struct ui_backend* b = (struct ui_backend*) user;
    if ((min_x == 0) && (min_y == 0) && (max_x == UINT16_MAX) && (max_y == UINT16_MAX))
        od_pop_clip(b->r);
    else
        od_canvas_cliprect(b->r, (float)min_x, (float)min_y, (float)max_x, (float)max_y);
}

static float app_text_width(const char* text, size_t length, void* user)
{
    struct ui_backend* b = (struct ui_backend*) user;
    return od_string_view_width(b->r, text, length, od_font_regular, FONT_HEIGHT);
}

//-----------------------------------------------------------------------------------------------------------------------------
// windows : every widget of the lib, plus the window options (resizable, no_chrome, pinned)

// The classic widgets. The content is taller than the window, so the scrollbar shows up
// (mouse wheel or gutter drag to scroll) ; the window itself is resizable from its corner
static void draw_classic_window(ui_context* c)
{
    ui_begin_window(c, "Classic", 40.f, 40.f, 560.f, 520.f, window_resizable);

    ui_text(c, align_left, "On the left");
    ui_text(c, align_right, "On the right");
    ui_newline(c);

    ui_value(c, "app time", "%2.2f sec", app_time);
    ui_value(c, "clicks", "%u", click_count);
    ui_text(c, align_center, "In the middle");
    ui_newline(c);
    ui_toggle(c, "This is a toggle", &demo_toggle);
    ui_toggle(c, "and another one", &demo_toggle2);

    ui_separator(c);
    ui_text(c, align_center, "Choose your destiny");
    ui_newline(c);
    const char* list[] = {"Novice", "Warrior", "Master", "Champion"};
    ui_segmented(c, list, 4, &demo_segmented);
    ui_text(c, align_left, "Your choice");
    ui_text(c, align_center, list[demo_segmented]);
    ui_newline(c);
    ui_separator(c);
    ui_slider(c, "Distance", 0.f, 100.f, 1.f, &demo_slider, "%3.2fkm");

    ui_separator(c);
    if (ui_button(c, "Count clicks", align_left))
        click_count++;
    ui_button(c, "Center Button", align_center);
    ui_button(c, "Right Button", align_right);
    ui_newline(c);

    ui_separator(c);
    ui_text(c, align_center, "Knobs (double-click to reset)");
    ui_newline(c);
    ui_knob(c, "drive", 1.f, 10.f, 2.f, &demo_drive);
    ui_knob(c, "pan", -1.f, 1.f, 0.f, &demo_pan);
    ui_knob(c, "volume", 0.f, 1.f, .7f, &demo_volume);
    ui_newline(c);

    ui_separator(c);
    const char* chips[] = {"Design", "Engineering", "Marketing", "Sales"};
    ui_chip(c, chips, demo_chips, 4);

    ui_separator(c);
    ui_text(c, align_center, "Wrapped paragraph");
    ui_newline(c);
    static const char paragraph[] =
        "leanUI wraps text on spaces to the window's content width.\n"
        "A hard break comes from a newline character."
        " The rest of the buffer is never drawn.";
    ui_paragraph(c, paragraph, 103);

    ui_separator(c);
    ui_text(c, align_center, "Custom content");
    ui_newline(c);

    // embed a bar chart below the cursor. It gets a fixed height in content space like any
    // other row, so it scrolls with the content : stretching it down to the window's visible
    // bottom edge instead would make its height depend on the current scroll offset, and the
    // final ui_advance() would land the cursor exactly at that bottom edge, so the content
    // would measure as "fits" and the window would never scroll
    const ui_rect* row = ui_get_layout(c);
    const float chart_h = 120.f;
    const float bars[] = {.35f, .8f, .55f, 1.f, .65f, .4f};
    const uint32_t num_bars = sizeof(bars)/sizeof(bars[0]);
    float slot = row->width / (float) num_bars;
    for (uint32_t i = 0; i < num_bars; ++i)
    {
        float bar_h = chart_h * bars[i];
        app_draw_box(row->x + slot * (float) i + slot*.15f, row->y + chart_h - bar_h, slot*.7f, bar_h, 4.f, 0xFFE68B3E, &backend);
    }
    app_draw_box(row->x, row->y + chart_h, row->width, 2.f, 1.f, 0x40553E2C, &backend); // baseline

    ui_advance(c, chart_h);

    ui_end_window(c);
}

// The targets oscillate over time so the eased fill is always in motion
static void draw_progress_window(ui_context* c)
{
    ui_begin_window(c, "Progress", 640.f, 40.f, 380.f, 150.f, 0);

    float download = .5f + .45f * sinf(app_time * .7f);
    float upload = .5f + .45f * sinf(app_time * .35f + 1.f);
    ui_progress(c, "Download", download, "%3.0f%%", download * 100.f);
    ui_progress(c, "Upload", upload, "%2.2fMB/s", upload * 2.5f);

    ui_end_window(c);
}

static void draw_tabs_window(ui_context* c)
{
    ui_begin_window(c, "Tabs", 640.f, 220.f, 380.f, 180.f, 0);

    const char* tabs[] = {"Overview", "Analytics", "Reports", "Settings"};
    ui_tabs(c, tabs, 4, &demo_tab);

    ui_text(c, align_left, "showing tab %u", demo_tab);

    ui_end_window(c);
}

// Content taller than the window : wheel or gutter-drag scrolling
static void draw_log_window(ui_context* c)
{
    ui_begin_window(c, "System log", 1060.f, 40.f, 340.f, 420.f, 0);

    ui_text(c, align_left, "System log");
    ui_newline(c);
    ui_separator(c);
    for (int i = 0; i < 14; ++i)
    {
        ui_text(c, align_left, "entry %02d : something happened", i);
        ui_newline(c);
    }
    ui_separator(c);

    const char note[] =
        "Scroll this window with the mouse wheel, or drag the scrollbar in the right gutter. "
        "Widgets scrolled outside the window cannot be clicked any more.";
    ui_paragraph(c, note, strlen(note));

    ui_end_window(c);
}

// A chromeless window : no border, no title, no resize handle, content starts at the top edge.
// It still scrolls, so the scrollbar shows even without chrome
static void draw_panel_window(ui_context* c)
{
    ui_begin_window(c, "Panel", 1060.f, 500.f, 340.f, 300.f, window_no_chrome);

    for (int i = 0; i < 14; ++i)
    {
        ui_text(c, align_left, "panel entry %02d : more text", i);
        ui_newline(c);
    }

    ui_end_window(c);
}

// below the tabs window
static void draw_pinned_window(ui_context* c)
{
    ui_begin_window(c, "Pinned", 640.f, 430.f, 260.f, 150.f, window_pinned);

    ui_text(c, align_left, "This window is pinned :");
    ui_newline(c);
    const char note[] = "dragging its title bar does nothing.";
    ui_paragraph(c, note, strlen(note));

    ui_end_window(c);
}

static void draw_all(ui_context* c)
{
    draw_classic_window(c);
    draw_progress_window(c);
    draw_tabs_window(c);
    draw_log_window(c);
    draw_panel_window(c);
    draw_pinned_window(c);
}

//-----------------------------------------------------------------------------------------------------------------------------
// sokol_app callbacks

static void app_init(void)
{
    sapp_environment env = sapp_get_environment();

    od_buffer = malloc(od_min_memory_size());
    // the app passes sokol_app's Metal device to onedraw (the pointers are Objective-C ids
    // tunneled as void* by sokol_app) ; onedraw keeps its own command queue
    renderer = od_init(&(onedraw_def)
    {
        .preallocated_buffer = od_buffer,
        .metal_device = (void*) env.metal.device,
        .viewport_width = (uint32_t) sapp_width(),
        .viewport_height = (uint32_t) sapp_height(),
        .srgb_backbuffer = false
    });
    if (renderer == NULL)
    {
        fprintf(stderr, "onedraw init failed\n");
        exit(1);
    }
    od_set_clear_color(renderer, BG_COLOR);

    ui_buffer = malloc(ui_min_memory_size());
    backend.r = renderer;
    ui_def def =
    {
        .preallocated_buffer = ui_buffer,
        .font_height = FONT_HEIGHT,
        .renderer_callbacks =
        {
            .draw_box = app_draw_box,
            .draw_text = app_draw_text,
            .draw_line = app_draw_line,
            .set_clip_rect = app_set_clip_rect,
            .text_width = app_text_width,
            .user = &backend
        }
    };
    ctx = ui_init(&def);
}

static void app_event(const sapp_event* ev)
{
    switch (ev->type)
    {
        case SAPP_EVENTTYPE_KEY_DOWN:
            // cmd+Q quits : sokol_app installs no application menu, so nothing else catches it
            if ((ev->key_code == SAPP_KEYCODE_Q) && (ev->modifiers & SAPP_MODIFIER_SUPER))
                sapp_request_quit();
            break;

        case SAPP_EVENTTYPE_MOUSE_MOVE:
            mouse_x = ev->mouse_x;
            mouse_y = ev->mouse_y;
            break;

        case SAPP_EVENTTYPE_MOUSE_LEAVE:
            // park the mouse far away so nothing stays hovered
            mouse_x = -1000.f;
            mouse_y = -1000.f;
            break;

        case SAPP_EVENTTYPE_MOUSE_DOWN:
            if (ev->mouse_button == SAPP_MOUSEBUTTON_LEFT)
                button_event = button_pressed;
            break;

        case SAPP_EVENTTYPE_MOUSE_UP:
            if (ev->mouse_button == SAPP_MOUSEBUTTON_LEFT)
                button_event = button_released;
            break;

        case SAPP_EVENTTYPE_MOUSE_SCROLL:
            wheel_accum += ev->scroll_y;
            break;

        case SAPP_EVENTTYPE_RESIZED:
            od_resize(renderer, (uint32_t) ev->framebuffer_width, (uint32_t) ev->framebuffer_height);
            break;

        default:
            break;
    }
}

static void app_frame(void)
{
    const float scale = sapp_dpi_scale();
    const float dt = (float) sapp_frame_duration();
    app_time += dt;

    // leanUI works in logical pixels : divide the framebuffer-space mouse by the dpi scale
    ui_update_mouse_pos(ctx, mouse_x / scale, mouse_y / scale);
    if (button_event != button_idle)
    {
        ui_update_mouse_button(ctx, button_event);
        button_event = button_idle;
    }
    if (wheel_accum != 0.f)
    {
        ui_update_mouse_wheel(ctx, wheel_accum);
        wheel_accum = 0.f;
    }

    // exactly once per frame, right before rendering : invalid while the window is obscured
    sapp_swapchain sc = sapp_acquire_swapchain();
    if (sc.invalid)
        return;

    // map the logical 1440x900-ish layout uniformly onto the framebuffer ; the canvas takes
    // effect at od_begin_frame() and must not change between begin/end frame
    od_set_canvas(renderer, 0.f, 0.f, (float) sapp_width() / scale, (float) sapp_height() / scale);

    od_begin_frame(renderer);
    ui_begin_frame(ctx, dt);
    draw_all(ctx);
    ui_end_frame(ctx);
    // onedraw flushes its command buffer and presents the drawable itself
    od_end_frame(renderer, (void*) sc.metal.current_drawable);
}

static void app_cleanup(void)
{
    od_terminate(renderer);
    free(od_buffer);
    free(ui_buffer);
}

// sokol_app runs in SOKOL_NO_ENTRY mode (see sokol_app_impl.mm) : main() lives here, in C
int main(void)
{
    sapp_desc desc =
    {
        .width = 1440,
        .height = 900,
        .window_title = "leanUI playground",
        .high_dpi = true,
        .init_cb = app_init,
        .frame_cb = app_frame,
        .event_cb = app_event,
        .cleanup_cb = app_cleanup
    };
    sapp_run(&desc);
    return 0;
}
