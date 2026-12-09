#ifndef IPC_H
#define IPC_H

#include "protocol.h"

int create_fifo(const char *path);
int remove_fifo(const char *path);
int open_fifo(const char *path, int flags);
int send_message(int fd, const Message *message);
int receive_message(int fd, Message *message);
int send_response(int fd, const Response *response);
int receive_response(int fd, Response *response);

#endif
