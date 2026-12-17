/* congestion_control.h */
#ifndef CONGESTION_CONTROL_H
#define CONGESTION_CONTROL_H

#include <netinet/in.h>

/* Server side of the handshake on `sock`. Fills `client_addr` with the client's address. */
int three_way_handshake(int sock, struct sockaddr_in *client_addr);

#endif