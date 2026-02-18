#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <time.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <fcntl.h>
#include <math.h>
#include <syscall.h>
#include <errno.h>

#include "hashmap.h"

void initialize(ServerData *server) {
    server->clients = malloc(MAX_CLIENTS * sizeof(Client));
    if (server->clients == NULL) {
        perror("eroare alocare memorie");
        exit(1);
    }
    
    for (int i = 0; i < MAX_CLIENTS; i++)
        server->clients[i].fd = -1; //clienti inactivi
    
    server->subscriptions = NULL;
}

int match(const char *pattern, const char *topic) {
    if (pattern == NULL || topic == NULL) return 0;
    if (strcmp(pattern, topic) == 0) return 1;
    
    //momentan fac doar pt cazul cu +
    char *pattern2 = malloc(strlen(pattern) + 1);
    char *topic2 = malloc(strlen(topic) + 1);
    if (pattern2 == NULL || topic2 == NULL) {
        free(pattern2);
        free(topic2);
        return 0;
    }
    
    strcpy(pattern2, pattern);
    strcpy(topic2, topic);
    
    int nr = 0;
    for (size_t i = 0; i < strlen(pattern2); i++)
        if (pattern2[i] == '/') nr++;
    nr += 2;
    
    char **matrix1 = malloc(nr * sizeof(char *));
    char **matrix2 = malloc(nr * sizeof(char *));
    
    char *tok1 = strtok(pattern2, "/");
    int i = -1;
    while (tok1 != NULL && i < nr - 1) {
        matrix1[++i] = malloc(strlen(tok1) + 1);
        strcpy(matrix1[i], tok1);
        tok1 = strtok(NULL, "/");
    }
    
    char *tok2 = strtok(topic2, "/");
    int j = -1;
    while (tok2 != NULL && j < nr - 1) {
        matrix2[++j] = malloc(strlen(tok2) + 1);
        strcpy(matrix2[j], tok2);
        tok2 = strtok(NULL, "/");
    }
    
    if (i != j) {
        free(pattern2);
        free(topic2);
        return 0;
    }
    
    int result = 1;
    for (int k = 0; k <= j; k++)
        if (strcmp(matrix1[k], "+") != 0 && strcmp(matrix1[k], matrix2[k]) != 0) {
            result = 0;
            break;
        }
    
    free(pattern2);
    free(topic2);
    
    return result;
}

Subscription *find(Subscription *subscription, const char *topic) {
    if (subscription == NULL || topic == NULL) return NULL;

    Subscription *copy = subscription;
    while (copy != NULL && strcmp(copy->topic, topic) != 0)
        copy = copy->next; //cautam topicul
    return copy;
}

bool check(ClientNode *client, const char *id) {
    if (client == NULL || id == NULL) return false;
    
    ClientNode *copy = client;
    while (copy != NULL && strcmp(copy->client_id, id) != 0)
        copy = copy->next;
    return copy != NULL;
}

void subscribe(ServerData *server, const char *topic, const char *client_id) {
    if (server == NULL || topic == NULL || client_id == NULL || strlen(topic) > 50) return;

    Subscription *subscription = find(server->subscriptions, topic); //cautare topic din subscriptions
    if (subscription == NULL) { //daca nu gasim, il cream noi
        subscription = malloc(sizeof(Subscription));
        if (subscription == NULL) return;
        
        strcpy(subscription->topic, topic);
        subscription->clients = NULL;
        
        if (server->subscriptions == NULL) {
            server->subscriptions = subscription;
            subscription->next = NULL;
        } else {
            Subscription *node = server->subscriptions;
            while (node->next != NULL) node = node->next;
            node->next = subscription;
            subscription->next = NULL;
        }
    }

    if (check(subscription->clients, client_id)) return;

    ClientNode *client = malloc(sizeof(ClientNode));
    if (client == NULL) return;
    
    strcpy(client->client_id, client_id);

    if (subscription->clients == NULL) {
        subscription->clients = client;
        client->next = NULL;
    } else {
        ClientNode *node = subscription->clients;
        while (node->next != NULL) node = node->next;
        node->next = client;
        client->next = NULL;
    }
}

void unsubscribe(ServerData *server, const char *topic, const char *client_id) {
    if (server == NULL || topic == NULL || client_id == NULL) return;
    
    Subscription *sub = find(server->subscriptions, topic);
    if (sub == NULL || sub->clients == NULL) return;
    
    ClientNode *prev = sub->clients;
    ClientNode *next = prev->next;
    
    //stergere primul element
    if (strcmp(prev->client_id, client_id) == 0) {
        sub->clients = prev->next;
        free(prev);
        return;
    }
    
    //stergere oricare altul
    while (next != NULL) {
        if (strcmp(next->client_id, client_id) == 0) {
            prev->next = next->next;
            free(next);
            return;
        }
        prev = next;
        next = next->next;
    }
}

