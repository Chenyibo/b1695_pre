#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <stdlib.h>
#include <pthread.h>
#include <bits/getopt_core.h>
#include <ctype.h>
#define QUEUE_SIZE 16
#define DEFAULT_DIRECTORY "./testdict.txt"
#define DEFAULT_PORT 8888

typedef struct connectionCell
{
    int *socket;
    clock_t time;
    int priority;
} connectionCell;

typedef struct queue
{
    void **buffer;
    int getPtr;
    int putPtr;
    int count;
    int size;

    int scheduling; // 0 is first in first out (default), others will be specified in the get function

    pthread_mutex_t bufferLock;
    pthread_cond_t isFull;
    pthread_cond_t isEmpty;
} queue;

typedef struct flags
{
    char dictPath[512];
    int numWorkers;
    int portNum;
    int numConnectionCells;
    int scheduleType;
    int clientTesting;
} flags;

typedef struct args
{
    queue *logQueue;
    queue *connectionQueue;
    flags curflags;
    int *socketDesc;
} args;

typedef struct logEntry
{
    clock_t arrivaltime;
    clock_t processedtime;
    char *word;
    int priority;
} logEntry;

void *Worker(void *arg);
void put(void *element, queue *curQueue);
void *get(queue *curQueue, int type);
void *connection_handler(void *arguments);
int IsWord(char *word, char *dictionaryPath);
void *LogThread(void *arguments);
void CheckFlags(int argc, char **argv, flags *curFlags);
int CompareIgnoreCase(char const *word1, char const *word2);
void CopyStr(char *dest, char *source);

int main(int argc, char *argv[])
{
    srand(time(NULL));

    // test flags
    flags curflags = {DEFAULT_DIRECTORY, 3, DEFAULT_PORT, 8, 0, 0};
    CheckFlags(argc, argv, &curflags);
    printf("%s %d %d %d %d\n", curflags.dictPath, curflags.numWorkers, curflags.portNum, curflags.numConnectionCells, curflags.scheduleType);

    // create log queue
    queue logQueue;
    void *buffer[QUEUE_SIZE];
    for (size_t i = 0; i < QUEUE_SIZE; ++i)
    {
        buffer[i] = NULL;
    }
    logQueue.buffer = buffer;
    logQueue.getPtr = 0;
    logQueue.putPtr = 0;
    logQueue.count = 0;
    logQueue.size = QUEUE_SIZE;

    logQueue.scheduling = 0;

    pthread_mutex_t bufferLock = PTHREAD_MUTEX_INITIALIZER;
    logQueue.bufferLock = bufferLock;

    pthread_cond_t fullCond = PTHREAD_COND_INITIALIZER;
    logQueue.isFull = fullCond;

    pthread_cond_t emptyCond = PTHREAD_COND_INITIALIZER;
    logQueue.isEmpty = emptyCond;

    // create connection queue
    queue connectionQueue;
    void *buffer1[curflags.numConnectionCells];
    for (size_t i = 0; i < curflags.numConnectionCells; ++i)
    {
        buffer1[i] = NULL;
    }
    connectionQueue.buffer = buffer1;
    connectionQueue.getPtr = 0;
    connectionQueue.putPtr = 0;
    connectionQueue.count = 0;
    connectionQueue.size = curflags.numConnectionCells;

    connectionQueue.scheduling = curflags.scheduleType;

    pthread_mutex_t bufferLock1 = PTHREAD_MUTEX_INITIALIZER;
    connectionQueue.bufferLock = bufferLock1;

    pthread_cond_t fullCond1 = PTHREAD_COND_INITIALIZER;
    connectionQueue.isFull = fullCond1;

    pthread_cond_t emptyCond1 = PTHREAD_COND_INITIALIZER;
    connectionQueue.isEmpty = emptyCond1;

    int socket_desc, new_socket, c;
    struct sockaddr_in server, client;
    char *message;

    // Create socket
    socket_desc = socket(AF_INET, SOCK_STREAM, 0);
    if (socket_desc == -1)
    {
        printf("Could not create socket");
    }

    // Prepare the sockaddr_in structure
    server.sin_family = AF_INET;
    server.sin_addr.s_addr = INADDR_ANY;
    server.sin_port = htons(curflags.portNum);

    // Bind [connect the server’s socket address to the socket descriptor]
    if (bind(socket_desc, (struct sockaddr *)&server, sizeof(server)) < 0)
    {
        puts("bind failed");
        return 1;
    }
    puts("bind done");

    // Listen [converts the active socket to a LISTENING socket; can accept connections]
    listen(socket_desc, 3);

    puts("Waiting for incoming connections...");
    c = sizeof(struct sockaddr_in);
    for (int i = 0; i < curflags.numWorkers; ++i)
    {
        pthread_t worker;
        args *arguments = malloc(sizeof(args));
        arguments->logQueue = &logQueue;
        arguments->connectionQueue = &connectionQueue;
        arguments->curflags = curflags;
        arguments->socketDesc = NULL;
        if (pthread_create(&worker, NULL, Worker, (void *)arguments) < 0)
        {
            perror("could not create thread");
            return 1;
        }
    }

    // create log thread
    pthread_t log;
    args *arguments = malloc(sizeof(args));
    arguments->logQueue = &logQueue;
    arguments->connectionQueue = &connectionQueue;
    arguments->curflags = curflags;
    arguments->socketDesc = 0;
    if (pthread_create(&log, NULL, LogThread, (void *)arguments) < 0)
    {
        perror("could not create thread");
        return 1;
    }

    // connection accepted
    while ((new_socket = accept(socket_desc, (struct sockaddr *)&client, (socklen_t *)&c)))
    {
        // Reply to the client
        if (curflags.clientTesting == 0)
        {
            message = "Hello Client , I have received your connection. And now I will assign a handler for you\n";
            write(new_socket, message, strlen(message));
        }
        pthread_t sniffer_thread;
        args *arguments = malloc(sizeof(args));
        arguments->logQueue = &logQueue;
        arguments->connectionQueue = &connectionQueue;
        arguments->curflags = curflags;
        arguments->socketDesc = 0;

        int *sock = malloc(sizeof(int));
        *sock = new_socket;
        arguments->socketDesc = sock;

        if (pthread_create(&sniffer_thread, NULL, connection_handler, (void *)arguments) < 0)
        {
            perror("could not create thread");
            return 1;
        }
    }

    if (new_socket < 0)
    {
        perror("accept failed");
        return 1;
    }

    return 0;
}

