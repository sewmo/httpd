#ifndef SERVER_H
#define SERVER_H

#include <stdint.h>
#include <stdbool.h>
#include <netinet/in.h>

struct http_server {
  int socket;
  int port;
  struct sockaddr_in addr;
};

struct server_config {
  char directory[64];
  int port;
  int queues;
  bool verbose;
};

/* INFO: Creates a listening socket for the http_server struct at port 80. */
void init_server(struct http_server *server, struct server_config *config);

/* INFO: Blocks thread execution until a client connects. */
void accept_clients(struct http_server *server, struct server_config *config);

/* INFO: Closes the server, freeing its resources. */
void close_server(struct http_server *server);

#endif
