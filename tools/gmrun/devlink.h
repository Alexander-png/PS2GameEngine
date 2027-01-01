#ifndef GMRUN_DEVLINK_H
#define GMRUN_DEVLINK_H

void devlink_start(void);
void devlink_log(const char *line, int length);
unsigned devlink_poll(unsigned frame, const char *room, unsigned physical);
void devlink_finish(void);
int devlink_capture(int fd);

#endif
