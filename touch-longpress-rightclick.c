/*
 * Convert a stationary XInput2 touchscreen long press into a right click.
 *
 * This helper is intentionally small and user-session scoped. It does not
 * grab or disable the touchscreen; normal tap, double-tap, and drag behavior
 * stays with X.Org/libinput and the desktop environment.
 */

#include <X11/Xlib.h>
#include <X11/extensions/XInput2.h>
#include <X11/extensions/XTest.h>

#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <time.h>
#include <unistd.h>

typedef struct {
    int active;
    int detail;
    int moved;
    int sent;
    double start_x;
    double start_y;
    double current_x;
    double current_y;
    long long start_ms;
    long long deadline_ms;
} TouchState;

static const char *device_name;
static int verbose;
static int hold_ms = 560;
static int move_threshold = 32;
static int button = 3;
static int tap_button = 1;

static long long
monotonic_ms(void)
{
    struct timespec ts;

    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0)
        return 0;

    return ts.tv_sec * 1000LL + ts.tv_nsec / 1000000LL;
}

static void
usage(int status)
{
    fprintf(stderr,
            "Usage: touch-longpress-rightclick [-n device-name] [-t ms] [-m pixels] [-b button] [-l button] [-v]\n"
            "  -n  Use the named touchscreen instead of auto-detecting one\n"
            "  -t  Long-press time in milliseconds, default 560\n"
            "  -m  Movement tolerance in root-window pixels, default 32\n"
            "  -b  Button to generate, default 3\n"
            "  -l  Button to generate for a normal tap, default 1\n"
            "  -v  Print diagnostic messages\n");
    exit(status);
}

static int
is_direct_touchscreen(const XIDeviceInfo *device)
{
    for (int i = 0; i < device->num_classes; i++) {
        XIAnyClassInfo *class = device->classes[i];

        if (class->type == XITouchClass) {
            XITouchClassInfo *touch = (XITouchClassInfo *) class;

            return touch->mode == XIDirectTouch;
        }
    }

    return 0;
}

static int
find_touchscreen(Display *display)
{
    XIDeviceInfo *devices;
    int ndevices;
    int deviceid = -1;

    devices = XIQueryDevice(display, XIAllDevices, &ndevices);
    if (!devices)
        return -1;

    for (int i = 0; i < ndevices; i++) {
        if (device_name && strcmp(devices[i].name, device_name) != 0)
            continue;
        if (!is_direct_touchscreen(&devices[i]))
            continue;

        deviceid = devices[i].deviceid;
        if (verbose)
            fprintf(stderr, "Using touchscreen: %s (id %d)\n",
                    devices[i].name, deviceid);
        break;
    }

    XIFreeDeviceInfo(devices);
    return deviceid;
}

static void
select_touch_events(Display *display, int deviceid)
{
    unsigned char mask[XIMaskLen(XI_TouchEnd)] = { 0 };
    XIEventMask event_mask;
    int major = 2;
    int minor = 2;

    if (XIQueryVersion(display, &major, &minor) != Success) {
        fprintf(stderr, "XInput2 touch events are not available.\n");
        exit(1);
    }

    XISetMask(mask, XI_TouchBegin);
    XISetMask(mask, XI_TouchUpdate);
    XISetMask(mask, XI_TouchEnd);

    event_mask.deviceid = deviceid;
    event_mask.mask_len = sizeof(mask);
    event_mask.mask = mask;

    XISelectEvents(display, DefaultRootWindow(display), &event_mask, 1);
    XFlush(display);
}

static void
send_button_click(Display *display, TouchState *touch, int click_button,
                  const char *reason)
{
    int x = (int) floor(touch->current_x + 0.5);
    int y = (int) floor(touch->current_y + 0.5);

    XTestFakeMotionEvent(display, -1, x, y, CurrentTime);
    XTestFakeButtonEvent(display, click_button, True, CurrentTime);
    XTestFakeButtonEvent(display, click_button, False, CurrentTime);
    XFlush(display);

    if (verbose)
        fprintf(stderr, "%s generated button %d at %d,%d\n",
                reason, click_button, x, y);
}

static void
fire_right_click(Display *display, TouchState *touch)
{
    send_button_click(display, touch, button, "Long press");
    touch->sent = 1;
}

