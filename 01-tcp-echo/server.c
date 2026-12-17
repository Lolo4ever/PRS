/*
 * 01 - TCP echo server
 *
 * Goal: the smallest useful TCP server. It waits for a client, prints the
 * message it receives, answers, and goes back to waiting.
 *
 * Usage: tcp_echo_server
 */
#include <arpa/inet.h>
#include <netinet/in.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#define PORT        20000
#define BACKLOG     5
#define BUFFER_SIZE 100

int main(void)
{
	/* socket(domain, type, protocol): IPv4, TCP, protocol 0 = default */
	int listen_sock = socket(AF_INET, SOCK_STREAM, 0);
	if (listen_sock < 0) {
		perror("socket");
		return 1;
	}
	printf("Listening socket descriptor: %d\n", listen_sock);

	/* Allow restarting the server right after killing it */
	int reuse = 1;
	if (setsockopt(listen_sock, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof reuse) < 0) {
		perror("setsockopt");
		close(listen_sock);
		return 1;
	}

	/* Listen on every local interface. htonl/htons convert to network byte order. */
	struct sockaddr_in server_addr;
	memset(&server_addr, 0, sizeof server_addr);
	server_addr.sin_family      = AF_INET;
	server_addr.sin_addr.s_addr = htonl(INADDR_ANY);
	server_addr.sin_port        = htons(PORT);

	if (bind(listen_sock, (struct sockaddr *)&server_addr, sizeof server_addr) < 0) {
		perror("bind");
		close(listen_sock);
		return 1;
	}
	if (listen(listen_sock, BACKLOG) < 0) {
		perror("listen");
		close(listen_sock);
		return 1;
	}
	printf("Waiting for connections on port %d...\n", PORT);

	for (;;) {
		struct sockaddr_in client_addr;
		socklen_t client_len = sizeof client_addr;

		/* Blocks until a client connects; returns a NEW socket for that client */
		int client_sock = accept(listen_sock, (struct sockaddr *)&client_addr, &client_len);
		if (client_sock < 0) {
			perror("accept");
			continue;
		}
		printf("Client connected: %s:%d (descriptor %d)\n",
			   inet_ntoa(client_addr.sin_addr), ntohs(client_addr.sin_port), client_sock);

		char recv_buf[BUFFER_SIZE];
		ssize_t n = read(client_sock, recv_buf, sizeof recv_buf - 1);
		if (n < 0) {
			perror("read");
		} else {
			recv_buf[n] = '\0';
			printf("[Client says] %s (%zd bytes)\n", recv_buf, n);

			const char *reply = "message received!";
			if (write(client_sock, reply, strlen(reply)) < 0)
				perror("write");
		}
		close(client_sock);
	}
}