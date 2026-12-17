/*
 * congestion_control.c
 *
 * Experiment: the handshake as a separate module. Superseded by accept_client()
 * in 03-udp-file-transfer/server.c (which also retries). Not built by the Makefile.
 */
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include "congestion_control.h"

#define BUFFER_SIZE 1024

int three_way_handshake(int sock, struct sockaddr_in *client_addr)
{
    char buf[BUFFER_SIZE];
    socklen_t len = sizeof *client_addr;

    /* Receive SYN */
    ssize_t n = recvfrom(sock, buf, sizeof buf - 1, 0, (struct sockaddr *)client_addr, &len);
    if (n < 0)
        return -1;
    buf[n] = '\0';
    if (strcmp(buf, "SYN") != 0)
        return -1;

    /* Send SYN-ACK */
    const char *synack = "SYN-ACK";
    sendto(sock, synack, strlen(synack), 0, (struct sockaddr *)client_addr, len);
    printf("SYN-ACK sent\n");

    /* Wait for ACK */
    n = recvfrom(sock, buf, sizeof buf - 1, 0, (struct sockaddr *)client_addr, &len);
    if (n < 0)
        return -1;
    buf[n] = '\0';
    if (strcmp(buf, "ACK") != 0)
        return -1;

    printf("ACK received\n");
    return 0;
}