#include "hotel.h"
volatile sig_atomic_t stop_requested = 0;
void handle_signal(int number){ stop_requested = number; }
int prepare_program(void){
    setvbuf(stdout, NULL, _IOLBF, 0);
    struct sigaction action = {0};
    action.sa_handler = handle_signal;
    sigemptyset(&action.sa_mask);
    if(sigaction(SIGINT, &action, NULL) == -1 || sigaction(SIGTERM, &action, NULL) == -1){
        perror("sigaction"); return 0;
    }
    return 1;
}
int parse_int(const char *text, int min, int max, int *value){
    char *end;
    long number = strtol(text, &end, 10);
    if(end == text || *end != '\0' || number < min || number > max){
        fprintf(stderr, "Ошибка: нужно целое число от %d до %d.\n", min, max); return 0;
    }
    *value = (int)number; return 1;
}
int read_int(const char *text, int min, int max, int *value){
    char line[128];
    if(stop_requested) return 0;
    printf("%s", text);
    if(scanf("%127s", line) != 1){ fprintf(stderr, "Ошибка чтения.\n"); return 0; }
    int next = getchar();
    if(next != EOF && !isspace((unsigned char)next)){
        fprintf(stderr, "Ошибка: слишком длинное число.\n"); return 0;
    }
    return parse_int(line, min, max, value) && !stop_requested;
}
double current_seconds(void){
    struct timespec now;
    if(clock_gettime(CLOCK_MONOTONIC, &now) == -1){ perror("clock_gettime"); exit(1); }
    return now.tv_sec + now.tv_nsec / 1000000000.0;
}
int make_address(const char *ip, const char *port, struct sockaddr_in *address){
    int number;
    if(!parse_int(port, 1, 65535, &number)) return 0;
    memset(address, 0, sizeof(*address));
    address->sin_family = AF_INET;
    address->sin_port = htons((uint16_t)number);
    if(inet_pton(AF_INET, ip, &address->sin_addr) != 1){
        fprintf(stderr, "Ошибка: нужен IPv4-адрес.\n"); return 0;
    }
    return 1;
}
int connect_server(struct sockaddr_in *address){
    if(address->sin_addr.s_addr == htonl(INADDR_ANY)){
        fprintf(stderr, "Укажите адрес сервера, а не 0.0.0.0.\n"); return -1;
    }
    int fd = socket(AF_INET, SOCK_DGRAM, 0);
    if(fd == -1 || connect(fd, (struct sockaddr *)address, sizeof(*address)) == -1){
        perror("UDP socket/connect"); if(fd != -1) close(fd); return -1;
    }
    return fd;
}
void encode_message(unsigned char data[MESSAGE_SIZE], struct Message message){
    uint32_t fields[4] = {htonl(message.type), htonl(message.day), htonl(message.value), htonl(message.extra)};
    memcpy(data, fields, MESSAGE_SIZE);
}
struct Message decode_message(const unsigned char data[MESSAGE_SIZE]){
    uint32_t fields[4]; memcpy(fields, data, MESSAGE_SIZE);
    return (struct Message){ntohl(fields[0]), ntohl(fields[1]), ntohl(fields[2]), ntohl(fields[3])};
}
int send_message(int fd, struct Message message){
    unsigned char data[MESSAGE_SIZE]; encode_message(data, message);
    if(send(fd, data, MESSAGE_SIZE, 0) == MESSAGE_SIZE) return 1;
    perror("send"); return 0;
}
int receive_message(int fd, struct Message *message){
    struct pollfd event = {fd, POLLIN, 0};
    double deadline = current_seconds() + 30;
    while(!stop_requested && current_seconds() < deadline){
        int ready = poll(&event, 1, 1000);
        if(ready > 0){
            unsigned char data[MESSAGE_SIZE];
            ssize_t count = recv(fd, data, sizeof(data), 0);
            if(count == MESSAGE_SIZE){ *message = decode_message(data); return 1; }
            if(count < 0 && errno == ECONNREFUSED){ fprintf(stderr, "Сервер недоступен.\n"); return 0; }
        }
        else if(ready < 0 && errno != EINTR){ perror("poll"); return 0; }
    }
    if(!stop_requested)
        fprintf(stderr, "Сервер не отвечает.\n");
    return 0;
}
