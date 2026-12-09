CC = gcc
CFLAGS = -Wall -Wextra -Wpedantic -std=c11 -Icommon

COMMON = common/ipc.c
SERVER = server/main.c server/server.c server/game.c server/statistics.c
CLIENT = client/main.c client/client.c

all: server_app client_app

server_app: $(SERVER) $(COMMON)
	$(CC) $(CFLAGS) $(SERVER) $(COMMON) -o server_app

client_app: $(CLIENT) $(COMMON)
	$(CC) $(CFLAGS) $(CLIENT) $(COMMON) -o client_app

clean:
	rm -f server_app client_app

.PHONY: all clean