//procesare date de tip INT
char *processInt(char *buffer, int len) {
    if (buffer == NULL || len < 56) return NULL;
    
    //extragere semn + valoare
    int sign = buffer[51];
    int value = 0;

    //copiere si conversie
    memcpy(&value, buffer + 52, 4);
    value = ntohl(value);

    char *content = NULL;
    int len_size;
    if (sign == 0) {
        len_size = snprintf(NULL, 0, "INT - %d", value) + 1;
    } else {
        len_size = snprintf(NULL, 0, "INT - -%d", value) + 1;
    }
    
    content = malloc(len_size);
    if (content == NULL) return NULL;
    
    if (sign == 0)
        snprintf(content, len_size, "INT - %d", value);
    else
        snprintf(content, len_size, "INT - -%d", value);
    
    return content;
}

char *processShort(char *buffer, int len) {
    if (buffer == NULL || len < 53) return NULL;
    
    unsigned short value = 0;
    memcpy(&value, buffer + 51, 2);
    value = ntohs(value);
    double real = value / 100.0;
    
    //calcul spatiu necesar
    int len2 = snprintf(NULL, 0, "SHORT_REAL - %f", real) + 1;
    char *content = malloc(len2);
    if (content == NULL) return NULL;
    
    //formatare rezultat
    snprintf(content, len2, "SHORT_REAL - %f", real);
    
    return content;
}

char *processFloat(char *buffer, int len) {
    if (buffer == NULL || len < 57) return NULL;
    
    int sign = buffer[51];
    int value = 0;
    memcpy(&value, buffer + 52, 4);
    value = ntohl(value);
    
    int power = buffer[56];
    
    //calculam valoarea reala
    double real = value;
    for (int i = 0; i < power; i++)
        real /= 10.0;
    
    int len2;
    if (sign == 0) {
        len2 = snprintf(NULL, 0, "FLOAT - %f", real) + 1;
    } else {
        len2 = snprintf(NULL, 0, "FLOAT - -%f", real) + 1;
    }
    
    char *content = malloc(len2);
    if (content == NULL) return NULL;
    
    if (sign == 0)
        snprintf(content, len2, "FLOAT - %f", real);
    else
        snprintf(content, len2, "FLOAT - -%f", real);
    
    return content;
}

//procesare date de tip STRING
char *processString(char *buffer, int len) {
    if (buffer == NULL) return NULL;
    
    if (len <= 51) {
        //doar prefixul daca nu avem continut
        char *content = malloc(10); //"STRING - \0"
        if (content == NULL) return NULL;
        strcpy(content, "STRING - ");
        return content;
    }
    
    int strLen = len - 51;
    int len2 = 9 + strLen + 1; //"STRING - " + continut + "\0"
    
    char *content = malloc(len2);
    if (content == NULL) return NULL;
    
    strcpy(content, "STRING - ");
    memcpy(content + 9, buffer + 51, strLen);
    content[len2 - 1] = '\0';
    
    return content;
}

//extragere topic
char *extract(char *buffer) {
    if (buffer == NULL) return NULL;
    
    char *topic;
    if (strlen(buffer) > 50) {
        topic = malloc(51);
        if (topic == NULL) return NULL;
        strncpy(topic, buffer, 50);
        topic[50] = '\0';
    } else {
        topic = malloc(strlen(buffer) + 1);
        if (topic == NULL) return NULL;
        strcpy(topic, buffer);
    }
    return topic;
}

//trimitere mesaj catre client
void send_msg(ServerData *server, char *message, char *client_id) {
    if (server == NULL || message == NULL || client_id == NULL) return;
    
    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (server->clients[i].fd >= 0 && strcmp(server->clients[i].id, client_id) == 0) {
            send(server->clients[i].fd, message, strlen(message), 0);
            usleep(10000);
            break;
        }
    }
}