void CheckFlags(int argc, char **argv, flags *curFlags)
{
    int flag;
    while ((flag = getopt(argc, argv, ":d:s:p:c:w:t")) != -1)
    /*
    d = dirName
    s = schedulingType
    p = portNum
    c = numCells
    w = numWorkers
    t = clientTesting
    */
    {
        switch (flag)
        {
        case 'd':
            strcpy(curFlags->dictPath, optarg);
            break;
        case 's':
            if (atoi(optarg) > -1)
            {
                curFlags->scheduleType = atoi(optarg);
            }
            else
            {
                puts("Invalid schedule type : 0 = FIFO, 1+ = Priority, using default");
            }
            break;
        case 'p':
            if (atoi(optarg) > -1)
            {
                curFlags->portNum = atoi(optarg);
            }
            else
            {
                puts("Invalid port number, using default");
            }
            break;
        case 'c':
            if (atoi(optarg) > -1)
            {
                curFlags->numConnectionCells = atoi(optarg);
            }
            else
            {
                puts("Invalid cell count, using default");
            }
            break;
        case 'w':
            if (atoi(optarg) > -1)
            {
                curFlags->numWorkers = atoi(optarg);
            }
            else
            {
                puts("Invalid number of workers, using default");
            }
            break;
        case 't':
            curFlags->clientTesting = 1;
            break;
        case '?':
            perror("Unknown Flag");
            exit(1);
            break;
        }
    }
}

