# Notes: sockets basics

**What is the value of the descriptor returned by `socket()`?**
3. A socket is a file descriptor, and 0, 1 and 2 are taken by stdin, stdout and
   stderr.

**What are `INADDR_ANY` and `INADDR_LOOPBACK`?**
- `INADDR_ANY` = 0, i.e. 0.0.0.0, meaning every interface.
- `INADDR_LOOPBACK` = 2130706433, i.e. 127.0.0.1 (localhost).

**Why `INADDR_ANY` and not a specific IP?**
The server accepts connections on every interface, so it works whatever the
machine's addresses are.

**Do I need `htonl()` with `INADDR_ANY`?**
Yes. It is a habit that is correct on any machine, whatever its endianness.

**Is `inet_aton()` combined with `htonl()`?**
No. It returns 1 on success and 0 on error, and writes the address already in
network order.

**Two ways to write an infinite loop:** `while (1)` and `for (;;)`.

**What does `accept()` return?**
A new descriptor (4 in my case) dedicated to that client. The listening socket
(3) keeps listening.

**What are the client's address and port on the server side?**
127.0.0.1 and an ephemeral port (39570 in my run), converted with
`inet_ntoa()` and `ntohs()`.

**Gotcha:** TCP is a stream, so one `write` can arrive as several `read`s.