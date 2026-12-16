#define _POSIX_C_SOURCE 200809L
#include "client.h"
#include "../common/ipc.h"

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <sys/types.h>
#include <unistd.h>

#define SERVER_FIFO "/tmp/sea_battle_server"

static int server_fd = -1;
static int client_fd = -1;
static char client_fifo[64] = {0};
static char current_login[LOGIN_SIZE] = {0};
static volatile sig_atomic_t stop_requested;

void request_client_stop(int signal_number) {
  (void)signal_number;
  stop_requested = 1;
}

int client_stop_requested(void) { return stop_requested != 0; }

static int read_line(char *buffer, size_t size, int timeout_seconds) {
  fd_set read_set;
  struct timeval timeout;
  FD_ZERO(&read_set);
  FD_SET(STDIN_FILENO, &read_set);
  struct timeval *timeout_ptr = NULL;
  if (timeout_seconds >= 0) {
    timeout.tv_sec = timeout_seconds;
    timeout.tv_usec = 0;
    timeout_ptr = &timeout;
  }
  int result = select(STDIN_FILENO + 1, &read_set, NULL, NULL, timeout_ptr);
  if (result == 0)
    return 0;
  if (result < 0) {
    if (errno == EINTR && stop_requested)
      return -1;
    return -1;
  }
  if (fgets(buffer, (int)size, stdin) == NULL)
    return -1;
  return 1;
}

static int send_request(Message *message, Response *response) {
  message->pid = getpid();
  snprintf(message->login, sizeof(message->login), "%s", current_login);
  if (send_message(server_fd, message) == -1) {
    perror("send_message");
    return -1;
  }
  if (receive_response(client_fd, response) == -1) {
    if (!stop_requested)
      perror("receive_response");
    return -1;
  }
  return 0;
}

static void print_board(const char *title, int board[BOARD_SIZE][BOARD_SIZE],
                        int enemy) {
  printf("\n%s\n", title);
  printf("   ");
  for (int c = 1; c <= BOARD_SIZE; c++)
    printf("%2d ", c);
  printf("\n");
  for (int r = 0; r < BOARD_SIZE; r++) {
    printf("%2d ", r + 1);
    for (int c = 0; c < BOARD_SIZE; c++) {
      char symbol = '~';
      if (board[r][c] == 2)
        symbol = 'X';
      else if (board[r][c] == 3)
        symbol = '.';
      else if (!enemy && board[r][c] == 1)
        symbol = '#';
      printf(" %c ", symbol);
    }
    printf("\n");
  }
}

static int show_boards(void) {
  Message message = {0};
  Response response = {0};
  message.type = GET_BOARD;
  if (send_request(&message, &response) == -1 || response.type != SUCCESS) {
    if (response.type == ERROR)
      printf("%s\n", response.text);
    return -1;
  }
  print_board("YOUR FIELD (# - ship, X - hit, . - miss)", response.own_board,
              0);
  print_board("OPPONENT FIELD (X - hit, . - miss)", response.enemy_board, 1);
  return 0;
}

static int leave_current_game(void) {
  Message message = {0};
  Response response;
  message.type = LEAVE_GAME;
  if (send_request(&message, &response) == -1)
    return -1;
  printf("%s\n", response.text);
  return response.type == SUCCESS ? 0 : -1;
}

static int play_game(void) {
  char line[64];
  int was_your_turn = 0;

  while (!stop_requested) {
    Message message = {0};
    Response response;
    message.type = GET_TURN;
    if (send_request(&message, &response) == -1)
      return -1;

    if (response.type == GAME_FINISHED) {
      printf("%s\n", response.text);
      return 0;
    }
    if (response.type == ERROR) {
      printf("%s\n", response.text);
      return -1;
    }

    if (response.type == WAITING) {
      was_your_turn = 0;
      printf("\rwaiting for opponent... (enter q to leave) ");
      fflush(stdout);
      int input_result = read_line(line, sizeof(line), 1);
      if (input_result < 0) {
        if (stop_requested)
          return -1;
        continue;
      }
      if (input_result == 1 && (line[0] == 'q' || line[0] == 'Q')) {
        printf("\n");
        leave_current_game();
        return 0;
      }
      continue;
    }

    if (response.type != TURN) {
      printf("%s\n", response.text);
      return -1;
    }

    if (!was_your_turn) {
      printf("\n");
      show_boards();
    }
    was_your_turn = 1;
    printf("\nyour turn\n");
    printf("enter row and column (1-10), or q to leave the game: ");
    fflush(stdout);
    int input_result = read_line(line, sizeof(line), -1);
    if (input_result < 0) {
      if (stop_requested)
        return -1;
      continue;
    }
    if (line[0] == 'q' || line[0] == 'Q') {
      leave_current_game();
      return 0;
    }

    int row;
    int col;
    if (sscanf(line, "%d %d", &row, &col) != 2 || row < 1 || row > BOARD_SIZE ||
        col < 1 || col > BOARD_SIZE) {
      printf("invalid coordinates\n");
      continue;
    }

    memset(&message, 0, sizeof(message));
    message.type = SHOOT;
    message.row = row - 1;
    message.col = col - 1;
    if (send_request(&message, &response) == -1)
      return -1;
    printf("%s\n", response.text);
    was_your_turn = 0;
    if (response.type == GAME_FINISHED)
      return 0;
    if (response.type == ERROR)
      continue;
  }
  return -1;
}

int connect_to_server(const char *login) {
  pid_t pid = getpid();
  stop_requested = 0;
  snprintf(current_login, sizeof(current_login), "%s", login);
  snprintf(client_fifo, sizeof(client_fifo), "/tmp/sea_battle_client_%d",
           (int)pid);

  remove_fifo(client_fifo);
  if (create_fifo(client_fifo) == -1) {
    perror("create_fifo");
    return -1;
  }

  server_fd = open_fifo(SERVER_FIFO, O_WRONLY);
  if (server_fd == -1) {
    perror("open server fifo");
    remove_fifo(client_fifo);
    client_fifo[0] = '\0';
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
  if (send_request(&message, &response) == -1)
    return -1;
  printf("%s\n", response.text);
  if (response.type != WAITING)
    return -1;

  if (receive_response(client_fd, &response) == -1) {
    if (!stop_requested)
      perror("receive_response");
    return -1;
  }
  printf("%s\n", response.text);
  if (response.type != GAME_STARTED)
    return -1;
  return play_game();
}

int join_game(const char *room_name) {
  Message message = {0};
  Response response;
  message.type = JOIN_GAME;
  snprintf(message.room_name, sizeof(message.room_name), "%s", room_name);
  if (send_request(&message, &response) == -1)
    return -1;
  printf("%s\n", response.text);
  if (response.type != GAME_STARTED)
    return -1;
  return play_game();
}

int get_statistics(void) {
  Message message = {0};
  Response response;
  message.type = GET_STATISTICS;
  if (send_request(&message, &response) == -1 || response.type != SUCCESS)
    return -1;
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
    if (send_message(server_fd, &message) == 0)
      receive_response(client_fd, &response);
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
