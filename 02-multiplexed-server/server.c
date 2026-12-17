/*
 * 02 - Multiplexed TCP + UDP server
 *
 * Goal: serve TCP and UDP clients from one process. TCP clients get an echo
 * from a dedicated child process; UDP datagrams are just printed.
 *
 * How: select() waits on both sockets at once. When the TCP socket is ready,
 * accept() the client and fork(); the child echoes until the client
 * disconnects while the parent goes back to select().
 *
 * Usage: mux_server <tcp_port> <udp_port>
 */
#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>

#define BUFFER_SIZE 1024
#define BACKLOG     5

static int parse_port(const char *text)
{
    char *end;
    long port = strtol(text, &end, 10);
    if (*text == '\0' || *end != '\0' || port < 1 || port > 65535)
        return -1;
    return (int)port;
}

/* Create a socket of the given type bound to INADDR_ANY:port. Returns -1 on error. */
static int make_socket(int type, int port)
{
    int sock = socket(AF_INET, type, 0);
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

/* Runs in the child process: echo everything back until the client disconnects. */
static void serve_tcp_client(int client_sock)
{
    char buffer[BUFFER_SIZE];
    ssize_t n;

    while ((n = read(client_sock, buffer, sizeof buffer - 1)) > 0) {
        if (write(client_sock, buffer, n) < 0) {
            perror("write");
            break;
        }
        buffer[n] = '\0';
        printf("[TCP] %s", buffer);
    }
    if (n < 0)
        perror("read");
    close(client_sock);
}

int main(int argc, char *argv[])
{
    if (argc != 3) {
        fprintf(stderr, "Usage: %s <tcp_port> <udp_port>\n", argv[0]);
        return 1;
    }
    int tcp_port = parse_port(argv[1]);
    int udp_port = parse_port(argv[2]);
    if (tcp_port < 0 || udp_port < 0) {
        fprintf(stderr, "Ports must be integers between 1 and 65535\n");
        return 1;
    }

    int tcp_sock = make_socket(SOCK_STREAM, tcp_port);
    int udp_sock = make_socket(SOCK_DGRAM, udp_port);
    if (tcp_sock < 0 || udp_sock < 0)
        return 1;

    if (listen(tcp_sock, BACKLOG) < 0) {
        perror("listen");
        return 1;
    }
    printf("Listening: TCP %d, UDP %d\n", tcp_port, udp_port);

    /* Finished children are reaped automatically (no zombie processes) */
    signal(SIGCHLD, SIG_IGN);

    int max_fd = tcp_sock > udp_sock ? tcp_sock : udp_sock;

    for (;;) {
        /* select() modifies the set, so it has to be rebuilt on every iteration */
        fd_set ready;
        FD_ZERO(&ready);
        FD_SET(tcp_sock, &ready);
        FD_SET(udp_sock, &ready);

        if (select(max_fd + 1, &ready, NULL, NULL, NULL) < 0) {
            if (errno == EINTR)
                continue;
            perror("select");
            break;
        }

        if (FD_ISSET(tcp_sock, &ready)) {
            struct sockaddr_in client;
            socklen_t client_len = sizeof client;
            int client_sock = accept(tcp_sock, (struct sockaddr *)&client, &client_len);

            if (client_sock < 0) {
                perror("accept");
            } else {
                pid_t pid = fork();
                if (pid < 0) {
                    perror("fork");
                    close(client_sock);
                } else if (pid == 0) {
                    /* Child: only needs its client socket */
                    close(tcp_sock);
                    close(udp_sock);
                    serve_tcp_client(client_sock);
                    exit(0);
                } else {
                    /* Parent: the child owns the client socket now */
                    printf("TCP client %s:%d -> child process %d\n",
                           inet_ntoa(client.sin_addr), ntohs(client.sin_port), (int)pid);
                    close(client_sock);
                }
            }
        }

        if (FD_ISSET(udp_sock, &ready)) {
            char buffer[BUFFER_SIZE];
            struct sockaddr_in client;
            socklen_t client_len = sizeof client;

            ssize_t n = recvfrom(udp_sock, buffer, sizeof buffer - 1, 0,
                                 (struct sockaddr *)&client, &client_len);
            if (n < 0) {
                perror("recvfrom");
            } else {
                buffer[n] = '\0';
                printf("[UDP from %s:%d] %s\n",
                       inet_ntoa(client.sin_addr), ntohs(client.sin_port), buffer);
            }
        }
    }

    close(tcp_sock);
    close(udp_sock);
    return 1;
}