#include "../include/server.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <dirent.h>
#include <errno.h>
#include <time.h>

/* 
   TODO: (PARTIAL: Only checks root directory) Check if the program has read permissions on the root directory, and its subdirectories.
   TODO: Support for headers: Host, User-Agent, Accept.
   TODO: I/O Multiplexing for monitoring multiple clients. Needed for persistent connections.
   TODO: Ensure path parser does not allow malicious folder navigation using '..'.
   TODO: More path parser support for special characters.
   TODO: Access logs, error logs, timestamp logs. Example: (127.0.0.1 - - [26/May/2026:18:31:22] "GET /index.html HTTP/1.1" 200 512)
   TODO: Improve MIME type support. Method used for determining MIME type could also be improved?
*/

/*
   INFO: Consider using strtok() for token parsing.
*/ 

#define HTTP_VERSION "HTTP/1.0"
#define STATUS_OK 200
#define STATUS_BAD_REQUEST 400
#define STATUS_FORBIDDEN 403
#define STATUS_NOT_FOUND 404
#define STATUS_NOT_IMPLEMENTED 501
#define STATUS_VERSION_NOT_SUPPORTED 505

/* INFO: Opens a file, determines the length of the contents, then closes the file. */
static int get_file_len(char *file, bool binary) {
  FILE *stream;
  if (!binary)
    stream = fopen(file, "r");
  else
    stream = fopen(file, "rb");

  fseek(stream, 0, SEEK_END);
  int len = ftell(stream);
  rewind(stream);

  fclose(stream);

  return len;
}

/* INFO: Sends the specified payload (msg) of specified length (len) using the specified socket (fd). */
static void send_all(char *msg, int fd, int len) { 
  size_t bytes_left = len;
  ssize_t bytes_sent;
  const char *ptr = (const char *)msg;
  while (bytes_left > 0) {
    bytes_sent = send(fd, ptr, bytes_left, 0);
    if (bytes_sent < 0) {
      fprintf(stderr, "ERROR: Could not send bytes to connected client!\n");
      exit(1);
    }
    bytes_left -= bytes_sent;
    ptr += bytes_sent;
  } 
}

/* INFO: Sends the contents of a specified file to a provided client connected via socket. */
static void send_file(char *file, int fd, bool binary, bool verbose) {
  FILE *stream;
  if (!binary) 
    stream = fopen(file, "r");
  else 
    stream = fopen(file, "rb");

  char buf[8192] = {0};
  int bytes_read; int total = 0;
  if (binary && verbose) printf("INFO: Contents of message body is binary, not printing.\n");
  while ((bytes_read = fread(buf, sizeof(char), sizeof(buf), stream)) > 0) {
    if (!binary && verbose) printf("%s", buf);
    if (verbose) printf("INFO: Bytes read from stream: %d\n", bytes_read);
    send_all(buf, fd, bytes_read);
    total += bytes_read;
  }
  if (ferror(stream) != 0) {
    fprintf(stderr, "ERROR: Encountered an error while reading the file stream!\n");
    exit(1);
  }
  if (verbose) printf("INFO: Total bytes read from stream: %d\n", total);
  fclose(stream);
}

/* INFO: Sends an HTTP message to the client via the provided socket (fd). 
         The 'status' parameter determines the status of the message. 
         The 'request_target' parameter determines the file requested by the client. */
