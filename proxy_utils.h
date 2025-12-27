#ifndef __UTIL_INCLUDED__
#define __UTIL_INCLUDED__
#include <stdio.h>
#include <stdlib.h>
#include <netinet/in.h>
#include <poll.h>
#include <string.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netdb.h>
#include <time.h>
#define BUFFERSIZE 2048
#define MAXLINE 8192
void format_log_entry(char *logstring, struct sockaddr_in *sockaddr, char *uri, size_t size);

void error_exit(char *error_str);

struct buffer * continuous_read(int fd);

struct buffer {
    char *buffer;
    size_t length; //Current amount of bytes
    size_t size; //Max amount of bytes
};
#endif
