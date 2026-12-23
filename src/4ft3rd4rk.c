#define _POSIX_C_SOURCE 200809L
#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <X11/Xutil.h>
#include <cairo/cairo.h>
#include <cairo/cairo-xlib.h>
#include <errno.h>
#include <getopt.h>
#include <math.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "assets.h"

#ifndef VERSION
#define VERSION "dev"
#endif

#define PI 3.14159265358979323846
#define MAX_TOASTERS 50
#define MAX_ZAPS 32
#define MOUTH_A 118.0
#define MOUTH_B 16.0
#define CAPTURE 1.45
#define END 0.1
#define FLIGHT_ANGLE 39.0
#define FRAME_TIME (1.0 / 60.0)

typedef enum { WAIT, FLY, CAPTURED } Mode;
typedef struct { double x, y, w, h; } Rect;
typedef struct {
    double x, y, width, height, vx, vy, scale, alpha, rotation;
    double wait_until, age, theta, u, direction, blend, from_x, from_y;
    bool behind;
    Mode mode;
} Toaster;
typedef struct {
    double x, y, start;
    unsigned seed;
    bool active;
} Zap;
typedef struct {
    int width, height, count;
    double cx, cy, k, diagonal, elapsed;
    unsigned zap_sequence;
    Toaster toasters[MAX_TOASTERS];
    Zap zaps[MAX_ZAPS];
} Swarm;
typedef struct {
    cairo_surface_t *buddy, *tub_back, *tub_front;
} Assets;
typedef struct {
    const unsigned char *data;
    size_t remaining;
} ImageReader;

static volatile sig_atomic_t running = 1;

static void stop(int signal_number)
{
    (void)signal_number;
    running = 0;
}

static double random_unit(void)
{
    return (double)rand() / ((double)RAND_MAX + 1.0);
}

static double clamp(double value, double minimum, double maximum)
{
    return fmax(minimum, fmin(maximum, value));
}

static void resize_swarm(Swarm *swarm, int width, int height)
{
    swarm->width = width;
    swarm->height = height;
    double tub_width = fmin(0.5 * fmin(width, height), 520);
    swarm->cx = width * 0.97 - tub_width / 2;
    swarm->cy = height * 0.97 - tub_width * 100 / 160 / 2;
    swarm->k = tub_width / 320;
    swarm->diagonal = hypot(width, height);
}

static Rect toaster_rect(const Toaster *t)
{
    return (Rect){t->x + t->width * (1 - t->scale) / 2,
                  t->y + t->height * (1 - t->scale) / 2,
                  t->width * t->scale, t->height * t->scale};
}

static bool clear_spawn(const Swarm *swarm, const Toaster *t, double x, double y)
{
    for (int i = 0; i < swarm->count; i++) {
        const Toaster *other = &swarm->toasters[i];
        if (other == t || other->mode == WAIT)
            continue;
        Rect r = toaster_rect(other);
        if (x < r.x + r.w + 14 && r.x < x + t->width + 14 &&
            y < r.y + r.h + 14 && r.y < y + t->height + 14)
            return false;
    }
    return true;
}

static void launch(Swarm *swarm, Toaster *t, double x, double y)
{
    double speed = swarm->diagonal / (13 + 9 * random_unit());
    t->x = x;
    t->y = y;
    t->vx = speed * cos(FLIGHT_ANGLE * PI / 180);
    t->vy = speed * sin(FLIGHT_ANGLE * PI / 180);
    t->mode = FLY;
    t->scale = t->alpha = 1;
    t->rotation = t->age = 0;
    t->behind = false;
}

static void respawn(Swarm *swarm, Toaster *t)
{
    for (int attempt = 0; attempt < 18; attempt++) {
        bool left = random_unit() < 0.5;
        double x = left ? -t->width - 12 - 80 * random_unit()
                        : random_unit() * swarm->width * 0.62 - t->width / 2;
        double y = left ? random_unit() * swarm->height * 0.7 - t->height / 2
                        : -t->height - 12 - 80 * random_unit();
        if (clear_spawn(swarm, t, x, y)) {
            launch(swarm, t, x, y);
            return;
        }
    }
    t->mode = WAIT;
    t->wait_until = swarm->elapsed + 0.25;
}

