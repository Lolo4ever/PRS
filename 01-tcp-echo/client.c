/*
 * 01 - TCP echo client
 *
 * Goal: connect to the echo server, send one message, print the answer.
 *
 * Usage: tcp_echo_client [server_ip]      (default: 127.0.0.1)
 */
#include <arpa/inet.h>
#include <netinet/in.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#define SERVER_PORT 20000
#define BUFFER_SIZE 100

int main(int argc, char *argv[])
{
	const char *server_ip = argc > 1 ? argv[1] : "127.0.0.1";

	int sock = socket(AF_INET, SOCK_STREAM, 0);
	if (sock < 0) {
		perror("socket");
		return 1;
	}
	printf("Client socket descriptor: %d\n", sock);

	/* Address of the SERVER we want to reach */
	struct sockaddr_in server_addr;
	memset(&server_addr, 0, sizeof server_addr);
	server_addr.sin_family = AF_INET;
	server_addr.sin_port   = htons(SERVER_PORT);
	/* inet_aton returns non-zero on success and already writes network byte order */
	if (inet_aton(server_ip, &server_addr.sin_addr) == 0) {
		fprintf(stderr, "Invalid IP address: %s\n", server_ip);
		close(sock);
		return 1;
	}

	if (connect(sock, (struct sockaddr *)&server_addr, sizeof server_addr) < 0) {
		perror("connect");
		close(sock);
		return 1;
	}
	printf("Connected to %s:%d\n", server_ip, SERVER_PORT);

	/* Which local address and port did the OS give us? */
	struct sockaddr_in local_addr;
	socklen_t local_len = sizeof local_addr;
	if (getsockname(sock, (struct sockaddr *)&local_addr, &local_len) == 0)
		printf("Local address: %s:%d\n", inet_ntoa(local_addr.sin_addr), ntohs(local_addr.sin_port));

	const char *message = "Hello";
	if (write(sock, message, strlen(message)) < 0) {
		perror("write");
		close(sock);
		return 1;
	}

	char recv_buf[BUFFER_SIZE];
	ssize_t n = read(sock, recv_buf, sizeof recv_buf - 1);
	if (n < 0) {
		perror("read");
		close(sock);
		return 1;
	}
	recv_buf[n] = '\0';
	printf("[Server says] %s (%zd bytes)\n", recv_buf, n);

	close(sock);
	return 0;
}