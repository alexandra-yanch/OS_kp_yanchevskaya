#define _POSIX_C_SOURCE 200809L
#include "../common/protocol.h"
#include "client.h"

#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(void) {
  char login[LOGIN_SIZE];
  char room_name[ROOM_NAME_SIZE];
  char line[64];
  int choice;

  struct sigaction action;
  memset(&action, 0, sizeof(action));
  action.sa_handler = request_client_stop;
  sigemptyset(&action.sa_mask);
  action.sa_flags = 0;
  sigaction(SIGINT, &action, NULL);

  printf("enter login: ");
  if (fgets(login, sizeof(login), stdin) == NULL)
    return 1;
  login[strcspn(login, "\n")] = '\0';
  if (login[0] == '\0') {
    fprintf(stderr, "invalid login\n");
    return 1;
  }

  if (connect_to_server(login) == -1) {
    fprintf(stderr, "connection failed\n");
    return 1;
  }

  while (!client_stop_requested()) {
    printf("\n1. create game\n");
    printf("2. join game\n");
    printf("3. statistics\n");
    printf("0. disconnect\n");
    printf("choice: ");
    fflush(stdout);

    if (fgets(line, sizeof(line), stdin) == NULL) {
      if (client_stop_requested())
        break;
      printf("invalid choice\n");
      clearerr(stdin);
      continue;
    }
    if (sscanf(line, "%d", &choice) != 1) {
      printf("invalid choice\n");
      continue;
    }

    switch (choice) {
    case 1:
      printf("enter room name: ");
      if (fgets(room_name, sizeof(room_name), stdin) != NULL) {
        room_name[strcspn(room_name, "\n")] = '\0';
        create_game(room_name);
      }
      break;
    case 2:
      printf("enter room name: ");
      if (fgets(room_name, sizeof(room_name), stdin) != NULL) {
        room_name[strcspn(room_name, "\n")] = '\0';
        join_game(room_name);
      }
      break;
    case 3:
      get_statistics();
      break;
    case 0:
      disconnect_from_server();
      printf("disconnected\n");
      return 0;
    default:
      printf("invalid choice\n");
      break;
    }
  }

  disconnect_from_server();
  printf("disconnected\n");
  return 0;
}
