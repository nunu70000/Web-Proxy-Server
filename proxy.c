/*
 * proxy.c - A Simple Sequential Web proxy
 *
 * Author: Jonathan Colon
 *
 * Web proxy which operates by either creating threads or processes for each incoming connection.
 * This file contains the main process which initializes the proxy and the program loop which continuously waits and accepts new connections.
 * proxy_process.c and proxy_process.h contain the implementation of each version of the proxy, each handling requests and logging.
 */
#include "proxy_process.h"
#include "proxy_thread.h"
#include <getopt.h>
#include <signal.h>
#define BACKLOG 1024


void server_loop_thread(int server_fd, FILE *log_file) {
    struct sockaddr_in clientaddr;
    pthread_mutex_t log_file_mutex;
    pthread_mutex_init(&log_file_mutex, NULL);
    while (1) {
        socklen_t clientaddrlen = sizeof(clientaddr);
        memset(&clientaddr, 0, clientaddrlen);

        int proxy_client_fd = accept(server_fd, (struct sockaddr *)(&clientaddr), &clientaddrlen);
        if (proxy_client_fd == -1) perror("Failed to accept client connection");
        if (proxy_thread_create(proxy_client_fd, clientaddr, log_file, &log_file_mutex) == -1) perror("Failed to create thread");
    }
}

void server_loop_process(int server_fd, FILE *log_file) {
    //Ignore SIGCHLD signals. We don't care about the return value of children.
    signal(SIGCHLD, SIG_IGN);
    while(1) {
        struct sockaddr_in clientaddr;
        socklen_t clientaddrlen = sizeof(clientaddr);
        memset(&clientaddr, 0, clientaddrlen);

        int proxy_client_fd = accept(server_fd, (struct sockaddr *)&clientaddr, &clientaddrlen);
        if (proxy_client_fd == -1) perror("Failed to accept client connection");
        puts("Gonna fork now");
            switch (fork()) {
                case -1:
                    error_exit("Failed forking process, exiting"); //probably change this
                    break; //Test to see if this needed later, otherwise its here to suppress the warning
                case 0:
                    proxy_process(proxy_client_fd, log_file, &clientaddr);
                    exit(EXIT_SUCCESS); //If we were to eventually start caring about the return value, then store proxy_process to an int, and exit with it.
            }
    }
}
int is_valid_port(char *str) {
    /*
    Verifies the input string meets the following conditions:
        Each character is a number
        There are no more than 5 characters
        The number is not greater than 65535
    */
    size_t len = strlen(str);
    if (len > 5) return 0;
    for (size_t i = 0; i < len; i++) {
        if (str[i] < '0'|| str[i] > '9') return 0;
    }
    if (atoi(str) > 65535) return 0;
    return 1;
}

/*
 * main - Main routine for the proxy program
 */
int main(int argc, char **argv) {
    /* Check arguments */
    int using_threads = 0;
    int port = -1;
    setenv("POSIXLY_CORRECT", "1", 1);
    struct option longopts[] =
    {
       {"thread", no_argument, &using_threads, 1},
       {"process", no_argument, &using_threads, 0},
       {0, 0, 0, 0}
    };
    char optstring[] = "tp";
    if (argc > 3 || argc < 2) {
        fprintf(stderr, "Usage: %s [-t (--thread)] [-p (--process)] <port>\n", argv[0]);
        return EXIT_FAILURE;
    }
    int current_opt = '?';
    while ((current_opt = getopt_long(argc, argv, optstring, longopts, NULL)) != -1) { //Evaluate arguments. Obtains port argument. Ends program if unsupported arguments found.
        switch (current_opt) {
            case 't':
                using_threads = 1;
                break;
            case 'p':
                using_threads = 0;
                break;
            case '?':
                fprintf(stderr, "Usage: %s [-t (--thread)] [-p (--process)] <port>\n", argv[0]);
                return EXIT_FAILURE;
        }
    }

    if (is_valid_port(argv[optind])) port = atoi(argv[optind]);
    else {
        return EXIT_FAILURE;
    }
    if (port == -1) {
        fprintf(stderr, "Usage: %s [-t (--thread)] [-p (--process)] <port>\n", argv[0]);
        return EXIT_FAILURE;
    }

    int server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd == -1) error_exit(argv[0]);

    struct sockaddr_in server_addr = { //Proxy server address
        .sin_family = AF_INET,
        .sin_port = htons(port),
        .sin_addr = {INADDR_ANY}
    };

    if (bind(server_fd, (struct sockaddr *)&server_addr, sizeof(server_addr)) == -1) {
        close(server_fd);
        error_exit("Failed to bind to socket, exiting...");
    }

    if (listen(server_fd, BACKLOG) == -1) {
        close(server_fd);
        error_exit("Failed to listen on socket, exiting...");
    }

    FILE* log_file = fopen("proxy.log","w");
    if (using_threads) server_loop_thread(server_fd, log_file);
    else server_loop_process(server_fd, log_file);

    exit(EXIT_SUCCESS);
}
