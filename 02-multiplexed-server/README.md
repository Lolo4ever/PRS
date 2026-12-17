# 02: One server, two transports

## Goal

Make a single server handle TCP and UDP clients at the same time, and serve
several TCP clients concurrently.

## The problem it solves

The server in folder 01 blocks in `accept()`, so it can't do anything else
while it waits. It also deals with one client at a time. Two blocking calls on
two sockets would block each other.

## How it works

`server.c <tcp_port> <udp_port>`
- It opens a TCP socket and a UDP socket on two ports.
- `select()` waits on **both** at once and wakes up when either is ready.
- **TCP is ready:** `accept()` a client and `fork()`. The child closes the
  listening socket and echoes what the client sends until the client
  disconnects. The parent closes its copy of the client socket and goes back to
  `select()`.
- **UDP is ready:** `recvfrom()` the datagram and print it. UDP has no
  connections, so no child process is needed.

Clients:
- `client_tcp.c <port> <ip>` reads lines from stdin, sends them, and prints the
  echo. It stops when you type `stop`.
- `client_udp.c <port> <ip>` sends a single datagram.

## Run

    ./build/mux_server 5000 5001
    ./build/mux_client_tcp 5000 127.0.0.1
    ./build/mux_client_udp 5001 127.0.0.1

## Things I learned here

- `fork()` returns the child's PID in the parent and 0 in the child. After the
  fork both processes hold copies of the same descriptors.
- `select()` with no timeout blocks, so it replaces `accept()` as the waiting
  point. The `fd_set` must be rebuilt every loop, because `select` modifies it.
- One socket binds to one port.

## Limitations

- A TCP client that sends a lot at once can see its data come back in several
  reads; the echo does not rebuild message boundaries.
- Children are reaped by ignoring SIGCHLD, which is simple but gives no
  information about how they ended.