#ifndef GAME_H
#define GAME_H

#include "../common/protocol.h"

#define MAX_PLAYERS 100
#define MAX_ROOMS 50
#define SHIP_COUNT 10

#define ROOM_WAITING 0
#define ROOM_PLAYING 1
#define ROOM_FINISHED 2

typedef struct {
  int cells[BOARD_SIZE][BOARD_SIZE];
} Board;

typedef struct {
  char name[LOGIN_SIZE];
  pid_t pid;
  int wins;
  int losses;
  int connected;
} Player;

typedef struct {
  char name[ROOM_NAME_SIZE];
  Player *players[2];
  Board boards[2];
  int shots[2][BOARD_SIZE][BOARD_SIZE];
  int player_count;
  int current_turn;
  int status;
  Player *winner;
} GameRoom;

typedef enum {
  GAME_OK,
  GAME_PLAYER_NOT_FOUND,
  GAME_ROOM_EXIST,
  GAME_ROOM_NOT_FOUND,
  GAME_ROOM_FULL,
  GAME_NO_SPACE,
  GAME_INVALID_OPERATION
} GameResult;

void init_game_system(void);
GameResult register_player(const char *login, pid_t pid, Player **player);
GameResult create_room(const char *room_name, Player *player, GameRoom **room);
GameResult join_room(const char *room_name, Player *player, GameRoom **room);
GameResult get_player_room(Player *player, GameRoom **room, int *player_index);
GameResult make_shot(Player *player, int row, int col, int *hit, int *sunk,
                     int *finished);
GameResult get_player_boards(Player *player,
                             int own_board[BOARD_SIZE][BOARD_SIZE],
                             int enemy_board[BOARD_SIZE][BOARD_SIZE]);
GameResult leave_game(Player *player);
void disconnect_player(Player *player);

#endif
