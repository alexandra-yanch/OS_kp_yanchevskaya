#include "client.h"
#include "../common/ipc.h"

#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/types.h>
#include <unistd.h>

#define SERVER_FIFO "/tmp/sea_battle_server"

static int server_fd = -1;
static int client_fd = -1;
static char client_fifo[64] = {0};
static char current_login[LOGIN_SIZE] = {0};

static int send_request(Message *message, Response *response) {
  message->pid = getpid();
  snprintf(message->login, sizeof(message->login), "%s", current_login);

  if (send_message(server_fd, message) == -1) {
    perror("send_message");
    return -1;
  }
  if (receive_response(client_fd, response) == -1) {
    perror("receive_response");
    return -1;
  }
  return 0;
}

static int play_game(void) {
  while (1) {
    Message message = {0};
    Response response;
    message.type = GET_TURN;

    if (send_request(&message, &response) == -1) {
      return -1;
    }

    if (response.type == GAME_FINISHED) {
      printf("%s\n", response.text);
      return 0;
    }

    if (response.type == WAITING) {
      sleep(1);
      continue;
    }

    if (response.type != TURN) {
      printf("%s\n", response.text);
      return -1;
    }

    int row;
    int col;
    printf("your turn\n");
    printf("enter row and column (1-10): ");
    if (scanf("%d %d", &row, &col) != 2) {
      int ch;
      while ((ch = getchar()) != '\n' && ch != EOF) {
      }
      printf("invalid coordinates\n");
      continue;
    }

    if (row < 1 || row > BOARD_SIZE || col < 1 || col > BOARD_SIZE) {
      printf("invalid coordinates\n");
      continue;
    }

    memset(&message, 0, sizeof(message));
    message.type = SHOOT;
    message.row = row - 1;
    message.col = col - 1;

    if (send_request(&message, &response) == -1) {
      return -1;
    }
    printf("%s\n", response.text);
    if (response.type == GAME_FINISHED) {
      return 0;
    }
    if (response.type == ERROR) {
      continue;
    }
  }
}

int connect_to_server(const char *login) {
  pid_t pid = getpid();
  snprintf(current_login, sizeof(current_login), "%s", login);
  snprintf(client_fifo, sizeof(client_fifo),
           "/tmp/sea_battle_client_%d", (int)pid);

  if (create_fifo(client_fifo) == -1) {
    perror("create_fifo");
    return -1;
  }

  server_fd = open_fifo(SERVER_FIFO, O_WRONLY);
  if (server_fd == -1) {
    perror("open server fifo");
    disconnect_from_server();
    return -1;
  }

  Message message = {0};
  Response response;
  message.type = CONNECT;
  message.pid = pid;
  snprintf(message.login, sizeof(message.login), "%s", login);

  if (send_message(server_fd, &message) == -1) {
    perror("send_message");
    disconnect_from_server();
    return -1;
  }

  client_fd = open_fifo(client_fifo, O_RDWR);
  if (client_fd == -1) {
    perror("open client fifo");
    disconnect_from_server();
    return -1;
  }

  if (receive_response(client_fd, &response) == -1) {
    perror("receive_response");
    disconnect_from_server();
    return -1;
  }

  printf("%s\n", response.text);
  if (response.type != SUCCESS) {
    disconnect_from_server();
    return -1;
  }

  return 0;
}

int create_game(const char *room_name) {
  Message message = {0};
  Response response;
  message.type = CREATE_GAME;
  snprintf(message.room_name, sizeof(message.room_name), "%s", room_name);

  if (send_request(&message, &response) == -1) {
    return -1;
  }
  printf("%s\n", response.text);
  if (response.type != WAITING) {
    return -1;
  }

  /* The server sends GAME_STARTED to the room creator when a rival joins. */
  if (receive_response(client_fd, &response) == -1) {
    perror("receive_response");
    return -1;
  }
  printf("%s\n", response.text);
  if (response.type != GAME_STARTED) {
    return -1;
  }

  return play_game();
}

int join_game(const char *room_name) {
  Message message = {0};
  Response response;
  message.type = JOIN_GAME;
  snprintf(message.room_name, sizeof(message.room_name), "%s", room_name);

  if (send_request(&message, &response) == -1) {
    return -1;
  }
  printf("%s\n", response.text);
  if (response.type != GAME_STARTED) {
    return -1;
  }

  return play_game();
}

int get_statistics(void) {
  Message message = {0};
  Response response;
  message.type = GET_STATISTICS;

  if (send_request(&message, &response) == -1 || response.type != SUCCESS) {
    return -1;
  }

  printf("wins: %d\n", response.wins);
  printf("losses: %d\n", response.losses);
  return 0;
}

void disconnect_from_server(void) {
  if (server_fd != -1 && client_fd != -1) {
    Message message = {0};
    Response response;
    message.type = DISCONNECT;
    message.pid = getpid();
    snprintf(message.login, sizeof(message.login), "%s", current_login);
    if (send_message(server_fd, &message) == 0) {
      receive_response(client_fd, &response);
    }
  }

  if (server_fd != -1) {
    close(server_fd);
    server_fd = -1;
  }
  if (client_fd != -1) {
    close(client_fd);
    client_fd = -1;
  }
  if (client_fifo[0] != '\0') {
    remove_fifo(client_fifo);
    client_fifo[0] = '\0';
  }
}
