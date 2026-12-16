#ifndef CLIENT_H
#define CLIENT_H

int connect_to_server(const char *login);
int create_game(const char *room_name);
int join_game(const char *room_name);
int get_statistics(void);
void disconnect_from_server(void);
void request_client_stop(int signal_number);
int client_stop_requested(void);

#endif
