CC     := gcc
CFLAGS := -Wall -Wextra -g
BUILD  := build

TARGETS := $(BUILD)/tcp_echo_server $(BUILD)/tcp_echo_client \
           $(BUILD)/mux_server $(BUILD)/mux_client_tcp $(BUILD)/mux_client_udp \
           $(BUILD)/udp_server $(BUILD)/udp_client

all: $(TARGETS)

$(BUILD)/tcp_echo_server: 01-tcp-echo/server.c
$(BUILD)/tcp_echo_client: 01-tcp-echo/client.c
$(BUILD)/mux_server:      02-multiplexed-server/server.c
$(BUILD)/mux_client_tcp:  02-multiplexed-server/client_tcp.c
$(BUILD)/mux_client_udp:  02-multiplexed-server/client_udp.c
$(BUILD)/udp_server:      03-udp-file-transfer/server.c 03-udp-file-transfer/common.h
$(BUILD)/udp_client:      03-udp-file-transfer/client.c 03-udp-file-transfer/common.h

$(BUILD)/%:
    @mkdir -p $(BUILD)
    $(CC) $(CFLAGS) $< -o $@

clean:
    rm -rf $(BUILD)

.PHONY: all clean