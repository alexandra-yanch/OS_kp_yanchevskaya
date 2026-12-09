#define _POSIX_C_SOURCE 200809L
#include "server.h"

#include <signal.h>
#include <stdio.h>

static void handle_signal(int signal_number) {
  (void)signal_number;
  request_server_stop();
}

int main(void) {
  if (start_server() == -1) {
    return 1;
  }
  struct sigaction action;
  action.sa_handler = handle_signal;
  sigemptyset(&action.sa_mask);
  action.sa_flags = 0;
  sigaction(SIGINT, &action, NULL);
  run_server();
  stop_server();
  return 0;
}
