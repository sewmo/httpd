#include <stdbool.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include "../include/server.h"
#include "../include/args.h"

int main(int argc, char **argv) {
  struct http_server server;
  struct server_config config;

  default_config(&config);

  parse_args(argc, argv, &config);

  init_server(&server, &config);
  accept_clients(&server, &config); 
  close_server(&server);
  
  return 0;
}
