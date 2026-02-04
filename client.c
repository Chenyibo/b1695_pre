#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <pthread.h>
#include <getopt.h>

#define BUFFER_SIZE 1024
#define DEFAULT_PORT 8888
#define DEFAULT_THREADS 1

typedef struct {
    int port;
    int num_threads;
} client_config_t;

void *client_thread(void *arg);
void CheckFlags(int argc, char **argv, client_config_t *config);
void interactive_client(int port);

int main(int argc, char *argv[]) {
    client_config_t config = {DEFAULT_PORT, DEFAULT_THREADS};
    CheckFlags(argc, argv, &config);
    
    printf("Starting client connecting to port %d with %d threads\n", config.port, config.num_threads);
    
    if (config.num_threads == 1) {
        interactive_client(config.port);
    } else {
        pthread_t *threads = malloc(config.num_threads * sizeof(pthread_t));
        int *thread_ids = malloc(config.num_threads * sizeof(int));
        
        for (int i = 0; i < config.num_threads; i++) {
            thread_ids[i] = i;
            if (pthread_create(&threads[i], NULL, client_thread, &config.port) != 0) {
                perror("Failed to create thread");
                exit(1);
            }
        }
        
        for (int i = 0; i < config.num_threads; i++) {
            pthread_join(threads[i], NULL);
        }
        
        free(threads);
        free(thread_ids);
    }
    
    return 0;
}

void interactive_client(int port) {
    int sock = 0;
    struct sockaddr_in serv_addr;
    char buffer[BUFFER_SIZE] = {0};
    char input[BUFFER_SIZE] = {0};
    
    if ((sock = socket(AF_INET, SOCK_STREAM, 0)) < 0) {
        printf("\n Socket creation error \n");
        return;
    }
    
    serv_addr.sin_family = AF_INET;
    serv_addr.sin_port = htons(port);
    
    if (inet_pton(AF_INET, "127.0.0.1", &serv_addr.sin_addr) <= 0) {
        printf("\nInvalid address/ Address not supported \n");
        return;
    }
    
    if (connect(sock, (struct sockaddr *)&serv_addr, sizeof(serv_addr)) < 0) {
        printf("\nConnection Failed \n");
        return;
    }
    
    printf("Connected to spell checker server on port %d\n", port);
    printf("Enter words to check (type 'exit' to quit):\n");
    
    while (1) {
        printf("> ");
        fflush(stdout);
        
        if (fgets(input, BUFFER_SIZE, stdin) == NULL) {
            break;
        }
        
        input[strcspn(input, "\n")] = 0;
        
        if (strcmp(input, "exit") == 0) {
            break;
        }
        
        if (strlen(input) == 0) {
            continue;
        }
        
        if (send(sock, input, strlen(input), 0) < 0) {
            perror("Send failed");
            break;
        }
        
        memset(buffer, 0, BUFFER_SIZE);
        int valread = read(sock, buffer, BUFFER_SIZE);
        if (valread <= 0) {
            printf("Server disconnected\n");
            break;
        }
        
        printf("Server response: %s\n", buffer);
    }
    
    close(sock);
    printf("Client disconnected\n");
}

void *client_thread(void *arg) {
    int port = *(int *)arg;
    int sock = 0;
    struct sockaddr_in serv_addr;
    char buffer[BUFFER_SIZE] = {0};
    char *words[] = {"hello", "world", "test", "spelling", "network", "computer", "science", "programming"};
    
    if ((sock = socket(AF_INET, SOCK_STREAM, 0)) < 0) {
        printf("\n Socket creation error \n");
        return NULL;
    }
    
    serv_addr.sin_family = AF_INET;
    serv_addr.sin_port = htons(port);
    
    if (inet_pton(AF_INET, "127.0.0.1", &serv_addr.sin_addr) <= 0) {
        printf("\nInvalid address/ Address not supported \n");
        return NULL;
    }
    
    if (connect(sock, (struct sockaddr *)&serv_addr, sizeof(serv_addr)) < 0) {
        printf("\nConnection Failed \n");
        return NULL;
    }
    
    char *word = words[rand() % (sizeof(words) / sizeof(words[0]))];
    
    if (send(sock, word, strlen(word), 0) < 0) {
        perror("Send failed");
        close(sock);
        return NULL;
    }
    
    memset(buffer, 0, BUFFER_SIZE);
    int valread = read(sock, buffer, BUFFER_SIZE);
    if (valread > 0) {
        printf("Thread checked word '%s': %s\n", word, buffer);
    }
    
    close(sock);
    return NULL;
}

void CheckFlags(int argc, char **argv, client_config_t *config) {
    int opt;
    
    while ((opt = getopt(argc, argv, "p:n:")) != -1) {
        switch (opt) {
            case 'p':
                config->port = atoi(optarg);
                break;
            case 'n':
                config->num_threads = atoi(optarg);
                break;
            default:
                fprintf(stderr, "Usage: %s [-p port] [-n num_threads]\n", argv[0]);
                fprintf(stderr, "  -p: Port number (default: %d)\n", DEFAULT_PORT);
                fprintf(stderr, "  -n: Number of threads (default: %d)\n", DEFAULT_THREADS);
                exit(1);
        }
    }
}