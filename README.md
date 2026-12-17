# Sockets in C: from a TCP echo to reliable transfer over UDP

A learning project in which I build up network programming in C, one step at
a time. I wanted to understand what the transport layer does when the sockets
API is all you have. The project goes from a minimal TCP echo server to a
UDP file transfer that does its own sequencing and acknowledgements.

## Why

TCP gives you reliable, ordered delivery for free. UDP gives you nothing. To
see what TCP does for you, I first used the sockets API as a TCP user. Then I
tried to rebuild some of that behaviour on top of UDP: connection setup,
sequence numbers, ACKs and timeouts.

## Contents

| Folder | What it does | Concepts |
|---|---|---|
| [`01-tcp-echo`](01-tcp-echo/README.md) | TCP client and server; the server answers each message | `socket`, `bind`, `listen`, `accept`, `connect`, byte order |
| [`02-multiplexed-server`](02-multiplexed-server/README.md) | One server handling TCP and UDP clients at once, with a process per TCP client | `select`, `fork`, TCP vs UDP |
| [`03-udp-file-transfer`](03-udp-file-transfer/README.md) | File transfer over UDP: handshake, segmentation, per-segment ACK | custom protocol, timeouts, stop-and-wait |
| [`experiments`](experiments/) | Code I tried and set aside | |
| [`notes`](notes/) | What I learned along the way | |

## Build and run

    make                       # builds everything into build/
    ./build/tcp_echo_server    # see each folder's README for the arguments

Tested on Linux with gcc.

## Status

All three steps run. Folder 03 transfers a file over UDP with stop-and-wait,
retransmission on timeout and an adaptive timeout. It does **not** have
congestion control yet; the plan is in its README.