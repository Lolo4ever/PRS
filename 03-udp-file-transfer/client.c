/*
 * 03 - UDP file client
 *
 * Goal: receive a file from the server and write it to disk, whatever the
 * network does to individual datagrams.
 *
 * How:
 *   - Handshake: send SYN, get SYN-ACK:<data port>, send ACK (all retried).
 *   - Every segment is checked against the next expected sequence number:
 *       expected   -> write the data, ACK it
 *       duplicate  -> our earlier ACK was lost: ACK it again, do not write
 *       from the future -> ignored (cannot happen with stop-and-wait)
 *   - A segment with an empty payload means "end of file".
 *   - After the end marker the client stays around for a moment, in case the
 *     last ACK is lost and the server sends the marker again.
 *
 * Usage: udp_client [server_ip] [output_file]
 *        defaults: 127.0.0.1 and received.bin
 */
#include <arpa/inet.h>
#include <stdlib.h>
#include "common.h"

#define IDLE_TIMEOUT_MS 10000   /* give up if the server is silent this long */
#define LINGER_MS       1500    /* wait after the end marker for retransmissions */

/*
 * Handshake. On success, `data` holds the server address with the data port.
 */
static int connect_to_server(int sock, const struct sockaddr_in *public_addr,
                             struct sockaddr_in *data)
{
  char buf[64];

  for (int attempt = 0; attempt < HANDSHAKE_RETRIES; attempt++) {
    sendto(sock, "SYN", 3, 0, (const struct sockaddr *)public_addr, sizeof *public_addr);

    if (wait_readable(sock, HANDSHAKE_TIMEOUT_MS) <= 0) {
      printf("No answer, resending SYN\n");
      continue;
    }

    ssize_t n = recvfrom(sock, buf, sizeof buf - 1, 0, NULL, NULL);
    if (n < 0) {
      perror("recvfrom");
      return -1;
    }
    buf[n] = '\0';

    if (strncmp(buf, "SYN-ACK:", 8) == 0) {
      int port = atoi(buf + 8);
      if (port < 1 || port > 65535) {
        fprintf(stderr, "Invalid data port in SYN-ACK: %s\n", buf);
        return -1;
      }
      sendto(sock, "ACK", 3, 0, (const struct sockaddr *)public_addr, sizeof *public_addr);

      *data = *public_addr;
      data->sin_port = htons(port);
      printf("Connected, data port is %d\n", port);
      return 0;
    }
  }
  return -1;
}

/* After the end marker: re-ACK it if the server sends it again. */
static void linger(int sock, const struct sockaddr_in *data, long last_seq)
{
  char buf[SEGMENT_SIZE];

  while (wait_readable(sock, LINGER_MS) > 0) {
    ssize_t n = recvfrom(sock, buf, sizeof buf, 0, NULL, NULL);
    if (n >= HEADER_SIZE && parse_seq(buf) == last_seq)
      send_ack(sock, data, last_seq);
  }
}

static int receive_file(int sock, FILE *out, const struct sockaddr_in *public_addr,
                        const struct sockaddr_in *data, long *total_bytes)
{
  char segment[SEGMENT_SIZE];
  long expected = 1;

  for (;;) {
    if (wait_readable(sock, IDLE_TIMEOUT_MS) <= 0) {
      fprintf(stderr, "Nothing received for %d s, giving up\n", IDLE_TIMEOUT_MS / 1000);
      return -1;
    }

    ssize_t n = recvfrom(sock, segment, sizeof segment, 0, NULL, NULL);
    if (n < 0) {
      perror("recvfrom");
      return -1;
    }

    /* The server repeats SYN-ACK when our ACK was lost: send it again */
    if (n >= 7 && memcmp(segment, "SYN-ACK", 7) == 0) {
      sendto(sock, "ACK", 3, 0, (const struct sockaddr *)public_addr, sizeof *public_addr);
      continue;
    }

    if (n < HEADER_SIZE)
      continue;
    long seq = parse_seq(segment);
    if (seq < 0)
      continue;

    size_t payload = (size_t)n - HEADER_SIZE;

    if (seq == expected) {
      if (payload > 0 &&
          fwrite(segment + HEADER_SIZE, 1, payload, out) != payload) {
        perror("fwrite");
        return -1;
      }
      *total_bytes += (long)payload;
      send_ack(sock, data, seq);
      expected++;

      if (payload == 0) {             /* end of file */
        linger(sock, data, seq);
        return 0;
      }
    } else if (seq < expected) {
      send_ack(sock, data, seq);      /* duplicate: our ACK was lost */
    }
    /* seq > expected: ignored */
  }
}

int main(int argc, char *argv[])
{
  const char *server_ip = argc > 1 ? argv[1] : "127.0.0.1";
  const char *out_path  = argc > 2 ? argv[2] : "received.bin";

  int sock = socket(AF_INET, SOCK_DGRAM, 0);
  if (sock < 0) {
    perror("socket");
    return 1;
  }

  struct sockaddr_in public_addr, data_addr;
  memset(&public_addr, 0, sizeof public_addr);
  public_addr.sin_family = AF_INET;
  public_addr.sin_port   = htons(PUBLIC_PORT);
  if (inet_aton(server_ip, &public_addr.sin_addr) == 0) {
    fprintf(stderr, "Invalid IP address: %s\n", server_ip);
    close(sock);
    return 1;
  }

  FILE *out = fopen(out_path, "wb");      /* binary, truncates old content */
  if (!out) {
    perror(out_path);
    close(sock);
    return 1;
  }

  if (connect_to_server(sock, &public_addr, &data_addr) < 0) {
    fprintf(stderr, "Could not connect to %s:%d\n", server_ip, PUBLIC_PORT);
    fclose(out);
    close(sock);
    return 1;
  }

  long bytes = 0;
  int rc = receive_file(sock, out, &public_addr, &data_addr, &bytes);

  if (fclose(out) != 0) {
    perror("fclose");
    rc = -1;
  }
  close(sock);

  if (rc == 0)
    printf("Received %ld bytes into %s\n", bytes, out_path);
  return rc < 0;
}