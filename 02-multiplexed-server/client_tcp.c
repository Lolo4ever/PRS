/*
 * 02 - TCP client for the multiplexed server
 *
 * Goal: send lines typed on stdin and print the echoed answer.
 * Type "stop" to quit.
 *
 * Usage: mux_client_tcp <port> <server_ip>
 */
#include <arpa/inet.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#define BUFFER_SIZE 1024

static int parse_port(const char *text)
{
  char *end;
  long port = strtol(text, &end, 10);
  if (*text == '\0' || *end != '\0' || port < 1 || port > 65535)
    return -1;
  return (int)port;
}

int main(int argc, char *argv[])
{
  if (argc != 3) {
    fprintf(stderr, "Usage: %s <port> <server_ip>\n", argv[0]);
    return 1;
  }
  int port = parse_port(argv[1]);
  if (port < 0) {
    fprintf(stderr, "Invalid port: %s\n", argv[1]);
    return 1;
  }

  int sock = socket(AF_INET, SOCK_STREAM, 0);
  if (sock < 0) {
    perror("socket");
    return 1;
  }

  struct sockaddr_in server_addr;
  memset(&server_addr, 0, sizeof server_addr);
  server_addr.sin_family = AF_INET;
  server_addr.sin_port   = htons(port);
  if (inet_aton(argv[2], &server_addr.sin_addr) == 0) {
    fprintf(stderr, "Invalid IP address: %s\n", argv[2]);
    close(sock);
    return 1;
  }

  if (connect(sock, (struct sockaddr *)&server_addr, sizeof server_addr) < 0) {
    perror("connect");
    close(sock);
    return 1;
  }
  printf("Connected. Type a message (\"stop\" to quit).\n");

  char line[BUFFER_SIZE];
  char reply[BUFFER_SIZE];

  while (fgets(line, sizeof line, stdin) != NULL) {
    if (write(sock, line, strlen(line)) < 0) {
      perror("write");
      break;
    }

    ssize_t n = read(sock, reply, sizeof reply - 1);
    if (n < 0) {
      perror("read");
      break;
    }
    if (n == 0) {
      printf("Server closed the connection\n");
      break;
    }
    reply[n] = '\0';
    printf("%s", reply);

    if (strcmp(line, "stop\n") == 0)
      break;
  }

  close(sock);
  return 0;
}