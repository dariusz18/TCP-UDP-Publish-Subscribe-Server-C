# TCP/UDP Publish-Subscribe Messaging System in C

A **publish-subscribe messaging system** implemented in C, where a central server bridges UDP publishers and TCP subscribers. The server manages client connections, topic subscriptions, and real-time message redistribution using `poll`-based I/O multiplexing. Developed as a Computer Networks course assignment.

## Overview

UDP clients publish packets to named topics. TCP subscriber clients connect to the server and receive messages only for topics they have subscribed to. The server runs as a single-threaded event loop using `poll`, handling stdin, the TCP listener, the UDP socket, and all connected TCP clients simultaneously.

## Architecture

```
[UDP publisher] ──────────────────────────────┐
                                               ▼
                                    [server (poll loop)]
                                         |        |
                    ┌────────────────────┘        └──────────────────┐
                    ▼                                                 ▼
         [TCP subscriber A]                              [TCP subscriber B]
         subscribed: "sport", "vreme"                   subscribed: "stiri"
```

## Data Structures

Subscriptions and clients are managed with linked lists (defined in `hashmap.h`):

```
ServerData
    ├── clients[]         (fixed array of up to 500 Client structs, fd=-1 if inactive)
    └── subscriptions     (linked list of Subscription nodes)
                              └── each Subscription → linked list of ClientNode subscribers
```

This forms a two-level linked structure: one list of topics, each with a list of subscribed client IDs.

## Components

### `server.c` — Main Server

Initializes TCP and UDP sockets bound to the same port, sets `SO_REUSEADDR` and `TCP_NODELAY`, then enters the `poll` event loop. Event handling is split into focused functions:

| Function | Description |
|---|---|
| `process_stdin()` | Handles `exit` command from server operator |
| `process_connection()` | Accepts new TCP clients, reads their ID, rejects duplicates |
| `process_udp()` | Receives a UDP datagram and routes it to `udp_msg()` |
| `process_client()` | Receives a TCP message and dispatches to `tcp_message()` |
| `udp_msg()` | Parses packet type, formats content, finds matching subscriptions via `match()`, forwards to subscribers |
| `tcp_subscribe()` / `tcp_unsubscribe()` | Adds/removes a client from a topic's subscriber list and sends confirmation |
| `add_client()` / `remove_client()` | Manages the client array; supports reconnection by reusing a previously seen client ID |
| `match()` | Wildcard topic matching — supports `+` as a single-level wildcard (e.g. `sensors/+/temp`) |

### `subscriber.c` — TCP Client

Connects to the server, sends its client ID, then uses a two-entry `poll` loop to simultaneously read stdin commands and server messages. Supported commands: `subscribe <topic>`, `unsubscribe <topic>`, `exit`.

## UDP Packet Format

| Bytes | Content |
|---|---|
| 0–49 | Topic name (up to 50 chars) |
| 50 | Data type: `0`=INT, `1`=SHORT_REAL, `2`=FLOAT, `3`=STRING |
| 51+ | Payload (format depends on type) |

### Data Type Encoding

- **INT**: 1 byte sign + 4 bytes big-endian integer → `"INT - [-]value"`
- **SHORT_REAL**: 2 bytes big-endian unsigned short ÷ 100 → `"SHORT_REAL - value"`
- **FLOAT**: 1 byte sign + 4 bytes big-endian integer + 1 byte decimal exponent → `"FLOAT - [-]value"`
- **STRING**: raw bytes from offset 51 → `"STRING - content"`

## Message Format (TCP → Subscriber)

```
<topic> - <TYPE> - <value>
```

Example:
```
sensors/temperature - INT - 23
home/+/humidity - FLOAT - 45.200000
```

## Building & Running

```bash
make

# Start server on port 12345
./server 12345

# Connect a subscriber
./subscriber <client_id> <server_ip> <port>
```

## Notes

- Wildcard support is limited to `+` (single-level). `*` (multi-level) is not implemented.
- The server supports up to 500 simultaneous TCP clients.
- `TCP_NODELAY` is enabled on all TCP sockets to reduce latency.
- Client reconnection is supported: a known client ID with `fd = -1` is reactivated on reconnect.
# TCP-UDP-Publish-Subscribe-Server-C
