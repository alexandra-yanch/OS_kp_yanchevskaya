#include "server.h"
#include "../common/ipc.h"
#include "game.h"

#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int server_fd = -1;
static volatile sig_atomic_t server_running = 1;

void request_server_stop(void) { server_running = 0; }

static void send_client_response(const Message *msg, const Response *response) {
  char client_fifo[64];
  snprintf(client_fifo, sizeof(client_fifo), "/tmp/sea_battle_client_%d",
           (int)msg->pid);
  int client_fd = open_fifo(client_fifo, O_WRONLY);
  if (client_fd == -1) {
    return;
  }
  send_response(client_fd, response);
  close(client_fd);
}

static void fill_player_stats(Response *response, const Player *player) {
  if (player != NULL) {
    response->wins = player->wins;
    response->losses = player->losses;
  }
}

static void handle_client(const Message *msg) {
  Response response = {0};
  Player *player = NULL;
  GameRoom *room = NULL;
  GameResult result;
  if (msg->type == CONNECT) {
    result = register_player(msg->login, msg->pid, &player);
    if (result != GAME_OK) {
      response.type = ERROR;
      snprintf(response.text, sizeof(response.text), "connection failed");
    } else {
      response.type = SUCCESS;
      snprintf(response.text, sizeof(response.text), "connected to server");
      printf("player connected: %s (PID: %d)\n", msg->login, (int)msg->pid);
    }
    fill_player_stats(&response, player);
    send_client_response(msg, &response);
    return;
  }
  result = register_player(msg->login, msg->pid, &player);
  if (result != GAME_OK) {
    response.type = ERROR;
    snprintf(response.text, sizeof(response.text), "request failed");
    send_client_response(msg, &response);
    return;
  }
  switch (msg->type) {
  case CREATE_GAME:
    result = create_room(msg->room_name, player, &room);
    if (result == GAME_OK) {
      response.type = WAITING;
      snprintf(response.text, sizeof(response.text),
               "game created, waiting for opponent");
    } else if (result == GAME_ROOM_EXIST) {
      response.type = ERROR;
      snprintf(response.text, sizeof(response.text), "room already exists");
    } else {
      response.type = ERROR;
      snprintf(response.text, sizeof(response.text), "room creation failed");
    }
    break;
  case JOIN_GAME: {
    result = join_room(msg->room_name, player, &room);
    if (result == GAME_OK) {
      Response creator_response = {0};
      creator_response.type = GAME_STARTED;
      snprintf(creator_response.text, sizeof(creator_response.text),
               "opponent connected, game started");
      fill_player_stats(&creator_response, room->players[0]);
      Message creator_message = {0};
      creator_message.pid = room->players[0]->pid;
      snprintf(creator_message.login, sizeof(creator_message.login), "%s",
               room->players[0]->name);
      send_client_response(&creator_message, &creator_response);
      response.type = GAME_STARTED;
      snprintf(response.text, sizeof(response.text), "game started");
    } else if (result == GAME_ROOM_FULL) {
      response.type = ERROR;
      snprintf(response.text, sizeof(response.text), "room is full");
    } else if (result == GAME_ROOM_NOT_FOUND) {
      response.type = ERROR;
      snprintf(response.text, sizeof(response.text), "room not found");
    } else {
      response.type = ERROR;
      snprintf(response.text, sizeof(response.text), "cannot join room");
    }
    break;
  }
  case GET_STATISTICS:
    response.type = SUCCESS;
    snprintf(response.text, sizeof(response.text), "statistics");
    break;
  case GET_TURN:
    result = get_player_room(player, &room, NULL);
    if (result != GAME_OK) {
      response.type = ERROR;
      snprintf(response.text, sizeof(response.text), "you are not in a game");
    } else if (room->status == ROOM_FINISHED) {
      response.type = GAME_FINISHED;
      snprintf(response.text, sizeof(response.text), "%s",
               room->winner == player ? "you won" : "you lost");
    } else if (room->status != ROOM_PLAYING) {
      response.type = WAITING;
      snprintf(response.text, sizeof(response.text), "waiting for opponent");
    } else {
      int player_index = room->players[0] == player ? 0 : 1;
      if (room->current_turn == player_index) {
        response.type = TURN;
        snprintf(response.text, sizeof(response.text), "your turn");
      } else {
        response.type = WAITING;
        snprintf(response.text, sizeof(response.text),
                 "waiting for opponent turn");
      }
    }
    break;
  case SHOOT: {
    int hit = 0;
    int sunk = 0;
    int finished = 0;
    result = make_shot(player, msg->row, msg->col, &hit, &sunk, &finished);
    if (result != GAME_OK) {
      response.type = ERROR;
      snprintf(response.text, sizeof(response.text),
               "invalid shot or not your turn");
    } else if (finished) {
      response.type = GAME_FINISHED;
      snprintf(response.text, sizeof(response.text), "you won");
    } else if (hit && sunk) {
      response.type = HIT;
      snprintf(response.text, sizeof(response.text), "hit, ship sunk");
    } else if (hit) {
      response.type = HIT;
      snprintf(response.text, sizeof(response.text), "hit");
    } else {
      response.type = MISS;
      snprintf(response.text, sizeof(response.text), "miss");
    }
    break;
  }
  case DISCONNECT:
    disconnect_player(player);
    response.type = SUCCESS;
    snprintf(response.text, sizeof(response.text), "disconnected");
    break;
  default:
    response.type = ERROR;
    snprintf(response.text, sizeof(response.text), "unknown request");
    break;
  }
  fill_player_stats(&response, player);
  send_client_response(msg, &response);
}

int start_server(void) {
  if (create_fifo(SERVER_FIFO) == -1) {
    perror("create_fifo");
    return -1;
  }
  server_fd = open_fifo(SERVER_FIFO, O_RDWR);
  if (server_fd == -1) {
    perror("open_fifo");
    remove_fifo(SERVER_FIFO);
    return -1;
  }
  init_game_system();
  server_running = 1;
  printf("server started\n");
  return 0;
}

void stop_server(void) {
  server_running = 0;
  if (server_fd != -1) {
    close(server_fd);
    server_fd = -1;
  }
  remove_fifo(SERVER_FIFO);
  printf("server stopped\n");
}

void run_server(void) {
  Message msg;
  while (server_running) {
    if (receive_message(server_fd, &msg) == -1) {
      if (!server_running) {
        break;
      }
      continue;
    }
    handle_client(&msg);
  }
}
