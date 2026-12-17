/*
 * 03 - UDP file server (stop-and-wait with retransmission)
 *
 * Goal: send a file over UDP, complete and in order, although UDP may lose
 * datagrams.
 *
 * How:
 *   1. Handshake on PUBLIC_PORT (SYN / SYN-ACK:<data port> / ACK). Lost
 *      handshake messages are retried.
 *   2. The file is cut into segments with an 8-digit sequence number.
 *   3. Each segment is sent and the server waits for its ACK. If none arrives
 *      before the timeout, the segment is sent again.
 *   4. The timeout follows the measured round-trip time, like TCP's:
 *         RTO = SRTT + 4 * RTTVAR
 *      It doubles after each timeout. Retransmitted segments give no RTT
 *      sample, since their ACK could belong to either copy (Karn's rule).
 *   5. An empty segment marks the end of the file.
 *
 * Usage: udp_server <file_to_send>
 */
#include <arpa/inet.h>
#include <stdlib.h>
#include "common.h"

#define INITIAL_RTO_MS 200.0
#define MIN_RTO_MS     5.0
#define MAX_RTO_MS     1000.0
#define MAX_RETRIES    15       /* retransmissions per segment before giving up */

typedef struct {
    double srtt;                /* smoothed round-trip time (ms) */
    double rttvar;              /* smoothed deviation (ms) */
    double rto_ms;              /* current retransmission timeout (ms) */
    int    has_sample;
    int    retransmissions;     /* statistics */
} sender_state;

static void sender_init(sender_state *st)
{
  st->srtt = st->rttvar = 0.0;
  st->rto_ms = INITIAL_RTO_MS;
  st->has_sample = 0;
  st->retransmissions = 0;
}

static void clamp_rto(sender_state *st)
{
  if (st->rto_ms < MIN_RTO_MS) st->rto_ms = MIN_RTO_MS;
  if (st->rto_ms > MAX_RTO_MS) st->rto_ms = MAX_RTO_MS;
}

/* Same estimator as TCP (alpha = 1/8, beta = 1/4) */
static void rtt_update(sender_state *st, double sample_ms)
{
  if (!st->has_sample) {
    st->srtt = sample_ms;
    st->rttvar = sample_ms / 2.0;
    st->has_sample = 1;
  } else {
    double diff = st->srtt - sample_ms;
    if (diff < 0) diff = -diff;
    st->rttvar = 0.75 * st->rttvar + 0.25 * diff;
    st->srtt   = 0.875 * st->srtt + 0.125 * sample_ms;
  }
  st->rto_ms = st->srtt + 4.0 * st->rttvar;
  clamp_rto(st);
}

/* Create a UDP socket bound to INADDR_ANY:port. Returns -1 on error. */
static int make_udp_socket(int port)
{
  int sock = socket(AF_INET, SOCK_DGRAM, 0);
  if (sock < 0) {
    perror("socket");
    return -1;
  }

  int reuse = 1;
  if (setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof reuse) < 0) {
    perror("setsockopt");
    close(sock);
    return -1;
  }

  struct sockaddr_in addr;
  memset(&addr, 0, sizeof addr);
  addr.sin_family      = AF_INET;
  addr.sin_addr.s_addr = htonl(INADDR_ANY);
  addr.sin_port        = htons(port);

  if (bind(sock, (struct sockaddr *)&addr, sizeof addr) < 0) {
    perror("bind");
    close(sock);
    return -1;
  }
  return sock;
}

/* Wait for a SYN, then answer SYN-ACK until the client confirms with ACK. */
static int accept_client(int public_sock, struct sockaddr_in *client)
{
  char buf[64];

  for (;;) {
    socklen_t len = sizeof *client;
    ssize_t n = recvfrom(public_sock, buf, sizeof buf - 1, 0,
                         (struct sockaddr *)client, &len);
    if (n < 0) {
      perror("recvfrom");
      return -1;
    }
    buf[n] = '\0';
    if (strcmp(buf, "SYN") == 0)
      break;
  }
  printf("SYN from %s:%d\n", inet_ntoa(client->sin_addr), ntohs(client->sin_port));

  char synack[32];
  snprintf(synack, sizeof synack, "SYN-ACK:%d", DATA_PORT);

  for (int attempt = 0; attempt < HANDSHAKE_RETRIES; attempt++) {
    sendto(public_sock, synack, strlen(synack), 0,
           (struct sockaddr *)client, sizeof *client);

    if (wait_readable(public_sock, HANDSHAKE_TIMEOUT_MS) <= 0) {
      printf("No ACK yet, resending SYN-ACK\n");
      continue;
    }

    struct sockaddr_in from;
    socklen_t from_len = sizeof from;
    ssize_t n = recvfrom(public_sock, buf, sizeof buf - 1, 0,
                         (struct sockaddr *)&from, &from_len);
    if (n < 0) {
      perror("recvfrom");
      return -1;
    }
    buf[n] = '\0';

    if (strcmp(buf, "ACK") == 0 &&
        from.sin_addr.s_addr == client->sin_addr.s_addr &&
        from.sin_port == client->sin_port) {
      printf("Handshake complete\n");
      return 0;
    }
  }
  fprintf(stderr, "Handshake failed: no ACK from the client\n");
  return -1;
}

