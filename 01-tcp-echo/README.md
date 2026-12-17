# 01: TCP echo

## Goal

Learn the sockets API with the smallest useful program: a client sends a text
message, the server prints it and answers, and the client prints the answer.

## The problem it solves

A TCP connection needs both sides to agree on an address and a port, and the
server has to wait for clients while the client takes the initiative. This
program shows that sequence end to end.

## How it works

Server (`server.c`):
1. `socket()` creates a TCP socket. `SO_REUSEADDR` lets me restart the server
   right after killing it without waiting for the OS to free the port.
2. `bind()` attaches it to `INADDR_ANY:20000`, meaning all local interfaces.
3. `listen()` marks it as a passive socket.
4. In an infinite loop, `accept()` blocks until a client connects. It returns
   a **new** descriptor for that conversation; the listening socket stays open.
5. It `read()`s the message, `write()`s a reply, and closes the client socket.

Client (`client.c`):
1. It creates a socket and fills in the server's address.
2. `connect()` opens the connection, `write()` sends "Bonjour", and `read()`
   gets the reply.
3. `getsockname()` shows which local port the OS assigned to the client.

## Run

    ./build/tcp_echo_server
    ./build/tcp_echo_client [server_ip]     # default 127.0.0.1

## Limitations

- The port (20000) is hardcoded.
- The server handles one client at a time. Folder 02 fixes this.

## Things I learned here

- Descriptors 0, 1 and 2 are stdin, stdout and stderr, so the first socket is
  descriptor 3 and the one from `accept()` is 4.
- `INADDR_ANY` is 0 (0.0.0.0) and `INADDR_LOOPBACK` is 127.0.0.1. Listening on
  `ANY` accepts connections on every interface.
- Multi-byte fields must go through `htons`/`htonl`, because the network uses
  big-endian order. `inet_aton` already returns network order.
- TCP is a byte stream, not a message stream: one `write` of 20 bytes can
  arrive as several smaller `read`s.