static void init_swarm(Swarm *swarm, int width, int height, int count)
{
    memset(swarm, 0, sizeof(*swarm));
    swarm->count = count;
    resize_swarm(swarm, width, height);
    for (int i = 0; i < count; i++) {
        Toaster *t = &swarm->toasters[i];
        t->width = round(120 * (0.5 + 0.55 * random_unit()) + 60);
        t->height = round(t->width * 0.66875);
        for (int attempt = 0; attempt < 60; attempt++) {
            double x = -0.08 * width + 0.75 * random_unit() * width;
            double y = -0.05 * height + 0.75 * random_unit() * height;
            double distance = hypot(x + t->width / 2 - swarm->cx,
                                    y + t->height / 2 - swarm->cy);
            if (distance >= CAPTURE * MOUTH_A * swarm->k * 1.7 + t->width &&
                clear_spawn(swarm, t, x, y)) {
                launch(swarm, t, x, y);
                break;
            }
        }
        if (t->mode == WAIT)
            t->wait_until = 3 * random_unit();
    }
}

static void capture(Swarm *swarm, Toaster *t)
{
    double x = (t->x + t->width / 2 - swarm->cx) / swarm->k;
    double y = (t->y + t->height / 2 - swarm->cy) / swarm->k;
    t->mode = CAPTURED;
    t->theta = atan2(y / MOUTH_B, x / MOUTH_A);
    t->u = CAPTURE;
    t->direction = x * t->vy - y * t->vx >= 0 ? 1 : -1;
    t->blend = 0;
    t->from_x = t->x;
    t->from_y = t->y;
}

static void add_zap(Swarm *swarm, const Toaster *t)
{
    for (int i = 0; i < MAX_ZAPS; i++) {
        Zap *zap = &swarm->zaps[i];
        if (zap->active)
            continue;
        *zap = (Zap){t->x + t->width / 2, t->y + t->height / 2,
                     swarm->elapsed + 0.25, 7919 * ++swarm->zap_sequence, true};
        return;
    }
}

static void step_swarm(Swarm *swarm, double dt)
{
    swarm->elapsed += dt;
    double speed = swarm->diagonal / 17;
    double gravity = pow(0.95 * speed, 2) * swarm->diagonal * 0.3;
    double softening = pow(MOUTH_A * swarm->k * 0.6, 2);
    double capture_radius = CAPTURE * MOUTH_A * swarm->k;
    for (int i = 0; i < MAX_ZAPS; i++) {
        if (swarm->zaps[i].active && swarm->elapsed >= swarm->zaps[i].start + 0.52)
            swarm->zaps[i].active = false;
    }
    for (int i = 0; i < swarm->count; i++) {
        Toaster *t = &swarm->toasters[i];
        if (t->mode == WAIT) {
            if (swarm->elapsed >= t->wait_until)
                respawn(swarm, t);
            continue;
        }
        t->age += dt;
        if (t->mode == FLY) {
            double dx = swarm->cx - t->x - t->width / 2;
            double dy = swarm->cy - t->y - t->height / 2;
            double distance = hypot(dx, dy);
            if (distance > 0) {
                double acceleration = gravity / (distance * distance + softening);
                t->vx += acceleration * dx / distance * dt;
                t->vy += acceleration * dy / distance * dt;
            }
            t->x += t->vx * dt;
            t->y += t->vy * dt;
            double angle = atan2(t->vy, t->vx) * 180 / PI - FLIGHT_ANGLE;
            t->rotation += (clamp(angle, -35, 35) - t->rotation) * fmin(1, 4 * dt);
            if (distance < capture_radius)
                capture(swarm, t);
            else if (t->age > 1 && (t->x > swarm->width + 60 || t->y > swarm->height + 60 ||
                                   t->x + t->width < -500 || t->y + t->height < -500))
                respawn(swarm, t);
            continue;
        }
        t->u = fmax(END, t->u - 0.36 * t->u * dt);
        t->theta += 1.15 * t->direction * pow(t->u, -1.5) * dt;
        double x = swarm->cx + MOUTH_A * t->u * cos(t->theta) * swarm->k - t->width / 2;
        double y = swarm->cy + MOUTH_B * t->u * sin(t->theta) * swarm->k - t->height / 2;
        t->blend = fmin(1, t->blend + dt / 0.8);
        double blend = t->blend * t->blend * (3 - 2 * t->blend);
        t->x = t->from_x + (x - t->from_x) * blend;
        t->y = t->from_y + (y - t->from_y) * blend;
        t->rotation *= 1 - fmin(1, 2 * dt);
        double progress = fmax(0, (t->u - END) / (CAPTURE - END));
        t->behind = progress < 0.7;
        t->scale = pow(progress, 0.75) * (0.85 + 0.15 * sin(t->theta));
        t->alpha = fmin(1, 4 * progress);
        if (progress <= 0.015) {
            t->mode = WAIT;
            t->alpha = t->scale = 0;
            t->wait_until = swarm->elapsed + 0.6 + 2 * random_unit();
            add_zap(swarm, t);
        }
    }
}