static void send_http(struct http_server *server, struct server_config *config, int status, int fd, char *request_target) {
  char text_types[7][16] = {"html", "css", "js", "javascript", "json", "txt", "csv", };
  char image_types[8][16] = {"ico", "png", "jpg", "jpeg", "gif", "svg", "avif", "webp"};

  bool found = false;
  bool binary = false;
  char content_type[64] = {0};
  for (int i = 0; i < 7; i++) {
    char search[32];
    snprintf(search, sizeof(search), ".%s", text_types[i]);
    if (strstr(request_target, search) != NULL) {
      char buf[64] = {0}; char replace[32] = {0};
      strcat(replace, text_types[i]);
      snprintf(buf, sizeof(buf), "text/%s; charset=UTF-8", replace);
      strcpy(content_type, buf);
      found = true; binary = false;
      break;
    }
  }

  if (!found) {
    for (int i = 0; i < 8; i++) {
      char search[32];
      snprintf(search, sizeof(search), ".%s", image_types[i]);
      if (strstr(request_target, image_types[i]) != NULL) {
        char buf[64] = {0}; char replace[32] = {0};
        if (strcmp(image_types[i], "ico") == 0)
          strcat(replace, "x-icon");
        else strcat(replace, image_types[i]);
        snprintf(buf, sizeof(buf), "image/%s", replace);
        strcpy(content_type, buf);
        found = true; binary = true;
        break;
      }
    }
  }

  if (!found && config->verbose) { printf("INFO: Could not recognize content type of the request target! Changing status to %d.\n", STATUS_NOT_FOUND); }  

  char message[1024] = {0};
  char message_status[64] = {0};
  switch (status) {
    case STATUS_OK: 
      snprintf(message_status, sizeof(message_status), "%s %d OK\r\n", HTTP_VERSION, STATUS_OK);
      break;
    case STATUS_BAD_REQUEST: 
      snprintf(message_status, sizeof(message_status), "%s %d Bad Request\r\n", HTTP_VERSION, STATUS_BAD_REQUEST);
      break;
    case STATUS_NOT_IMPLEMENTED: 
      snprintf(message_status, sizeof(message_status), "%s %d Not Implemented\r\n", HTTP_VERSION, STATUS_NOT_IMPLEMENTED);
      break;
    case STATUS_VERSION_NOT_SUPPORTED: 
      snprintf(message_status, sizeof(message_status), "%s %d Version Not Supported\r\n", HTTP_VERSION, STATUS_VERSION_NOT_SUPPORTED);
      break;
    case STATUS_NOT_FOUND: 
      snprintf(message_status, sizeof(message_status), "%s %d Not Found\r\n", HTTP_VERSION, STATUS_NOT_FOUND);
      break;
    case STATUS_FORBIDDEN:
      snprintf(message_status, sizeof(message_status), "%s %d Forbidden\r\n", HTTP_VERSION, STATUS_FORBIDDEN);
      break;
    default: 
      fprintf(stderr, "ERROR: No case exists to construct HTTP message for status %d!\n", status);
      exit(1);
      break;
  }
  strcat(message, message_status);

  if (status != STATUS_OK) {
    if (config->verbose) printf("INFO: Sending HTTP status line %d:\n%s\n", status, message);
    send_all(message, fd, strlen(message));
    return;
  }

  int body_length = get_file_len(request_target, binary);

  time_t time_now = time(NULL);
  struct tm *time_gmt;
  time_gmt = gmtime(&time_now);
  char time_buf[128];

  strftime(time_buf, sizeof(time_buf), "%a, %d %b %Y %H:%M:%S GMT", time_gmt);

  char headers[4][256];
  snprintf(headers[0], sizeof(headers[0]), "Content-Length: %d\r\n", body_length);
  snprintf(headers[1], sizeof(headers[1]), "Content-Type: %s\r\n", content_type);
  snprintf(headers[2], sizeof(headers[2]), "Date: %s\r\n", time_buf);
  snprintf(headers[3], sizeof(headers[3]), "Connection: close\r\n");
  for (int i = 0; i < 4; i++) strcat(message, headers[i]);

  strcat(message, "\r\n");

  if (config->verbose) printf("INFO: Sending HTTP headers and status line:\n%s\n", message);
  send_all(message, fd, strlen(message));

  if (config->verbose) printf("INFO: Sending HTTP message body:\n");
  send_file(request_target, fd, binary, config->verbose);
}

/* INFO: Parses an HTTP request from a client. Returns the corresponding status code for the given request, and supplies the provided 'request_target' string. */
static int parse_request(struct http_server *server, struct server_config *config, char *request, char *request_target) {
  char tokens[3][64];
  int i = 0; int j = 0; int k = 0;
  while (request[i] != '\r') {
    if (request[i] == ' ') {
      if (k >= 2) {
        if (config->verbose) printf("INFO: Encountered more than 3 tokens while parsing client's request! Returning %d.\n", STATUS_BAD_REQUEST);
        return STATUS_BAD_REQUEST; 
      } 
      tokens[k][j] = '\0';
      i++; k++; j = 0;
      continue; 
    }
    tokens[k][j] = request[i];
    i++; j++;
  }
  tokens[2][j] = '\0';

  if (strcmp(tokens[0], "GET") != 0) {
    if (config->verbose) printf("INFO: Method requested by client is not implemented! Returning %d.\n", STATUS_NOT_IMPLEMENTED);
    return STATUS_NOT_IMPLEMENTED;
  }

  // NOTE: Support HTTP/1.1 for now:
  if (strcmp(tokens[2], HTTP_VERSION) != 0 && strcmp(tokens[2], "HTTP/1.1") != 0) {
    if (config->verbose) printf("INFO: Client uses a different version that is not supported by the server! Returning %d.\n", STATUS_VERSION_NOT_SUPPORTED);
    return STATUS_VERSION_NOT_SUPPORTED;
  }

  char target[512];
  if (strcmp(tokens[1], "/") == 0) {
    snprintf(target, sizeof(target), "%s/index.html", config->directory);
    strcat(request_target, target);
  } else {
    snprintf(target, sizeof(target), "%s%s", config->directory, tokens[1]);
    strcat(request_target, target);
  }

  if (strstr(request_target, "..") != NULL) {
    if (config->verbose) printf("INFO: The client's request target attempted to access a restricted parent directroy! Returning %d.\n", STATUS_FORBIDDEN);
    return STATUS_FORBIDDEN;
  }

  if (strstr(request_target, "%2e") != NULL) {
    if (config->verbose) printf("INFO: The client's request target attempted to access a restricted parent directroy! Returning %d.\n", STATUS_FORBIDDEN);
    return STATUS_FORBIDDEN;
  }

  if (access(request_target, F_OK) != 0) {
    if (config->verbose) printf("INFO: The client's request target does not exist! Returning %d.\n", STATUS_NOT_FOUND);
    return STATUS_NOT_FOUND;
  }

  if (access(request_target, R_OK) != 0) {
    if (config->verbose) printf("INFO: The client's request target cannot be read by the process! Returning %d.\n", STATUS_FORBIDDEN);
    return STATUS_FORBIDDEN;
  }

  return STATUS_OK;
}

