#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <getopt.h>
#include "../include/server.h"
#include "../include/args.h"

void print_usage() {
  printf("Usage:\n");
  printf("  ./httpd [OPTION]...\n");
  printf("Summary:\n");
  printf("  Simple HTTP/1.0 compliant web server daemon.\n");
  printf("Description:\n");
  printf("  The executable creates a background HTTP server process listening on port 80.\n");
  printf("  As port 80 is privileged, the executable needs to be ran with root permissions (e.g. sudo), or another port has to be specified.\n");
  printf("  See the below section for instructions on possible options that can be passed into the executable.\n");
  printf("Options:\n");
  printf("  -h, --help             Prints information regarding usage of the program.\n");
  printf("  -q, --queues <number>  Sets the maximum amount of connection request queues the listening socket will accept before rejecting further ones.\n");
  printf("  -d, --directory <path> Provides the program with the directory from where files should be served to clients, named the root directory.\n");
  printf("  -p, --port <port>      Specifies the port to host the server on. By default, the port is 80.\n");
  printf("  -v, --verbose          Sets the output to verbose mode.\n");
}

void parse_args(int argc, char **argv, struct server_config *config) {
  int opt;

  struct option long_options[] = {
    {"help",      no_argument,       0, 'h'},
    {"queues",    required_argument, 0, 'q'},
    {"directory", required_argument, 0, 'd'},
    {"port",      required_argument, 0, 'p'},
    {"verbose",   no_argument,       0, 'v'},
    {0,           0,                 0,  0 }
  };

  while (1) {
    opt = getopt_long(argc, argv, "hq:d:p:v", long_options, NULL);
    switch (opt) {
    case 'h':
      print_usage();
      exit(0); break;
    case 'q':
      config->queues = strtol(optarg, NULL, 10);
      break;
    case 'd':
      memset(config->directory, 0, sizeof(config->directory));
      strcpy(config->directory, optarg);
      break;
    case 'p':
      config->port = strtol(optarg, NULL, 10);
      break;
    case 'v':
      config->verbose = true;
      break;
    case '?':
      fprintf(stderr, "httpd: Invalid option passed!\n");
      print_usage();
      exit(1); break;
    case ':':
      fprintf(stderr, "httpd: Invalid argument '%s' for option '%c'", optarg, opt);
      print_usage();
      exit(1); break;
    case -1:
      return; break;
    }
  }
}