static cairo_status_t read_png(void *closure, unsigned char *data, unsigned int length)
{
    ImageReader *reader = closure;
    if (length > reader->remaining)
        return CAIRO_STATUS_READ_ERROR;
    memcpy(data, reader->data, length);
    reader->data += length;
    reader->remaining -= length;
    return CAIRO_STATUS_SUCCESS;
}

static cairo_surface_t *load_png(const unsigned char *bytes, size_t length)
{
    ImageReader reader = {bytes, length};
    return cairo_image_surface_create_from_png_stream(read_png, &reader);
}

/* Each PNG is padded for its glow; width x height is the unpadded sprite box. */
static void draw_image(cairo_t *cr, cairo_surface_t *image, double width,
                       double height, double original_width, double original_height,
                       double margin, double alpha)
{
    cairo_save(cr);
    cairo_scale(cr, width / original_width, height / original_height);
    cairo_set_source_surface(cr, image, -original_width / 2 - margin,
                             -original_height / 2 - margin);
    cairo_pattern_set_filter(cairo_get_source(cr), CAIRO_FILTER_BILINEAR);
    cairo_paint_with_alpha(cr, alpha);
    cairo_restore(cr);
}

static void draw_tub(cairo_t *cr, const Swarm *swarm, cairo_surface_t *image)
{
    cairo_save(cr);
    cairo_translate(cr, swarm->cx, swarm->cy);
    draw_image(cr, image, 320 * swarm->k, 200 * swarm->k, 1040, 650, 42, 1);
    cairo_restore(cr);
}

static void draw_toaster(cairo_t *cr, const Toaster *t, cairo_surface_t *image, double elapsed)
{
    if (t->mode == WAIT || t->scale <= 0)
        return;
    /* Wing flap: squash between (1, 1) and (1.03, 0.9) on a 450 ms beat. */
    double flap = (1 - cos(elapsed * PI / 0.45)) / 2;
    cairo_save(cr);
    cairo_translate(cr, t->x + t->width / 2, t->y + t->height / 2);
    cairo_rotate(cr, t->rotation * PI / 180);
    cairo_scale(cr, t->scale * (1 + 0.03 * flap), t->scale * (1 - 0.1 * flap));
    draw_image(cr, image, t->width, t->height, 480, 321, 96, t->alpha);
    cairo_restore(cr);
}

static double zap_random(uint32_t *state)
{
    *state = (uint32_t)((uint64_t)*state * 16807 % 2147483647);
    return *state / 2147483647.0;
}

static void zap_stroke(cairo_t *cr, double width, double alpha)
{
    /* A cyan core surrounded by a soft blue halo. */
    cairo_set_source_rgba(cr, 0.22, 0.78, 1, alpha * 0.15);
    cairo_set_line_width(cr, width + 5);
    cairo_stroke_preserve(cr);
    cairo_set_source_rgba(cr, 0.22, 0.78, 1, alpha * 0.32);
    cairo_set_line_width(cr, width + 2);
    cairo_stroke_preserve(cr);
    cairo_set_source_rgba(cr, 0.22, 0.78, 1, alpha);
    cairo_set_line_width(cr, width);
    cairo_stroke(cr);
}