// INFO: Initializes the web server, validates the directory, creates a listening socket and binds it to an address.
void init_server(struct http_server *server, struct server_config *config) {
  server->port = config->port;

  DIR* dir = opendir(config->directory);
  if (dir) {
    if (config->verbose) printf("INFO: Root directory '%s' exists!\n", config->directory);
    closedir(dir);
  } else if (ENOENT == errno) {
    fprintf(stderr, "ERROR: The root directory '%s' could not be found!\n", config->directory);
    exit(1);
  } else if (EACCES == errno) {
    fprintf(stderr, "ERROR: The root directory '%s' exists, but the program lacks permissions to access it!\n", config->directory);
    exit(1);
  } else {
    fprintf(stderr, "ERROR: Failed to open the root directory '%s'\n", config->directory);
    exit(1);
  }

  server->addr.sin_family = AF_INET;
  server->addr.sin_addr.s_addr = htonl(INADDR_ANY);
  server->addr.sin_port = htons(server->port);

  server->socket = socket(AF_INET, SOCK_STREAM, 0);
  if (server->socket < 0) {
    fprintf(stderr, "ERROR: Could not get a socket descriptor for the listening socket!\n");
    exit(1);
  }
  if (config->verbose) printf("INFO: Created a socket file descriptor!\n");

  if (bind(server->socket, (struct sockaddr *)&server->addr, sizeof(server->addr)) < 0) {
    fprintf(stderr, "ERROR: Could not bind the socket to port %d! Other processes could be listening on port %d, or the executable may lack root privileges!\n", config->port, config->port);
    exit(1);
  }
  if (config->verbose) printf("INFO: Bound socket file descriptor to port %d on all interfaces!\n", config->port);

  if (listen(server->socket, config->queues) < 0) {
    fprintf(stderr, "ERROR: Could not mark socket as passive!\n");
    exit(1);
  }
  if (config->verbose) printf("INFO: Server is ready to accept clients!\n");
}

// INFO: Starts the client acception loop.
void accept_clients(struct http_server *server, struct server_config *config) {
  struct sockaddr_in client_addr;
  socklen_t client_len = sizeof(client_addr);
  int client_socket;

  if (config->verbose) printf("INFO: Starting client accept loop!\n");
  while (true) {
    client_socket = accept(server->socket, (struct sockaddr *)&client_addr, &client_len);
    if (client_socket < 0) {
      fprintf(stderr, "ERROR: Could not get a socket descriptor for connected client!\n");
      exit(1);
    }

    char *client_ip = inet_ntoa(client_addr.sin_addr);
    uint16_t client_port = ntohs(client_addr.sin_port);
    if (config->verbose) { 
      printf("INFO: New client connected to server!\n");
      printf("INFO: Client IP address: %s\n", client_ip);
      printf("INFO: Client port: %d\n", client_port);
      printf("INFO: Waiting to receive HTTP requests from the client.\n");
    }

    char request[2048];
    if (recv(client_socket, request, sizeof(request), 0) < 0) {
      fprintf(stderr, "ERROR: Got an error while trying to receive request from the client!\n");
      exit(1);
    }
    if (config->verbose) printf("INFO: Request received from client:\n%s\n", request);

    char request_target[512] = {0};
    int status = parse_request(server, config, request, request_target);
    send_http(server, config, status, client_socket, request_target);

    close(client_socket);
  }
}

// INFO: Closes the server's listening socket.
void close_server(struct http_server *server) {
  close(server->socket);
  server->socket = 0;
}


