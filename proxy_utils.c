#include "proxy_utils.h"

void error_exit(char *error_str) {
    perror(error_str);
    exit(EXIT_FAILURE);
}

struct buffer * continuous_read(int fd) {
    /*
    Reads bytes from a stream until there are none left.
    Returns: a newly-allocated buffer containing all bytes read. Must be freed manually. If the stream cannot be read, returns NULL.
    */
    struct buffer *buf = malloc(sizeof(struct buffer));
    if (buf == NULL) return NULL;
    buf->buffer = NULL;
    buf->length = 0;
    buf->size = 0;

    ssize_t total_bytes_read = 0;
    ssize_t bytes_read_this_time = 0;
    struct pollfd pollfd = {
        .fd = fd,
        .events = POLLIN,
        .revents = 0,
    };

    if ( poll(&pollfd, 1, 10000) != 1 || !(pollfd.revents & POLLIN) ) { //Maybe change this behavior
        puts("POLL FAIL DEBUG");
        free(buf);
        return NULL;
    }

    size_t n = 1;
    do {
        int status = poll(&pollfd, 1, 1000);
        if ( status == -1 || (status != 0 && pollfd.revents != POLLIN) ) {
            perror("Failed to read stream");
            free(buf->buffer);
            free(buf);
            return NULL;
        }
        else if (status == 0) {//No more bytes to read
            break;
        }
        char *new_buffer = realloc(buf->buffer, (n * BUFFERSIZE) * sizeof(char));

        if (new_buffer == NULL) {
            free(buf->buffer);
            free(buf);
            error_exit("Memory allocation error");
            return NULL;
        }

        memset(new_buffer+((n-1)*BUFFERSIZE), 0, BUFFERSIZE);
        buf->buffer = new_buffer;
        bytes_read_this_time = read(fd, buf->buffer+total_bytes_read, BUFFERSIZE);
        if (bytes_read_this_time == -1) error_exit("Read error");
        total_bytes_read += bytes_read_this_time;
        n++;
    } while (bytes_read_this_time != 0);
    buf->size = (n-1)*BUFFERSIZE;
    buf->length = total_bytes_read;
    if (buf->buffer == NULL) {
        free(buf);
        return NULL;
    }
    return buf;
}

/*
 * format_log_entry - Create a formatted log entry in logstring.
 *
 * The inputs are the socket address of the requesting client
 * (sockaddr), the URI from the request (uri), and the size in bytes
 * of the response from the server (size).
 */
void format_log_entry(char *logstring, struct sockaddr_in *sockaddr,char *uri, size_t size) {
    time_t now;
    char time_str[MAXLINE];
    unsigned long host;
    unsigned char a, b, c, d;

    /* Get a formatted time string */
    now = time(NULL);
    strftime(time_str, MAXLINE, "%a %d %b %Y %H:%M:%S %Z", localtime(&now));

    /*
     * Convert the IP address in network byte order to dotted decimal
     * form. Note that we could have used inet_ntoa, but chose not to
     * because inet_ntoa is a Class 3 thread unsafe function that
     * returns a pointer to a static variable (Ch 13, CS:APP).
     */
    host = ntohl(sockaddr->sin_addr.s_addr);
    a = host >> 24;
    b = (host >> 16) & 0xff;
    c = (host >> 8) & 0xff;
    d = host & 0xff;

    /* Return the formatted log entry string */
    sprintf(logstring, "%s: %d.%d.%d.%d %s %zu", time_str, a, b, c, d, uri, size);
}
