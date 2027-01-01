/* Development builds only. PS2Link serves three fixed files on the PC.
 * PAD.BIN is an append-only stream of little-endian 16-byte requests. */
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "ge/input.h"
#include "devlink.h"

enum { STATUS, PRESS, CAPTURE, DETACH };
static int commands = -1, live = -1, used, dropped;
static unsigned mask, remaining;
static char lines[4096] __attribute__((aligned(64)));

void devlink_log(const char *line, int length)
{
    if (live < 0 || length <= 0) return;
    if (length > (int)sizeof lines - used) { dropped++; return; }
    memcpy(lines + used, line, length);
    used += length;
}

static void flush_lines(void)
{
    if (live < 0) return;
    for (int off = 0; off < used;) {
        int n = write(live, lines + off, used - off);
        if (n <= 0) { close(live); live = -1; break; }
        off += n;
    }
    used = 0;
}

void devlink_finish(void)
{
    if (commands >= 0) close(commands);
    static const char end[] = "devlink closed\n";
    flush_lines();
    devlink_log(end, sizeof end - 1);
    flush_lines();
    if (live >= 0) close(live);
    live = commands = -1;
    remaining = mask = 0;
}

void devlink_start(void)
{
    commands = open("host:PAD.BIN", O_RDONLY);
    if (commands < 0) return;
    live = open("host:LIVE.LOG", O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (live < 0) devlink_finish();
}

unsigned devlink_poll(unsigned frame, const char *room, unsigned physical)
{
    static unsigned packet[4] __attribute__((aligned(64)));
    static int received;
    if (commands < 0) return physical;
    /* One host round trip every three game steps, never one per log line. */
    if (frame % 3 == 0) {
        flush_lines();
        int n = read(commands, (char *)packet + received, sizeof packet - received);
        if (n < 0 || live < 0) { devlink_finish(); return physical; }
        received += n;
        if (received == sizeof packet) {
            unsigned id = packet[0], op = packet[1], keys = packet[2], frames = packet[3];
            received = 0;
            int ok = 1;
            if (op == PRESS) {
                unsigned quit = GE_BTN_START | GE_BTN_SELECT;
                unsigned vertical = GE_BTN_UP | GE_BTN_DOWN, horizontal = GE_BTN_LEFT | GE_BTN_RIGHT;
                if (keys > 0xfff || (keys & quit) == quit || frames > 300 ||
                    (keys & vertical) == vertical || (keys & horizontal) == horizontal)
                    ok = 0;
                else { mask = keys; remaining = frames; }
            } else if (op == CAPTURE) {
                int fd = open("host:FRAME.RGBA", O_WRONLY | O_CREAT | O_TRUNC, 0644);
                ok = fd >= 0 && devlink_capture(fd) == 0;
                if (fd >= 0 && close(fd) < 0) ok = 0;
            } else if (op != STATUS && op != DETACH) ok = 0;
            if (op == DETACH) remaining = mask = 0;
            char reply[192];
            snprintf(reply, sizeof reply, "devlink id=%08x %s frame=%u room=%.48s pad=%03x physical=%03x remaining=%u dropped=%d\n",
                     id, ok ? "ok" : "error", frame, room, remaining ? mask : 0, physical, remaining, dropped);
            devlink_log(reply, strlen(reply));
            flush_lines();
            if (op == DETACH) devlink_finish();
        }
    }
    if (!remaining) return physical;
    remaining--;
    return physical | mask;
}
