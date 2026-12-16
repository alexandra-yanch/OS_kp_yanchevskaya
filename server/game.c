#include "game.h"
#include "statistics.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static Player players[MAX_PLAYERS];
static GameRoom rooms[MAX_ROOMS];
static int player_count;

static const int ship_lengths[SHIP_COUNT] = {4, 3, 3, 2, 2, 2, 1, 1, 1, 1};

static int player_room_index(Player *player, int *player_index) {
  for (int i = 0; i < MAX_ROOMS; i++) {
    if (rooms[i].status == ROOM_FINISHED)
      continue;
    for (int j = 0; j < rooms[i].player_count; j++) {
      if (rooms[i].players[j] == player) {
        if (player_index != NULL)
          *player_index = j;
        return i;
      }
    }
  }
  for (int i = 0; i < MAX_ROOMS; i++) {
    if (rooms[i].status != ROOM_FINISHED)
      continue;
    for (int j = 0; j < rooms[i].player_count; j++) {
      if (rooms[i].players[j] == player) {
        if (player_index != NULL)
          *player_index = j;
        return i;
      }
    }
  }
  return -1;
}

static int player_active_room_index(Player *player) {
  for (int i = 0; i < MAX_ROOMS; i++) {
    if (rooms[i].status == ROOM_FINISHED)
      continue;
    for (int j = 0; j < rooms[i].player_count; j++) {
      if (rooms[i].players[j] == player)
        return i;
    }
  }
  return -1;
}

static int can_place_ship(Board *board, int row, int col, int length,
                          int horizontal) {
  int end_row = row + (horizontal ? 0 : length - 1);
  int end_col = col + (horizontal ? length - 1 : 0);
  if (end_row >= BOARD_SIZE || end_col >= BOARD_SIZE)
    return 0;
  for (int r = row - 1; r <= end_row + 1; r++) {
    for (int c = col - 1; c <= end_col + 1; c++) {
      if (r >= 0 && r < BOARD_SIZE && c >= 0 && c < BOARD_SIZE &&
          board->cells[r][c] != 0)
        return 0;
    }
  }
  return 1;
}

static int place_fleet(Board *board) {
  for (int fleet_attempt = 0; fleet_attempt < 100; fleet_attempt++) {
    memset(board, 0, sizeof(*board));
    int complete = 1;
    for (int ship = 0; ship < SHIP_COUNT; ship++) {
      int length = ship_lengths[ship];
      int placed = 0;
      for (int attempts = 0; attempts < 10000 && !placed; attempts++) {
        int row = rand() % BOARD_SIZE;
        int col = rand() % BOARD_SIZE;
        int horizontal = rand() % 2;
        if (!can_place_ship(board, row, col, length, horizontal))
          continue;
        for (int part = 0; part < length; part++) {
          int r = row + (horizontal ? 0 : part);
          int c = col + (horizontal ? part : 0);
          board->cells[r][c] = ship + 1;
        }
        placed = 1;
      }
      if (!placed) {
        complete = 0;
        break;
      }
    }
    if (complete)
      return 0;
  }
  memset(board, 0, sizeof(*board));
  return -1;
}

void init_game_system(void) {
  memset(players, 0, sizeof(players));
  memset(rooms, 0, sizeof(rooms));
  player_count = 0;
  srand((unsigned int)time(NULL));
}

GameResult register_player(const char *login, pid_t pid, Player **player) {
  if (login == NULL || player == NULL || login[0] == '\0')
    return GAME_INVALID_OPERATION;
  for (int i = 0; i < player_count; i++) {
    if (strcmp(players[i].name, login) == 0) {
      if (players[i].connected && players[i].pid != pid)
        return GAME_INVALID_OPERATION;
      players[i].pid = pid;
      players[i].connected = 1;
      *player = &players[i];
      return GAME_OK;
    }
  }
  if (player_count >= MAX_PLAYERS)
    return GAME_NO_SPACE;
  Player *new_player = &players[player_count++];
  memset(new_player, 0, sizeof(*new_player));
  snprintf(new_player->name, sizeof(new_player->name), "%s", login);
  new_player->pid = pid;
  new_player->connected = 1;
  *player = new_player;
  return GAME_OK;
}

GameResult create_room(const char *room_name, Player *player, GameRoom **room) {
  if (room_name == NULL || room == NULL || player == NULL ||
      room_name[0] == '\0')
    return GAME_INVALID_OPERATION;
  if (!player->connected || player_active_room_index(player) != -1)
    return GAME_INVALID_OPERATION;
  for (int i = 0; i < MAX_ROOMS; i++) {
    if (rooms[i].status != ROOM_FINISHED && rooms[i].name[0] != '\0' &&
        strcmp(rooms[i].name, room_name) == 0)
      return GAME_ROOM_EXIST;
  }
  for (int i = 0; i < MAX_ROOMS; i++) {
    if (rooms[i].status == ROOM_FINISHED || rooms[i].name[0] == '\0') {
      GameRoom *new_room = &rooms[i];
      memset(new_room, 0, sizeof(*new_room));
      snprintf(new_room->name, sizeof(new_room->name), "%s", room_name);
      new_room->players[0] = player;
      new_room->player_count = 1;
      new_room->status = ROOM_WAITING;
      *room = new_room;
      return GAME_OK;
    }
  }
  return GAME_NO_SPACE;
}