void *Worker(void *arguments)
{
    args *arg = (args *)arguments;
    char message2[64] = "Worker Assigned. Please enter word\n";
    char message3[64] = "\nPlease enter another word. Nothing to exit\n";
    char message4[64] = "\nDisconected from server\n";
    while (1)
    {
        if (arg->curflags.clientTesting == 0)
        {
            int read_size;
            char client_message[2000];

            // get a waiting socket from queue
            pthread_mutex_lock(&arg->connectionQueue->bufferLock);
            connectionCell *newCell = (connectionCell *)get(arg->connectionQueue, 1);
            printf("priority %d\n", newCell->priority);
            pthread_mutex_unlock(&arg->connectionQueue->bufferLock);
            write(*newCell->socket, message2, strlen(message2));

            // repeat until empty string
            while ((read_size = recv(*newCell->socket, client_message, 2000, 0)) > 1)
            {
                char *message = malloc(sizeof(client_message) + 16);
                CopyStr(message, client_message);

                // end of server program
                if (CompareIgnoreCase(client_message, "-1"))
                {
                    exit(0);
                }

                // checks for valid word
                printf("%s\n", message);
                if (IsWord(client_message, arg->curflags.dictPath) == 1)
                {
                    strcat(message, " OK");
                }
                else
                {
                    strcat(message, " MISSPELLED");
                }

                // puts log entry into queue
                pthread_mutex_lock(&arg->logQueue->bufferLock);
                logEntry *entry = malloc(sizeof(logEntry));
                entry->arrivaltime = newCell->time;
                entry->priority = newCell->priority;
                entry->processedtime = clock();
                entry->word = message;
                put((void *)entry, arg->logQueue);
                pthread_mutex_unlock(&arg->logQueue->bufferLock);

                write(*newCell->socket, message, strlen(message));
                write(*newCell->socket, message3, strlen(message3));
            }
            write(*newCell->socket, message4, strlen(message4));
        }
        else
        {
            int read_size;
            char client_message[2000];

            // get a waiting socket from queue
            pthread_mutex_lock(&arg->connectionQueue->bufferLock);
            connectionCell *newCell = (connectionCell *)get(arg->connectionQueue, 1);
            pthread_mutex_unlock(&arg->connectionQueue->bufferLock);

            if (newCell == NULL)
            {
                continue;
            }

            // repeat until empty string
            if ((read_size = recv(*newCell->socket, client_message, 2000, 0)) < 1)
            {
                perror("Cannot receive from client");
                return NULL;
            }

            // end of server program
            if (CompareIgnoreCase(client_message, "-1"))
            {
                exit(0);
            }

            char *message = malloc(sizeof(client_message) + 16);
            CopyStr(message, client_message);

            // checks for valid word
            printf("%s\n", client_message);
            if (IsWord(client_message, arg->curflags.dictPath) == 1)
            {
                strcat(message, " OK");
            }
            else
            {
                strcat(message, " MISSPELLED");
            }

            // puts log entry into queue
            pthread_mutex_lock(&arg->logQueue->bufferLock);
            logEntry *entry = malloc(sizeof(logEntry));
            entry->arrivaltime = newCell->time;
            entry->priority = newCell->priority;
            entry->processedtime = clock();
            entry->word = message;
            put((void *)entry, arg->logQueue);
            pthread_mutex_unlock(&arg->logQueue->bufferLock);
            write(*newCell->socket, message, strlen(message));

            char *ptr = client_message;
            while (*ptr != '\0')
            {
                *ptr = '\0';
                ++ptr;
            }
        }
    }
}

// function put places an element into the queue
void put(void *element, queue *curQueue)
{
    if (curQueue->count >= curQueue->size)
    {
        pthread_cond_wait(&curQueue->isFull, &curQueue->bufferLock); // sleep on full
    }
    // places part in queue
    curQueue->buffer[curQueue->putPtr] = element;
    // update queue information
    curQueue->count++;
    while (1)
    {
        if (curQueue->buffer[curQueue->putPtr] == NULL)
        {
            break;
        }
        else
        {
            curQueue->putPtr = (curQueue->putPtr + 1) % curQueue->size;
        }
    }
    pthread_cond_signal(&curQueue->isEmpty); // no longer full
}