static void draw_zap(cairo_t *cr, const Swarm *swarm, const Zap *zap)
{
    double t = (swarm->elapsed - zap->start) / 0.52;
    if (!zap->active || t < 0 || t >= 1)
        return;
    double p = t < 0.25 ? t / 0.25 : (t - 0.25) / 0.75;
    double ease = 1 - pow(1 - p, 3);
    double scale = t < 0.25 ? 0.4 + 0.6 * ease : 1 + 0.35 * ease;
    double alpha = 0.85 * (t < 0.25 ? ease : 1 - ease);
    cairo_save(cr);
    cairo_translate(cr, zap->x, zap->y);
    cairo_scale(cr, scale * swarm->k * 0.9, scale * swarm->k * 0.9);
    cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    cairo_save(cr);
    cairo_scale(cr, 22, 9);
    cairo_arc(cr, 0, 0, 1, 0, 2 * PI);
    cairo_restore(cr);
    zap_stroke(cr, 2, alpha * 0.7);
    uint32_t seed = zap->seed;
    for (int i = 0; i < 6; i++) {
        double angle = i / 6.0 * 2 * PI + 0.6 * zap_random(&seed);
        cairo_move_to(cr, 8 * cos(angle), 8 * sin(angle) * 0.6);
        for (int r = 16; r <= 40; r += 12) {
            double wiggle = angle + 0.7 * (zap_random(&seed) - 0.5);
            cairo_line_to(cr, r * cos(wiggle), r * sin(wiggle) * 0.6);
        }
    }
    zap_stroke(cr, 1.6, alpha * 0.85);
    cairo_restore(cr);
}

static void render(cairo_t *cr, const Swarm *swarm, const Assets *assets)
{
    cairo_set_source_rgb(cr, 5.0 / 255, 5.0 / 255, 10.0 / 255);
    cairo_paint(cr);
    draw_tub(cr, swarm, assets->tub_back);
    for (int i = 0; i < swarm->count; i++) {
        if (swarm->toasters[i].behind)
            draw_toaster(cr, &swarm->toasters[i], assets->buddy, swarm->elapsed);
    }
    draw_tub(cr, swarm, assets->tub_front);
    for (int i = 0; i < swarm->count; i++) {
        if (!swarm->toasters[i].behind)
            draw_toaster(cr, &swarm->toasters[i], assets->buddy, swarm->elapsed);
    }
    for (int i = 0; i < MAX_ZAPS; i++)
        draw_zap(cr, swarm, &swarm->zaps[i]);
}

static double now(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec / 1e9;
}

static bool parse_integer(const char *text, unsigned long *value)
{
    char *end;
    errno = 0;
    if (!text || !*text || *text == '-')
        return false;
    *value = strtoul(text, &end, 0);
    return !errno && !*end;
}

static void usage(FILE *file, const char *name)
{
    fprintf(file, "Usage: %s [--window | --window-id ID | --root] [options]\n"
                  "  --window        Open a resizable preview window\n"
                  "  --window-id ID  Render in an existing X11 window\n"
                  "  --root          xscreensaver mode: draw in $XSCREENSAVER_WINDOW\n"
                  "                  (or the root window); the daemon handles input\n"
                  "  --display NAME  X display to use\n"
                  "  --count N       Number of toasters (1-50; default 7)\n"
                  "  --speed N       Animation speed (0.1-3; default 1)\n"
                  "  --seed N        Set the random seed\n"
                  "  --version       Show the version\n"
                  "  --help          Show this help\n"
                  "Without options, opens fullscreen. Move the mouse, press a key or click to exit.\n", name);
}

static int x_error(Display *display, XErrorEvent *event)
{
    if (event->error_code == BadWindow || event->error_code == BadDrawable) {
        running = 0;
        return 0;
    }
    char message[128];
    XGetErrorText(display, event->error_code, message, sizeof(message));
    fprintf(stderr, "X11 error: %s\n", message);
    running = 0;
    return 0;
}

