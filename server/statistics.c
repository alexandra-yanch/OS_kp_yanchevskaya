#include "statistics.h"

#include <stddef.h>

void add_win(Player *player) {
  if (player != NULL) {
    player->wins++;
  }
}

void add_loss(Player *player) {
  if (player != NULL) {
    player->losses++;
  }
}
