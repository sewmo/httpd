#ifndef ARGS_H
#define ARGS_H

#include "server.h"

/* INFO: Prints details regarding usage of the program. */
void print_usage();

/* INFO: Sets the default configuration for the server. */
void default_config(struct server_config *config);

/* INFO: Parses command line arguments. */
void parse_args(int argc, char **argv, struct server_config *config);

#endif