//procesare mesaj udp
void udp_msg(ServerData *server, char *buffer, int len, struct sockaddr_in *addr) {
    if (server == NULL || buffer == NULL || addr == NULL || len < 51) return;
    
    //extragere topic din primii 50 bytes
    char *topic = extract(buffer);
    if (topic == NULL) return;
    
    //determinare tip de date din byte-ul 50
    if (len <= 50) {
        free(topic);
        return;
    }
    int type = (int)buffer[50];
    
    char *content = NULL;
    switch (type) {
        case TYPE_INT:
            content = processInt(buffer, len);
            break;
        case TYPE_SHORT_REAL:
            content = processShort(buffer, len);
            break;
        case TYPE_FLOAT:
            content = processFloat(buffer, len);
            break;
        case TYPE_STRING:
            content = processString(buffer, len);
            break;
        default:
            content = malloc(20);
            if (content == NULL) {
                free(topic);
                return;
            }
            strcpy(content, "tip nedefinit");
            break;
    }
    
    if (content == NULL) {
        free(topic);
        return;
    }
    
    //constructie mesaj final (topic - content)
    int msgLen = strlen(topic) + 3 + strlen(content) + 1;
    char *message = malloc(msgLen);
    if (message == NULL) {
        free(topic);
        free(content);
        return;
    }
    
    snprintf(message, msgLen, "%s - %s", topic, content);
    
    //trimitere catre toti clientii abonati la acest topic
    Subscription *current = server->subscriptions;
    while (current != NULL) {
        if (match(current->topic, topic)) {
            ClientNode *client = current->clients;
            while (client != NULL) {
                send_msg(server, message, client->client_id);
                client = client->next;
            }
        }
        current = current->next;
    }
    
    free(topic);
    free(content);
    free(message);
}

bool add_client(ServerData *server, int fd, char *id) {
    if (server == NULL || id == NULL || strlen(id) > 10) return false;

    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (server->clients[i].fd >= 0 && strcmp(server->clients[i].id, id) == 0)
            return false; //clientul este conectat
        else if (server->clients[i].fd == -1 && strcmp(server->clients[i].id, id) == 0) {
            server->clients[i].fd = fd;
            return true;
        }
    }

    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (server->clients[i].fd == -1) {
            server->clients[i].fd = fd;
            strcpy(server->clients[i].id, id);
            return true; //adaugare client nou
        }
    }
    
    return false;
}

void remove_client(ServerData *server, int fd) {
    if (server == NULL) return;
    
    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (server->clients[i].fd == fd) {
            close(server->clients[i].fd);
            server->clients[i].fd = -1; //inactiv
            printf("Client %s disconnected.\n", server->clients[i].id);
            break;
        }
    }
}

char *get_id(ServerData *server, int fd) {
    if (server == NULL) return NULL;
    for (int i = 0; i < MAX_CLIENTS; i++)
        if (server->clients[i].fd == fd)
            return server->clients[i].id;
    return NULL;
}

void tcp_subscribe(ServerData *server, int fd, char *id, char *buffer) {
    if (server == NULL || id == NULL || buffer == NULL || strlen(buffer) <= 10) return;
    
    char *topic = buffer + 10; //subscribe + '\0'
    char *copy = malloc(strlen(topic) + 1);
    if (copy == NULL) return;
    
    strcpy(copy, topic);
    char *newline = strchr(copy, '\n'); //daca topicul se termina cu '\n' il eliminam(punem '\0' in locul lui '\n')
    if (newline) *newline = '\0';
    
    subscribe(server, copy, id);
    
    int len = strlen("Subscribed to topic ")+ strlen(copy);
    char *response = malloc(len + 1);
    if (response == NULL) {
        free(copy);
        return;
    }
    
    snprintf(response, len + 1, "Subscribed to topic %s", copy);
    send(fd, response, strlen(response), 0);
    
    free(copy);
    free(response);
}

void tcp_unsubscribe(ServerData *server, int fd, char *id, char *buffer) {
    if (server == NULL || id == NULL || buffer == NULL || strlen(buffer) <= 12) return;
    
    char *topic = buffer + 12; //unsubscribe + '\0'
    char *copy = malloc(strlen(topic) + 1);
    if (copy == NULL) return;
    
    strcpy(copy, topic);
    char *newline = strchr(copy, '\n'); //la fel, eliminam '\n' daca contine asta topicul
    if (newline) *newline = '\0';
    
    unsubscribe(server, copy, id);
    
    int len = strlen("Unsubscribed from topic ") + strlen(copy);
    char *response = malloc(len + 1);
    if (response == NULL) {
        free(copy);
        return;
    }
    
    snprintf(response, len + 1, "Unsubscribed from topic %s", copy);
    send(fd, response, strlen(response), 0);
    
    free(copy);
    free(response);
}

