/*
 * 02 - UDP client for the multiplexed server
 *
 * Goal: send a single datagram. UDP has no connection, so there is no
 * handshake and no answer to wait for.
 *
 * Usage: mux_client_udp <port> <server_ip> [message]
 */
#include <arpa/inet.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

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
  if (argc < 3 || argc > 4) {
    fprintf(stderr, "Usage: %s <port> <server_ip> [message]\n", argv[0]);
    return 1;
  }
  int port = parse_port(argv[1]);
  if (port < 0) {
    fprintf(stderr, "Invalid port: %s\n", argv[1]);
    return 1;
  }
  const char *message = argc == 4 ? argv[3] : "Hello from client";

  int sock = socket(AF_INET, SOCK_DGRAM, 0);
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

  if (sendto(sock, message, strlen(message), 0,
             (struct sockaddr *)&server_addr, sizeof server_addr) < 0) {
    perror("sendto");
    close(sock);
    return 1;
  }

  close(sock);
  return 0;
}