GameResult join_room(const char *room_name, Player *player, GameRoom **room) {
  if (room_name == NULL || room == NULL || player == NULL)
    return GAME_INVALID_OPERATION;
  if (!player->connected || player_active_room_index(player) != -1)
    return GAME_INVALID_OPERATION;
  for (int i = 0; i < MAX_ROOMS; i++) {
    GameRoom *found = &rooms[i];
    if (found->status == ROOM_WAITING && strcmp(found->name, room_name) == 0) {
      if (found->players[0] == player)
        return GAME_INVALID_OPERATION;
      found->players[1] = player;
      found->player_count = 2;
      found->current_turn = 0;
      found->status = ROOM_PLAYING;
      if (place_fleet(&found->boards[0]) == -1 ||
          place_fleet(&found->boards[1]) == -1) {
        found->players[1] = NULL;
        found->player_count = 1;
        found->status = ROOM_WAITING;
        memset(found->boards, 0, sizeof(found->boards));
        return GAME_NO_SPACE;
      }
      *room = found;
      return GAME_OK;
    }
  }
  for (int i = 0; i < MAX_ROOMS; i++) {
    if (strcmp(rooms[i].name, room_name) == 0 &&
        rooms[i].status == ROOM_PLAYING)
      return GAME_ROOM_FULL;
  }
  return GAME_ROOM_NOT_FOUND;
}

GameResult get_player_room(Player *player, GameRoom **room, int *player_index) {
  if (player == NULL || room == NULL)
    return GAME_PLAYER_NOT_FOUND;
  int index = -1;
  int room_index = player_room_index(player, &index);
  if (room_index == -1)
    return GAME_ROOM_NOT_FOUND;
  *room = &rooms[room_index];
  if (player_index != NULL)
    *player_index = index;
  return GAME_OK;
}

GameResult make_shot(Player *player, int row, int col, int *hit, int *sunk,
                     int *finished) {
  if (hit == NULL || sunk == NULL || finished == NULL || row < 0 ||
      row >= BOARD_SIZE || col < 0 || col >= BOARD_SIZE)
    return GAME_INVALID_OPERATION;
  GameRoom *room = NULL;
  int player_index = -1;
  if (get_player_room(player, &room, &player_index) != GAME_OK ||
      room->status != ROOM_PLAYING)
    return GAME_ROOM_NOT_FOUND;
  if (room->current_turn != player_index)
    return GAME_INVALID_OPERATION;
  if (room->shots[player_index][row][col] != 0)
    return GAME_INVALID_OPERATION;

  Board *target = &room->boards[1 - player_index];
  int cell = target->cells[row][col];
  *hit = 0;
  *sunk = 0;
  *finished = 0;

  if (cell == 0) {
    room->shots[player_index][row][col] = 1;
    room->current_turn = 1 - player_index;
    return GAME_OK;
  }

  room->shots[player_index][row][col] = 2;
  *hit = 1;
  int ship_alive = 0;
  int fleet_alive = 0;
  for (int r = 0; r < BOARD_SIZE; r++) {
    for (int c = 0; c < BOARD_SIZE; c++) {
      if (target->cells[r][c] == cell && room->shots[player_index][r][c] != 2)
        ship_alive = 1;
      if (target->cells[r][c] > 0 && room->shots[player_index][r][c] != 2)
        fleet_alive = 1;
    }
  }
  *sunk = !ship_alive;
  if (!fleet_alive) {
    *finished = 1;
    room->status = ROOM_FINISHED;
    room->winner = player;
    add_win(player);
    add_loss(room->players[1 - player_index]);
  }
  return GAME_OK;
}

GameResult get_player_boards(Player *player,
                             int own_board[BOARD_SIZE][BOARD_SIZE],
                             int enemy_board[BOARD_SIZE][BOARD_SIZE]) {
  if (player == NULL || own_board == NULL || enemy_board == NULL)
    return GAME_INVALID_OPERATION;
  GameRoom *room = NULL;
  int player_index = -1;
  if (get_player_room(player, &room, &player_index) != GAME_OK ||
      room->status != ROOM_PLAYING)
    return GAME_ROOM_NOT_FOUND;

  int opponent_index = 1 - player_index;
  for (int r = 0; r < BOARD_SIZE; r++) {
    for (int c = 0; c < BOARD_SIZE; c++) {
      int own_ship = room->boards[player_index].cells[r][c];
      int incoming_shot = room->shots[opponent_index][r][c];
      if (incoming_shot == 2)
        own_board[r][c] = 2;
      else if (incoming_shot == 1)
        own_board[r][c] = 3;
      else
        own_board[r][c] = own_ship > 0 ? 1 : 0;

      int outgoing_shot = room->shots[player_index][r][c];
      enemy_board[r][c] = outgoing_shot == 2 ? 2 : outgoing_shot == 1 ? 3 : 0;
    }
  }
  return GAME_OK;
}

GameResult leave_game(Player *player) {
  if (player == NULL)
    return GAME_PLAYER_NOT_FOUND;
  GameRoom *room = NULL;
  int player_index = -1;
  if (get_player_room(player, &room, &player_index) != GAME_OK ||
      room->status == ROOM_FINISHED)
    return GAME_ROOM_NOT_FOUND;

  if (room->status == ROOM_PLAYING) {
    Player *opponent = room->players[1 - player_index];
    room->winner = opponent;
    room->status = ROOM_FINISHED;
    add_win(opponent);
    add_loss(player);
  } else if (room->status == ROOM_WAITING) {
    room->winner = NULL;
    room->status = ROOM_FINISHED;
    add_loss(player);
  }
  return GAME_OK;
}

void disconnect_player(Player *player) {
  if (player == NULL)
    return;
  leave_game(player);
  player->connected = 0;
}