void tcp_message(ServerData *server, int fd, char *buffer) {
    if(server == NULL || buffer == NULL) return;
    char *id = get_id(server, fd);
    if (id == NULL) return;
    
    if (strncmp(buffer, "exit", 4) == 0) {
        remove_client(server, fd);
    } else if (strncmp(buffer, "subscribe", 9) == 0) {
        tcp_subscribe(server, fd, id, buffer);
    } else if (strncmp(buffer, "unsubscribe", 11) == 0) {
        tcp_unsubscribe(server, fd, id, buffer);
    }
}

//eliberare memorie 
void free_memory(ServerData *server, int tcp, int udp) {
    if (server == NULL) return;
   
    for (int i = 0; i < MAX_CLIENTS; i++)
       if (server->clients[i].fd >= 0)
           close(server->clients[i].fd);
   
    free(server->clients);
    
    //eliberare memorie
    Subscription *subs = server->subscriptions;
    while (subs != NULL) {
        ClientNode *clients = subs->clients;
        while (clients != NULL) {
           ClientNode *temp = clients;
           clients = clients->next;
           free(temp);
       }
        Subscription *temp = subs;
        subs = subs->next;
        free(temp);
    }
    
    //inchidere socket uri
    close(tcp);
    close(udp);
}

//creare socket tcp
int create_tcp() {
    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0)
        perror("eroare socket TCP");
    return sock;
}

//creare socket udp
int create_udp() {
    int sock = socket(AF_INET, SOCK_DGRAM, 0);
    if (sock < 0)
        perror("eroare socket UDP");
    return sock;
}

//configurare optiuni socket
int set_options(int sock) {
    int aux = 1;
    int rezultat;
    
    rezultat = setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, &aux, sizeof(int));
    if (rezultat < 0) {
        perror("SO_REUSEADDR eroare");
        return -1;
    }
    
    rezultat = setsockopt(sock, IPPROTO_TCP, TCP_NODELAY, &aux, sizeof(int));
    if (rezultat < 0) {
        perror("TCP_NODELAY eroare");
        return -1;
    }
    
    return 0;
}

//configurare adresa server
void setup(struct sockaddr_in *addr, int port) {
    if (addr == NULL) return;
    
    memset(addr, 0, sizeof(struct sockaddr_in));
    addr->sin_family = AF_INET;
    addr->sin_addr.s_addr = INADDR_ANY;
    addr->sin_port = htons(port);
}

//bind socket la adresa
int bind_sock(int sock, struct sockaddr_in *addr) {
    if (addr == NULL) return -1;
    
    int result = bind(sock, (struct sockaddr *)addr, sizeof(*addr));
    if (result < 0) {
        perror("eroare socket");
        return -1;
    }
    return 0;
}

//initializare poll
int init_poll(struct pollfd *fds, int tcp, int udp) {
    if (fds == NULL) return 0;
    
    //adauga stdin
    fds[0].fd = STDIN_FILENO;
    fds[0].events = POLLIN;
    //adauga socket tcp
    fds[1].fd = tcp;
    fds[1].events = POLLIN;
    fds[2].fd = udp;
    fds[2].events = POLLIN;
    
    return 3;
}

//procesare eveniment stdin
void process_stdin(char *buffer, int udp, int tcp, ServerData *server) {
    if (buffer == NULL || server == NULL) return;
    
    memset(buffer, 0, BUFFER_SIZE);
    if (fgets(buffer, BUFFER_SIZE, stdin) == NULL)
        return;
    
    int lungime = strlen(buffer);
    if (buffer[lungime - 1] == '\n')
        buffer[lungime - 1] = '\0';
    
    if (strcmp(buffer, "exit") == 0) {
        free_memory(server, tcp, udp);
        exit(0);
    }
}

//procesare conexiune noua tcp
int process_connection(char *buffer, struct pollfd *fds, int tcp, ServerData *server, int n) {
    if (buffer == NULL || server == NULL || fds == NULL || n >= MAX_CLIENTS + 3) return n;
    
    struct sockaddr_in addr;
    socklen_t addrlen = sizeof(addr);
    int aux = 1;
    
    int fd = accept(tcp, (struct sockaddr *)&addr, &addrlen);
    if (fd < 0) {
        perror("accept eroare");
        return n;
    }
    
    //setare tcp_nodelay pentru client
    int rezultat = setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &aux, sizeof(int));
    if (rezultat < 0) {
        perror("TCP_NODELAY eroare");
        close(fd);
        return n;
    }
    
    //primire id client
    memset(buffer, 0, BUFFER_SIZE);
    int bytes = recv(fd, buffer, BUFFER_SIZE-1, 0);
    if (bytes <= 0) {
        close(fd);
        return n;
    }
    
    buffer[bytes] = '\0';
    
    //adaugare client
    if (add_client(server, fd, buffer)) {
        //adaugare client_fd la poll
        fds[n].fd = fd;
        fds[n].events = POLLIN;
        n++;
        
        printf("New client %s connected from %s:%d\n", 
               buffer, inet_ntoa(addr.sin_addr), ntohs(addr.sin_port));
    } else {
        printf("Client %s already connected.\n", buffer);
        close(fd);
    }
    
    return n;
}

