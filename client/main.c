#include "client.h"
#include "../common/protocol.h"

#include <stdio.h>

int main(void) {
  char login[LOGIN_SIZE];
  char room_name[ROOM_NAME_SIZE];
  int choice;

  printf("enter login: ");
  if (scanf("%31s", login) != 1) {
    fprintf(stderr, "invalid login\n");
    return 1;
  }

  if (connect_to_server(login) == -1) {
    fprintf(stderr, "connection failed\n");
    return 1;
  }

  while (1) {
    printf("\n1. create game\n");
    printf("2. join game\n");
    printf("3. statistics\n");
    printf("0. disconnect\n");
    printf("choice: ");

    if (scanf("%d", &choice) != 1) {
      int ch;
      while ((ch = getchar()) != '\n' && ch != EOF) {
      }
      printf("invalid choice\n");
      continue;
    }

    switch (choice) {
      case 1:
        printf("enter room name: ");
        if (scanf("%31s", room_name) == 1) {
          create_game(room_name);
        }
        break;

      case 2:
        printf("enter room name: ");
        if (scanf("%31s", room_name) == 1) {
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
}
