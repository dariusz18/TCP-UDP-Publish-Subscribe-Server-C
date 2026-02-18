#ifndef HASHMAP_H
#define HASHMAP_H

#include <stdint.h>
#include <string.h>
#include <stdlib.h>

#define TYPE_INT 0
#define TYPE_SHORT_REAL 1
#define TYPE_FLOAT 2
#define TYPE_STRING 3

#define BUFFER_SIZE 1551
#define MAX_CLIENTS 500

typedef struct Client {
    int fd; //descriptor socket
    char id[11]; //id client
} Client;

typedef struct ClientNode {
    char client_id[11];
    struct ClientNode* next;
} ClientNode;

typedef struct Subscription {
    char topic[51];
    ClientNode* clients;
    struct Subscription* next;
} Subscription;

typedef struct ServerData {
    Client* clients;
    Subscription* subscriptions;
} ServerData;

#endif // HASHMAP_H
