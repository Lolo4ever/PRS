# 03: File transfer over UDP

## Goal

Move a file from a server to a client over UDP and get it there complete and in
order, by adding the pieces TCP normally provides.

## The problem it solves

UDP datagrams can be lost, duplicated or reordered, and the sender never finds
out. To transfer a file reliably I need:

1. **A connection setup**, so both sides agree on who talks to whom.
2. **Segmentation with sequence numbers**, so the receiver can put the pieces
   back in order.
3. **Acknowledgements and timeouts**, so the sender knows what arrived.
4. Eventually, **congestion control**, so the sender doesn't flood the network.

## Protocol

    Client                          Server
      | ----- "SYN:6667" ---------> |   port 6666
      | <---- "SYN-ACK:6667" ------ |
      | ----- "ACK:" -------------> |
      | ----- "test" -------------> |   port 6667 (dedicated data port)
      | <---- segment 1 ----------- |
      | ----- "ACK_00000001" -----> |
      | <---- segment 2 ----------- |   ... one segment at a time

- **Segment:** 8-digit ASCII sequence number followed by up to 1016 bytes of
  data, 1024 bytes in total.
- **ACK:** `ACK_` followed by the 8-digit sequence number (12 bytes).
- The data goes over a second socket (port 6667), so the handshake port stays
  free for the next client.

## How it works

- `common.h`: protocol constants and the helpers both sides share.
- `server.c`: handshake, then for each segment: send, wait for its ACK, resend
  on timeout. The timeout is estimated from measured round trips (SRTT and
  RTTVAR, as in TCP), doubles after each loss, and ignores samples from
  retransmitted segments (Karn's rule). After 15 failed retransmissions of one
  segment, it gives up.
- `client.c`: handshake, then ACKs every segment. A duplicate (the server did
  not get our ACK) is acknowledged again but written only once. The client
  stays 1.5 s after the end marker in case the last ACK was lost.

## Run

    make
    ./build/udp_server 03-udp-file-transfer/sample/input.pdf
    ./build/udp_client 127.0.0.1 build/received.pdf       # another terminal
    cmp 03-udp-file-transfer/sample/input.pdf build/received.pdf && echo identical

### Testing with packet loss (Linux, on loopback)

    sudo tc qdisc add dev lo root netem loss 10%
    # run the transfer again, then:
    sudo tc qdisc del dev lo root

The server prints each timeout and the total retransmissions at the end.

## Status

Step 1 of the plan is done, and step 2 came with it. The transfer is **reliable**
but still **stop-and-wait**: one segment in flight, so throughput is about one
segment per round trip.

Known limitations:
- One client per run; the server exits after one transfer.
- If the very last ACK is lost *and* the retransmitted end marker also gets lost,
  the client has left and the server gives up after its retries.
- A file is limited to 99,999,999 segments (8-digit header).
- No checksum beyond UDP's own.

## Plan

1. ~~Retransmit on timeout and use a sensible timeout.~~ Done
2. ~~Mark the end of the file.~~ Done (empty segment)
3. A sliding window with cumulative ACKs, to keep the link full.
4. Congestion control: slow start, congestion avoidance, fast retransmit.
5. Serve several clients.