int main(int argc, char **argv)
{
    bool preview = false, root_mode = false;
    Window target = None;
    const char *display_name = NULL;
    int count = 7;
    double speed = 1;
    unsigned long seed = (unsigned long)time(NULL) ^ (unsigned long)getpid();
    static const struct option options[] = {
        {"window", no_argument, NULL, 'w'},
        {"window-id", required_argument, NULL, 'i'}, {"display", required_argument, NULL, 'd'},
        {"count", required_argument, NULL, 'c'}, {"speed", required_argument, NULL, 's'},
        {"seed", required_argument, NULL, 'n'}, {"help", no_argument, NULL, 'h'},
        {"root", no_argument, NULL, 'r'}, {"version", no_argument, NULL, 'v'},
        {NULL, 0, NULL, 0}
    };
    int option;
    while ((option = getopt_long_only(argc, argv, "", options, NULL)) != -1) {
        unsigned long value;
        char *end;
        switch (option) {
        case 'w': preview = true; break;
        case 'i':
            if (!parse_integer(optarg, &value) || !value) goto bad_option;
            target = (Window)value;
            break;
        case 'd': display_name = optarg; break;
        case 'c':
            if (!parse_integer(optarg, &value) || value < 1 || value > MAX_TOASTERS) goto bad_option;
            count = (int)value;
            break;
        case 's':
            speed = strtod(optarg, &end);
            if (!*optarg || *end || !isfinite(speed) || speed < 0.1 || speed > 3) goto bad_option;
            break;
        case 'n': if (!parse_integer(optarg, &seed)) goto bad_option; break;
        case 'r': root_mode = true; break;
        case 'h': usage(stdout, argv[0]); return 0;
        case 'v': puts("4ft3rd4rk " VERSION); return 0;
        default: goto bad_option;
        }
    }
    if (optind != argc || preview + root_mode + (target != None) > 1) goto bad_option;
    srand((unsigned int)seed);
    Display *display = XOpenDisplay(display_name);
    if (!display) {
        fprintf(stderr, "Cannot open X display\n");
        return 1;
    }
    XSetErrorHandler(x_error);
    int screen = DefaultScreen(display);
    Window desktop = RootWindow(display, screen);
    if (root_mode) {
        unsigned long value;
        const char *env = getenv("XSCREENSAVER_WINDOW");
        target = env && parse_integer(env, &value) && value ? (Window)value : desktop;
    }
    bool own_window = !target;
    Atom wm_delete = None;
    Cursor cursor = None;
    if (own_window) {
        int width = preview ? 960 : DisplayWidth(display, screen);
        int height = preview ? 600 : DisplayHeight(display, screen);
        target = XCreateSimpleWindow(display, desktop, 0, 0, width, height, 0, 0, 0);
        XStoreName(display, target, "4ft3rd4rk");
        XClassHint hint = {"4ft3rd4rk", "4ft3rd4rk"};
        XSetClassHint(display, target, &hint);
        wm_delete = XInternAtom(display, "WM_DELETE_WINDOW", False);
        XSetWMProtocols(display, target, &wm_delete, 1);
        if (!preview) {
            Atom state = XInternAtom(display, "_NET_WM_STATE", False);
            Atom fullscreen = XInternAtom(display, "_NET_WM_STATE_FULLSCREEN", False);
            XChangeProperty(display, target, state, XA_ATOM, 32, PropModeReplace,
                            (unsigned char *)&fullscreen, 1);
            char bitmap[] = {0};
            Pixmap blank = XCreateBitmapFromData(display, target, bitmap, 1, 1);
            XColor color = {0};
            cursor = XCreatePixmapCursor(display, blank, blank, &color, &color, 0, 0);
            XFreePixmap(display, blank);
            XDefineCursor(display, target, cursor);
        }
    }
    XWindowAttributes attributes;
    if (!XGetWindowAttributes(display, target, &attributes)) {
        fprintf(stderr, "Cannot access target X11 window\n");
        XCloseDisplay(display);
        return 1;
    }
    long event_mask = StructureNotifyMask | ExposureMask;
    if (own_window) event_mask |= KeyPressMask | ButtonPressMask;
    if (own_window && !preview) event_mask |= PointerMotionMask;
    XSelectInput(display, target, event_mask);
    if (own_window) XMapRaised(display, target);
    int pointer_x = 0, pointer_y = 0, child_x, child_y;
    unsigned int pointer_mask;
    Window pointer_root, pointer_child;
    if (own_window && !preview)
        XQueryPointer(display, desktop, &pointer_root, &pointer_child, &pointer_x,
                      &pointer_y, &child_x, &child_y, &pointer_mask);
    signal(SIGINT, stop);
    signal(SIGTERM, stop);
    Assets assets = {load_png(buddy_png, sizeof(buddy_png)),
                     load_png(tub_back_png, sizeof(tub_back_png)),
                     load_png(tub_front_png, sizeof(tub_front_png))};
    if (cairo_surface_status(assets.buddy) || cairo_surface_status(assets.tub_back) ||
        cairo_surface_status(assets.tub_front)) {
        fprintf(stderr, "Could not decode embedded artwork\n");
        running = 0;
    }
    int result = running ? 0 : 1;
    Swarm swarm;
    double scene_scale = fmin(1, fmin(attributes.width / 800.0, attributes.height / 600.0));
    init_swarm(&swarm, (int)round(attributes.width / scene_scale),
               (int)round(attributes.height / scene_scale), count);
    Pixmap buffer = None;
    cairo_surface_t *surface = NULL;
    cairo_t *cr = NULL;
    GC gc = XCreateGC(display, target, 0, NULL);
    int width = attributes.width, height = attributes.height;
    int buffer_width = 0, buffer_height = 0;
    double last = now();
    while (running) {
        double frame_start = now();
        while (XPending(display)) {
            XEvent event;
            XNextEvent(display, &event);
            if (event.type == ConfigureNotify) {
                width = event.xconfigure.width;
                height = event.xconfigure.height;
            } else if (own_window && !preview && event.type == MotionNotify &&
                       hypot(event.xmotion.x_root - pointer_x, event.xmotion.y_root - pointer_y) > 8) {
                running = 0;
            } else if (event.type == DestroyNotify ||
                       (own_window && (event.type == KeyPress || event.type == ButtonPress ||
                       (event.type == ClientMessage && (Atom)event.xclient.data.l[0] == wm_delete)))) {
                running = 0;
            }
        }
        if (!running) break;
        if (!buffer || width != buffer_width || height != buffer_height) {
            if (cr) cairo_destroy(cr);
            if (surface) cairo_surface_destroy(surface);
            if (buffer) XFreePixmap(display, buffer);
            /* Scale small preview windows to keep the whole scene visible. */
            scene_scale = fmin(1, fmin(width / 800.0, height / 600.0));
            resize_swarm(&swarm, (int)round(width / scene_scale), (int)round(height / scene_scale));
            buffer_width = width;
            buffer_height = height;
            buffer = XCreatePixmap(display, target, width, height, attributes.depth);
            surface = cairo_xlib_surface_create(display, buffer, attributes.visual, width, height);
            cr = cairo_create(surface);
            cairo_scale(cr, scene_scale, scene_scale);
        }
        step_swarm(&swarm, clamp(frame_start - last, 0, 0.05) * speed);
        last = frame_start;
        render(cr, &swarm, &assets);
        cairo_surface_flush(surface);
        if (cairo_status(cr) != CAIRO_STATUS_SUCCESS) {
            fprintf(stderr, "Rendering failed: %s\n", cairo_status_to_string(cairo_status(cr)));
            result = 1;
            break;
        }
        XCopyArea(display, buffer, target, gc, 0, 0, width, height, 0, 0);
        XFlush(display);
        double remaining = FRAME_TIME - (now() - frame_start);
        if (remaining > 0) {
            struct timespec sleep_time = {0, (long)(remaining * 1e9)};
            nanosleep(&sleep_time, NULL);
        }
    }
    if (cr) cairo_destroy(cr);
    if (surface) cairo_surface_destroy(surface);
    if (buffer) XFreePixmap(display, buffer);
    cairo_surface_destroy(assets.buddy);
    cairo_surface_destroy(assets.tub_back);
    cairo_surface_destroy(assets.tub_front);
    XFreeGC(display, gc);
    if (cursor) XFreeCursor(display, cursor);
    XCloseDisplay(display);
    return result;

bad_option:
    usage(stderr, argv[0]);
    return 2;
}
