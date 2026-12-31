#ifndef ENGLOG_H
#define ENGLOG_H

#define ENGLOG_RPC 0x0E460002
#define ENGLOG_CAPACITY 8192
#define ENGLOG_APPEND 1

/* One request in flight. SIF can round the transfer up to a quadword. */
typedef struct {
    int length;
    char filename[60];
    char data[ENGLOG_CAPACITY];
} englog_packet;

void englog_start(void);
void englog_poll(unsigned now);
int englog_finish(void); /* negative if an IOP write is still outstanding */

#endif
