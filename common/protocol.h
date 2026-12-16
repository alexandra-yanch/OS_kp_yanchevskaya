#ifndef PROTOCOL_H
#define PROTOCOL_H

#include <sys/types.h>

#define LOGIN_SIZE 32
#define ROOM_NAME_SIZE 32
#define BOARD_SIZE 10

typedef enum {
  CONNECT,
  CREATE_GAME,
  JOIN_GAME,
  GET_STATISTICS,
  GET_TURN,
  GET_BOARD,
  SHOOT,
  LEAVE_GAME,
  DISCONNECT
} MessageType;

typedef struct {
  MessageType type;
  pid_t pid;
  char login[LOGIN_SIZE];
  char room_name[ROOM_NAME_SIZE];
  int row;
  int col;
} Message;

typedef enum {
  SUCCESS,
  ERROR,
  WAITING,
  GAME_STARTED,
  TURN,
  HIT,
  MISS,
  GAME_FINISHED
} ResponseType;

typedef struct {
  ResponseType type;
  char text[128];
  int wins;
  int losses;
  int own_board[BOARD_SIZE][BOARD_SIZE];
  int enemy_board[BOARD_SIZE][BOARD_SIZE];
} Response;

#endif