// function get returns the first element (based on pirority) in the queue
void *get(queue *curQueue, int type)
{
    if (curQueue->count == 0)
    {
        pthread_cond_wait(&curQueue->isEmpty, &curQueue->bufferLock); // sleep on empty
    }
    void *temp = NULL;
    if (curQueue->count == 0) // this is here for when the read thread terminates and signals all the wait threads just in case they were waiting
    {
        return temp;
    }
    // priority scheduling
    if (curQueue->scheduling == 1 && type == 1) // this will make the get pointer point to the element with highest pirority, if there is a tie, the highest index wins
    {
        int highestPriority = 1;
        for (size_t i = 0; i < curQueue->size; ++i)
        {
            if (curQueue->buffer[i] != NULL)
            {
                if ((((connectionCell *)curQueue->buffer[i])->priority > highestPriority))
                {
                    highestPriority = ((connectionCell *)curQueue->buffer[i])->priority;
                    curQueue->getPtr = i;
                }
            }
        }
    }
    // get the element
    temp = curQueue->buffer[curQueue->getPtr];
    curQueue->buffer[curQueue->getPtr] = NULL;

    // update queue information
    curQueue->count--;
    curQueue->getPtr = (curQueue->getPtr + 1) % curQueue->size;
    pthread_cond_signal(&curQueue->isFull); // no longer empty
    return temp;
}

void *connection_handler(void *arguments)
{
    args *arg = (args *)arguments;

    // creates new cell and puts it into connection queue
    pthread_mutex_lock(&arg->connectionQueue->bufferLock);
    if (arg->curflags.clientTesting == 0)
    {
        char message[64] = "Connection accepted\n";
        write(*arg->socketDesc, message, strlen(message));
    }
    connectionCell *newCell = malloc(sizeof(connectionCell));
    newCell->socket = arg->socketDesc;
    newCell->time = clock();
    newCell->priority = rand() % 10 + 1;
    put(newCell, arg->connectionQueue);
    if (arg->curflags.clientTesting == 0)
    {
        char message2[128] = "Request in is queue. Please wait for free worker...\n";
        write(*arg->socketDesc, message2, strlen(message2));
    }
    pthread_mutex_unlock(&arg->connectionQueue->bufferLock);
    return NULL;
}

int IsWord(char *word, char *dictionaryPath)
{
    FILE *fp;
    if ((fp = fopen(dictionaryPath, "r")) == NULL)
    {
        perror("Cannot open Dictionary");
        exit(1);
    }
    else
    {
        // checks entire dictionary for word
        while (!feof(fp))
        {
            char buffer[32];
            fscanf(fp, "%s", buffer);
            int cmp = CompareIgnoreCase(word, buffer);
            if (cmp == 1)
            {
                fclose(fp);
                fp = NULL;
                return 1;
            }
        }
    }
    fclose(fp);
    fp = NULL;
    return 0;
}

void *LogThread(void *arguments)
{
    args *arg = (args *)arguments;
    FILE *fp;
    if ((fp = fopen("serverlog.txt", "w+")) == NULL)
    {
        perror("Cannot open log file");
        exit(1);
    }
    else
    {
        while (1)
        {
            // writes entry into log file
            pthread_mutex_lock(&arg->logQueue->bufferLock);
            logEntry *temp = (logEntry *)get(arg->logQueue, 0);
            pthread_mutex_unlock(&arg->logQueue->bufferLock);
            fprintf(fp, "Arrival: %ld, Processed: %ld, Priority: %d, %s\n", temp->arrivaltime, temp->processedtime, temp->priority, temp->word);
        }
    }
}

int CompareIgnoreCase(char const *word1, char const *word2)
{
    char const *s1 = word1;
    char const *s2 = word2;

    while (*s1 != '\0' && *s1 != '\n' && *s1 != ' ')
    {
        if (toupper(*s1) != toupper(*s2))
        {
            return 0;
        }
        ++s1;
        ++s2;
    }
    return 1;
}

void CopyStr(char *dest, char *source)
{
    while (*source != '\0' && *source != '\n')
    {
        *dest = *source;
        ++dest;
        ++source;
    }
    *dest = ' ';
    ++dest;
    *dest = '\0';
}