static void
handle_touch_event(Display *display, TouchState *touch, XIDeviceEvent *event)
{
    double dx;
    double dy;

    switch (event->evtype) {
    case XI_TouchBegin:
        if (touch->active) {
            touch->moved = 1;
            return;
        }

        touch->active = 1;
        touch->detail = event->detail;
        touch->moved = 0;
        touch->sent = 0;
        touch->start_x = event->root_x;
        touch->start_y = event->root_y;
        touch->current_x = event->root_x;
        touch->current_y = event->root_y;
        touch->start_ms = monotonic_ms();
        touch->deadline_ms = touch->start_ms + hold_ms;

        if (verbose)
            fprintf(stderr, "Touch begin detail=%d at %.1f,%.1f\n",
                    touch->detail, touch->start_x, touch->start_y);
        break;

    case XI_TouchUpdate:
        if (!touch->active || event->detail != touch->detail)
            return;

        touch->current_x = event->root_x;
        touch->current_y = event->root_y;
        dx = touch->current_x - touch->start_x;
        dy = touch->current_y - touch->start_y;

        if (!touch->sent && hypot(dx, dy) > move_threshold) {
            if (!touch->moved && verbose)
                fprintf(stderr, "Touch moved, long press cancelled\n");
            touch->moved = 1;
        }
        break;

    case XI_TouchEnd:
        if (!touch->active || event->detail != touch->detail)
            return;

        if (verbose)
            fprintf(stderr, "Touch end detail=%d sent=%d moved=%d\n",
                    touch->detail, touch->sent, touch->moved);
        if (touch->sent) {
            if (verbose)
                fprintf(stderr, "Touch end reopens context menu\n");
            send_button_click(display, touch, button, "Touch end");
        }
        else if (!touch->moved) {
            send_button_click(display, touch, tap_button, "Tap");
        }
        memset(touch, 0, sizeof(*touch));
        break;
    }
}

int
main(int argc, char **argv)
{
    Display *display;
    int xi_opcode;
    int xi_event;
    int xi_error;
    int deviceid;
    int xfd;
    int opt;
    TouchState touch = { 0 };

    while ((opt = getopt(argc, argv, "hn:t:m:b:l:v")) != -1) {
        switch (opt) {
        case 'n':
            device_name = optarg;
            break;
        case 't':
            hold_ms = atoi(optarg);
            break;
        case 'm':
            move_threshold = atoi(optarg);
            break;
        case 'b':
            button = atoi(optarg);
            break;
        case 'l':
            tap_button = atoi(optarg);
            break;
        case 'v':
            verbose = 1;
            break;
        case 'h':
            usage(0);
            break;
        default:
            usage(2);
            break;
        }
    }

    if (hold_ms < 100 || hold_ms > 5000 ||
        move_threshold < 0 || move_threshold > 500 ||
        button < 1 || button > 32 ||
        tap_button < 1 || tap_button > 32)
        usage(2);

    display = XOpenDisplay(NULL);
    if (!display) {
        fprintf(stderr, "Cannot open X display.\n");
        return 1;
    }

    if (!XQueryExtension(display, "XInputExtension", &xi_opcode, &xi_event,
                         &xi_error)) {
        fprintf(stderr, "XInput extension is not available.\n");
        return 1;
    }

    deviceid = find_touchscreen(display);
    if (deviceid < 0) {
        fprintf(stderr, "No direct touchscreen found.\n");
        return 1;
    }

    select_touch_events(display, deviceid);
    xfd = ConnectionNumber(display);

    for (;;) {
        long long now;

        while (XPending(display)) {
            XEvent event;

            XNextEvent(display, &event);
            if (event.xcookie.type != GenericEvent ||
                event.xcookie.extension != xi_opcode)
                continue;
            if (!XGetEventData(display, &event.xcookie))
                continue;

            if (event.xcookie.evtype == XI_TouchBegin ||
                event.xcookie.evtype == XI_TouchUpdate ||
                event.xcookie.evtype == XI_TouchEnd) {
                handle_touch_event(display, &touch,
                                   (XIDeviceEvent *) event.xcookie.data);
            }

            XFreeEventData(display, &event.xcookie);
        }

        now = monotonic_ms();
        if (touch.active && !touch.sent && !touch.moved &&
            now >= touch.deadline_ms)
            fire_right_click(display, &touch);

        if (touch.active && !touch.sent && !touch.moved) {
            long long timeout_ms = touch.deadline_ms - monotonic_ms();
            struct timeval tv;
            fd_set fds;
            int rc;

            if (timeout_ms < 0)
                timeout_ms = 0;

            tv.tv_sec = timeout_ms / 1000;
            tv.tv_usec = (timeout_ms % 1000) * 1000;
            FD_ZERO(&fds);
            FD_SET(xfd, &fds);
            rc = select(xfd + 1, &fds, NULL, NULL, &tv);
            if (rc < 0 && errno != EINTR) {
                perror("select");
                return 1;
            }
        }
        else {
            fd_set fds;
            int rc;

            FD_ZERO(&fds);
            FD_SET(xfd, &fds);
            rc = select(xfd + 1, &fds, NULL, NULL, NULL);
            if (rc < 0 && errno != EINTR) {
                perror("select");
                return 1;
            }
        }
    }
}
