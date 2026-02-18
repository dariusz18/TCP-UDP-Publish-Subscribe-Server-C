#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <stdbool.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <errno.h>

#include "hashmap.h"

//procesare comenzi
bool command(int sock, char *buffer) {
    if (buffer == NULL || sock < 0) return false;
    
    //eliminare newline
    if (buffer[strlen(buffer) - 1] == '\n')
        buffer[strlen(buffer) - 1] = '\0';
    
    //comanda exit
    if (strncmp(buffer, "exit", 4) == 0) {
        send(sock, buffer, strlen(buffer), 0);
        return true;
    }
    //comanda subscribe
    else if (strncmp(buffer, "subscribe", 9) == 0) {
        char *topic = buffer + 10;
        
        if (*topic == '\0') {
            fprintf(stderr, "problema topic");
            return false;
        }
        
        send(sock, buffer, strlen(buffer), 0);
    }
    //comanda unsubscribe
    else if (strncmp(buffer, "unsubscribe", 11) == 0) {
        char *topic = buffer + 12;
        
        if (*topic == '\0') {
            fprintf(stderr, "problema topic");
            return false;
        }
        
        send(sock, buffer, strlen(buffer), 0);
    }
    else {
        fprintf(stderr, "comanda necunoscuta");
    }
    
    return false;
}

//procesare mesaje server
bool process_message(int sock, char *buffer) {
    if (buffer == NULL || sock < 0) return false;
    
    int bytes = recv(sock, buffer, BUFFER_SIZE - 1, 0);
    
    if (bytes < 0) {
        perror("eroare recv");
        return false;
    }
    
    if (bytes == 0) {
        fprintf(stderr, "server deconectat");
        return true;
    }
    
    buffer[bytes] = '\0';
    printf("%s\n", buffer);
    
    return false;
}

//creare socket
int create_socket() {
    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) {
        perror("eroare socket");
        exit(1);
    }
    return sock;
}

//dezactivare algoritm nagle
void dezactivare(int sock) {
    int opt = 1;
    int rezultat;
    rezultat = setsockopt(sock, IPPROTO_TCP, TCP_NODELAY, &opt, sizeof(opt));
    if (rezultat < 0) {
        perror("eroare TCP_NODELAY");
        close(sock);
        exit(1);
    }
}

//configurare adresa server
void setup(struct sockaddr_in *addr, char *ip, int port) {
    if (addr == NULL || ip == NULL || port <= 0 || port > 65535) return;
    
    memset(addr, 0, sizeof(struct sockaddr_in));
    addr->sin_family = AF_INET;
    addr->sin_port = htons(port);
    
    if (inet_aton(ip, &addr->sin_addr) == 0) {
        perror("eroare ip");
        exit(1);
    }
}

//conectare la server
void connect_server(int sock, struct sockaddr_in *addr) {
    if (connect(sock, (struct sockaddr *)addr, sizeof(struct sockaddr_in)) < 0) {
        perror("eroare connect");
        close(sock);
        exit(1);
    }
}

//trimitere id client
void send_id(int sock, char *id) {
    if (send(sock, id, strlen(id), 0) < 0) {
        perror("eroare send id");
        close(sock);
        exit(1);
    }
}

//configurare poll
void init_poll(struct pollfd *fds, int sock) {
    if (fds == NULL || sock < 0) return;
    
    //stdin pentru comenzi
    fds[0].fd = STDIN_FILENO;
    fds[0].events = POLLIN;
    
    //socket pentru mesaje server
    fds[1].fd = sock;
    fds[1].events = POLLIN;
}

//bucla principala
void loop(int sock) {
    if (sock < 0) return;
    
    struct pollfd fds[2];
    char buffer[BUFFER_SIZE];
    
    init_poll(fds, sock);
    
    while (1) {
        int pol = poll(fds, 2, -1);
        if (pol < 0) {
            perror("eroare poll");
            break;
        }
        
        //verificare stdin
        if (fds[0].revents & POLLIN) {
            memset(buffer, 0, BUFFER_SIZE);
            if (fgets(buffer, BUFFER_SIZE, stdin) == NULL)
                continue;
            
            if (command(sock, buffer))
                break;
        }
        
        //verificare socket
        if (fds[1].revents & POLLIN) {
            memset(buffer, 0, BUFFER_SIZE);
            
            if (process_message(sock, buffer))
                break;
        }
    }
}

int main(int argc, char *argv[]) {
    //verificare argumente
    if (argc != 4) {
        perror("eroare argumente");
        exit(1);
    }
    setvbuf(stdout, NULL, _IONBF, BUFSIZ);
    
    char *id = argv[1];
    char *ip = argv[2];
    int port = atoi(argv[3]);
    
    if (port <= 0 || port > 65535) {
        perror("port invalid");
        exit(1);
    }
    
    //initializare conexiune
    int sock = create_socket();
    struct sockaddr_in addr;
    
    dezactivare(sock);
    setup(&addr, ip, port);
    connect_server(sock, &addr);
    
    if (strlen(id) > 10) {
        close(sock);
        exit(1);
    }
    
    send_id(sock, id);
    loop(sock);
    close(sock);
    
    return 0;
}