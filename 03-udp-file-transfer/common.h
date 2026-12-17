/*
 * 03 - Shared definitions for the UDP file transfer
 *
 * Protocol summary (details in README.md):
 *   segment = 8 ASCII digits (sequence number, from 1) + up to 1016 bytes of data
 *   ACK     = "ACK_" + 8 digits (12 bytes), acknowledges exactly one segment
 *   end of file = a segment with an EMPTY payload (header only)
 */
#ifndef COMMON_H
#define COMMON_H

#include <ctype.h>
#include <errno.h>
#include <netinet/in.h>
#include <stdio.h>
#include <string.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <time.h>
#include <unistd.h>

#define PUBLIC_PORT 6666    /* handshake port */
#define DATA_PORT   6667    /* port used for the transfer itself */

#define HEADER_SIZE  8
#define SEGMENT_SIZE 1024
#define CHUNK_SIZE   (SEGMENT_SIZE - HEADER_SIZE)   /* 1016 bytes of data */
#define ACK_SIZE     12
#define MAX_SEQ      99999999L                      /* largest 8-digit number */

#define HANDSHAKE_TIMEOUT_MS 1000
#define HANDSHAKE_RETRIES    5

/* Monotonic clock in milliseconds (unaffected by system time changes) */
static inline double now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1000.0 + ts.tv_nsec / 1e6;
}

/* Wait until fd is readable. Returns >0 if readable, 0 on timeout, <0 on error. */
static inline int wait_readable(int fd, double timeout_ms)
{
    fd_set set;
    struct timeval tv;

    if (timeout_ms < 0)
        timeout_ms = 0;
    FD_ZERO(&set);
    FD_SET(fd, &set);
    tv.tv_sec  = (time_t)(timeout_ms / 1000.0);
    tv.tv_usec = (long)((timeout_ms - tv.tv_sec * 1000.0) * 1000.0);

    int r = select(fd + 1, &set, NULL, NULL, &tv);
    if (r < 0 && errno == EINTR)
        return 0;
    return r;
}

/* Parse 8 ASCII digits. Returns the number, or -1 if they are not all digits. */
static inline long parse_seq(const char *s)
{
    long value = 0;
    for (int i = 0; i < HEADER_SIZE; i++) {
        if (!isdigit((unsigned char)s[i]))
            return -1;
        value = value * 10 + (s[i] - '0');
    }
    return value;
}

/* Returns the sequence number of a valid "ACK_xxxxxxxx" message, or -1. */
static inline long parse_ack(const char *buf, ssize_t n)
{
    if (n != ACK_SIZE || memcmp(buf, "ACK_", 4) != 0)
        return -1;
    return parse_seq(buf + 4);
}

static inline void send_ack(int sock, const struct sockaddr_in *dst, long seq)
{
    char ack[ACK_SIZE + 1];
    snprintf(ack, sizeof ack, "ACK_%08ld", seq);
    sendto(sock, ack, ACK_SIZE, 0, (const struct sockaddr *)dst, sizeof *dst);
}

#endif