//procesare date udp
void process_udp(int udp, char *buffer, ServerData *server) {
    if (buffer == NULL || server == NULL) return;
    
    struct sockaddr_in addr;
    socklen_t addrlen = sizeof(addr);
    
    memset(buffer, 0, BUFFER_SIZE);
    int bytes = recvfrom(udp, buffer, BUFFER_SIZE, 0, (struct sockaddr *)&addr, &addrlen);
    
    if (bytes > 0)
        udp_msg(server, buffer, bytes, &addr);
}

//procesare date client tcp
int process_client(int i, struct pollfd *fds, char *buffer, ServerData *server, int n) {
    if (buffer == NULL || server == NULL || fds == NULL || i < 0 || i >= n) return n;
    
    memset(buffer, 0, BUFFER_SIZE);
    int bytes = recv(fds[i].fd, buffer, BUFFER_SIZE-1, 0);
    
    if (bytes <= 0) {
        //client deconectat
        remove_client(server, fds[i].fd);
        
        //eliminare client din poll_fds
        if (i < n - 1)
            fds[i] = fds[n - 1];
        n--;
        return n;
    } else {
        buffer[bytes] = '\0';
        tcp_message(server, fds[i].fd, buffer);
    }
    
    return n;
}

int main(int argc, char *argv[]) {
    //verificare argumente
    if (argc != 2) {
        perror("eroare argumente");
        exit(1);
    }
    
    //dezactivare buffering
    setvbuf(stdout, NULL, _IONBF, BUFSIZ);
    
    int port = atoi(argv[1]);
    if (port <= 0 || port > 65535) {
        perror("eroare port");
        exit(1);
    }
    
    //initializare date server
    ServerData server;
    initialize(&server);
    
    //creare socket tcp
    int tcp = create_tcp();
    if (tcp < 0) {
        free(server.clients);
        exit(1);
    }
    
    //creare socket udp
    int udp = create_udp();
    if (udp < 0) {
        close(tcp);
        free(server.clients);
        exit(1);
    }
    
    //setare optiuni socket
    if (set_options(tcp) < 0) {
        free_memory(&server, tcp, udp);
        exit(1);
    }
    
    //configurare adresa server
    struct sockaddr_in addr;
    setup(&addr, port);
    
    //bind socket tcp
    if (bind_sock(tcp, &addr) < 0) {
        free_memory(&server, tcp, udp);
        exit(1);
    }
    if (bind_sock(udp, &addr) < 0) {
        free_memory(&server, tcp, udp);
        exit(1);
    }
    
    //setare listen tcp
    if (listen(tcp, MAX_CLIENTS) < 0) {
        perror("tcp listen fail");
        free_memory(&server, tcp, udp);
        exit(1);
    }
    
    //configurare poll
    struct pollfd fds[MAX_CLIENTS + 3]; //stdin + TCP sock + UDP sock + clients
    int n = init_poll(fds, tcp, udp);
    
    char buffer[BUFFER_SIZE];
    
    int rulare = 1;
    while (rulare == 1) {
        //asteptare evenimente I/O
        int count = poll(fds, n, -1);
        if (count < 0) {
            perror("eroare poll");
            free_memory(&server, tcp, udp);
            exit(1);
        }
        
        //procesare evenimente
        for (int i = 0; i < n; i++) {
            if ((fds[i].revents & POLLIN) == 0)
                continue;
            
            //verificare stdin pentru exit
            if (fds[i].fd == STDIN_FILENO)
                process_stdin(buffer, udp, tcp, &server);
            //verificare socket tcp pentru conexiuni noi
            else if (fds[i].fd == tcp)
                n = process_connection(buffer, fds, tcp, &server, n);
            else if (fds[i].fd == udp)
                process_udp(udp, buffer, &server);
            //verificare socket-uri clienti pentru mesaje
            else {
                int n2 = process_client(i, fds, buffer, &server, n);
                if (n2 < n) {
                    n = n2;
                    i--;
                }
            }
        }
    }
    return 0;
}