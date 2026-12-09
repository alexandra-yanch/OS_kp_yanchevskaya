#include "ipc.h"

#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

static int write_full(int fd, const void *buffer, size_t size) {
  const char *data = buffer;
  size_t written = 0;

  while (written < size) {
    ssize_t result = write(fd, data + written, size - written);
    if (result < 0) {
      if (errno == EINTR) {
        continue;
      }
      return -1;
    }
    if (result == 0) {
      return -1;
    }
    written += (size_t)result;
  }

  return 0;
}

static int read_full(int fd, void *buffer, size_t size) {
  char *data = buffer;
  size_t received = 0;

  while (received < size) {
    ssize_t result = read(fd, data + received, size - received);
    if (result < 0) {
      return -1;
    }
    if (result == 0) {
      return -1;
    }
    received += (size_t)result;
  }

  return 0;
}

int create_fifo(const char *path) {
  if (mkfifo(path, 0666) == -1) {
    return -1;
  }
  return 0;
}

int remove_fifo(const char *path) {
  if (unlink(path) == -1 && errno != ENOENT) {
    return -1;
  }
  return 0;
}

int open_fifo(const char *path, int flags) {
  int fd;
  do {
    fd = open(path, flags);
  } while (fd == -1 && errno == EINTR);
  return fd;
}

int send_message(int fd, const Message *message) {
  /* Message is smaller than the POSIX minimum PIPE_BUF. */
  ssize_t result;
  do {
    result = write(fd, message, sizeof(*message));
  } while (result == -1 && errno == EINTR);

  return result == (ssize_t)sizeof(*message) ? 0 : -1;
}

int receive_message(int fd, Message *message) {
  return read_full(fd, message, sizeof(*message));
}

int send_response(int fd, const Response *response) {
  return write_full(fd, response, sizeof(*response));
}

int receive_response(int fd, Response *response) {
  return read_full(fd, response, sizeof(*response));
}
