#ifndef SERVER_H
#define SERVER_H

#define SERVER_FIFO "/tmp/sea_battle_server"

int start_server(void);
void stop_server(void);
void run_server(void);
void request_server_stop(void);

#endif
