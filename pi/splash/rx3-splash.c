/* Shows a picture on a black full screen until it is told to stop.
 *
 *   rx3-splash picture.ppm [seconds [next.ppm]]
 *   rx3-splash --check     only say if there is a screen: ends with 2 if not
 *
 * The DJ program needs several seconds to load its libraries from an SD card
 * before it can draw anything. This needs nothing but Xlib, so it is on the
 * screen at once. The DJ program ends it (SIGTERM) when its own loading screen
 * is up; it ends by itself after 60 seconds, or
 * the number given. If next.ppm turns up in the meantime, it shows that instead:
 * the logo on a USB drive, which is not there yet right after power-on. If it is
 * there from the start, that is the only picture.
 */
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static unsigned char *read_ppm(const char *path, int *w, int *h) {
    FILE *f = fopen(path, "rb");
    int max;
    if (!f) return NULL;
    if (fscanf(f, "P6 %d %d %d", w, h, &max) != 3 || max != 255 || fgetc(f) == EOF ||
            *w < 1 || *h < 1 || *w > 4096 || *h > 4096) {
        fclose(f);
        return NULL;
    }
    size_t size = (size_t)*w * *h * 3;
    unsigned char *data = malloc(size);
    if (data && fread(data, 1, size, f) != size) {
        free(data);
        data = NULL;
    }
    fclose(f);
    return data;
}

static XImage *make_image(Display *d, const char *path) {
    int w, h, s = DefaultScreen(d);
    unsigned char *rgb = read_ppm(path, &w, &h);
    if (!rgb) return NULL;
    XImage *image = XCreateImage(d, DefaultVisual(d, s), 24, ZPixmap, 0, NULL, w, h, 32, 0);
    if (image && (image->data = malloc((size_t)image->bytes_per_line * h))) {
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++) {
                const unsigned char *p = rgb + ((size_t)y * w + x) * 3;
                XPutPixel(image, x, y, (unsigned long)p[0] << 16 | p[1] << 8 | p[2]);
            }
    } else {
        image = NULL;
    }
    free(rgb);
    return image;
}

int main(int argc, char **argv) {
    if (argc == 2 && strcmp(argv[1], "--check") == 0) {
        alarm(20);
        for (int i = 0; i < 4; i++) {
            if (XOpenDisplay(NULL)) {
                /* Xwayland can end or start over when its last program leaves.
                 * Stay connected in the background until the logo is there. */
                if (fork() == 0) {
                    close(0), close(1), close(2);
                    sleep(5);
                }
                return 0;
            }
            usleep(400000);
        }
        return 2;
    }
    Display *d = argc >= 2 ? XOpenDisplay(NULL) : NULL;
    if (!d) return 1;
    int seconds = argc >= 3 ? atoi(argv[2]) : 60;
    alarm(seconds > 0 ? (unsigned)seconds : 60);

    int s = DefaultScreen(d), sw = DisplayWidth(d, s), sh = DisplayHeight(d, s);
    if (DefaultDepth(d, s) != 24) return 1;
    XImage *image = make_image(d, argv[1]);
    if (!image) return 1;
    const char *next = argc >= 4 ? argv[3] : NULL;
    if (next && access(next, R_OK) == 0) {
        XImage *logo = make_image(d, next);
        if (logo) {
            XDestroyImage(image);
            image = logo;
        }
        next = NULL;
    }

    /* Not managed by the window system: no frame, no focus, always on top. */
    XSetWindowAttributes a = {.override_redirect = True, .background_pixel = BlackPixel(d, s)};
    Window win = XCreateWindow(d, RootWindow(d, s), 0, 0, sw, sh, 0, CopyFromParent,
            InputOutput, CopyFromParent, CWOverrideRedirect | CWBackPixel, &a);
    XStoreName(d, win, "Project Standalone");
    XSelectInput(d, win, ExposureMask);
    XMapRaised(d, win);
    for (;;) {
        int draw = 0;
        while (XPending(d)) {
            XEvent e;
            XNextEvent(d, &e);
            if (e.type == Expose && e.xexpose.count == 0) draw = 1;
        }
        if (next && access(next, R_OK) == 0) {
            XImage *logo = make_image(d, next);
            if (logo) {
                XDestroyImage(image);
                image = logo;
                XClearWindow(d, win);
                draw = 1;
            }
            next = NULL;
        }
        if (draw) {
            XPutImage(d, win, DefaultGC(d, s), image, 0, 0, (sw - image->width) / 2,
                    (sh - image->height) / 2, image->width, image->height);
            XFlush(d);
        }
        struct pollfd wait = {.fd = ConnectionNumber(d), .events = POLLIN};
        if (poll(&wait, 1, next ? 250 : -1) > 0 && (wait.revents & (POLLHUP | POLLERR))) return 0;
    }
}