/*
 * Send one segment and wait for its ACK, retransmitting on timeout.
 * Returns 0 once the segment is acknowledged, -1 if we give up.
 */
static int send_reliably(int sock, const struct sockaddr_in *dst,
                         const char *segment, size_t len, long seq,
                         sender_state *st)
{
  for (int attempt = 0; attempt <= MAX_RETRIES; attempt++) {
    double sent_at = now_ms();

    if (sendto(sock, segment, len, 0, (const struct sockaddr *)dst, sizeof *dst) < 0) {
      perror("sendto");
      return -1;
    }
    if (attempt > 0)
      st->retransmissions++;

    double deadline = sent_at + st->rto_ms;
    for (;;) {
      double remaining = deadline - now_ms();
      if (remaining <= 0)
        break;

      int r = wait_readable(sock, remaining);
      if (r < 0) {
        perror("select");
        return -1;
      }
      if (r == 0)
        break;

      char buf[ACK_SIZE + 1];
      ssize_t n = recvfrom(sock, buf, sizeof buf - 1, 0, NULL, NULL);
      if (n < 0) {
        perror("recvfrom");
        return -1;
      }

      if (parse_ack(buf, n) == seq) {
        if (attempt == 0)               /* Karn's rule */
          rtt_update(st, now_ms() - sent_at);
        return 0;
      }
      /* ACK of an older segment (duplicate): ignore it and keep waiting */
    }

    /* Timeout: back off before the next attempt */
    st->rto_ms *= 2.0;
    clamp_rto(st);
    printf("Timeout on segment %ld, retransmitting (%d/%d, RTO now %.0f ms)\n",
           seq, attempt + 1, MAX_RETRIES, st->rto_ms);
  }
  return -1;
}

static int send_file(int sock, const struct sockaddr_in *client, FILE *in)
{
  sender_state st;
  sender_init(&st);

  char segment[SEGMENT_SIZE];
  long seq = 0;
  size_t n;

  /* The last iteration reads 0 bytes: that empty segment is the end marker */
  do {
    n = fread(segment + HEADER_SIZE, 1, CHUNK_SIZE, in);
    if (n < CHUNK_SIZE && ferror(in)) {
      perror("fread");
      return -1;
    }

    if (++seq > MAX_SEQ) {
      fprintf(stderr, "File too large for 8-digit sequence numbers\n");
      return -1;
    }

    /* snprintf adds a '\0', so write to a temporary buffer first */
    char header[HEADER_SIZE + 1];
    snprintf(header, sizeof header, "%08ld", seq);
    memcpy(segment, header, HEADER_SIZE);

    if (send_reliably(sock, client, segment, HEADER_SIZE + n, seq, &st) < 0) {
      fprintf(stderr, "Giving up on segment %ld\n", seq);
      return -1;
    }
  } while (n > 0);

  printf("Transfer complete: %ld segments (including the end marker), "
         "%d retransmissions, final RTO %.1f ms\n",
         seq, st.retransmissions, st.rto_ms);
  return 0;
}

int main(int argc, char *argv[])
{
  if (argc != 2) {
    fprintf(stderr, "Usage: %s <file_to_send>\n", argv[0]);
    return 1;
  }

  FILE *in = fopen(argv[1], "rb");        /* binary mode */
  if (!in) {
    perror(argv[1]);
    return 1;
  }

  /* The data socket is ready BEFORE the client is told about it */
  int public_sock = make_udp_socket(PUBLIC_PORT);
  int data_sock   = make_udp_socket(DATA_PORT);
  if (public_sock < 0 || data_sock < 0) {
    fclose(in);
    return 1;
  }

  printf("Waiting for a client on UDP port %d...\n", PUBLIC_PORT);

  struct sockaddr_in client;
  int rc = -1;
  if (accept_client(public_sock, &client) == 0) {
    printf("Sending %s\n", argv[1]);
    rc = send_file(data_sock, &client, in);
  }

  fclose(in);
  close(data_sock);
  close(public_sock);
  return rc < 0;
}