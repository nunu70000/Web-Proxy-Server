#include "proxy_thread.h"

struct proxy_client_info {
    int proxy_client_fd;
    struct sockaddr_in clientaddr;
    FILE *log_file;
    pthread_mutex_t *log_file_mutex;
};

void * proxy_thread(void *proxy_thread_info); //forward declaration
int proxy_thread_create(int proxy_client_fd, struct sockaddr_in clientaddr, FILE *log_file, pthread_mutex_t *log_file_mutex) {
    /*
        Creates a proxy thread to handle a client connection.
        Returns:
            0 if successful
            -1 if a thread error occurred
    */
    struct proxy_client_info *info = malloc(sizeof(struct proxy_client_info));
    info->proxy_client_fd = proxy_client_fd;
    info->clientaddr = clientaddr;
    info->log_file = log_file;
    info->log_file_mutex = log_file_mutex;
    pthread_t thread = 0;
    if (pthread_create(&thread, NULL, proxy_thread, info) != 0 || pthread_detach(thread) != 0) return -1;
    return 0;
}

void * proxy_thread(void *proxy_thread_info) { //TODO - CONNECT and MUTEX
    //As of now, the return value is unused. Not like that matters. Think its the same for the process also
    struct proxy_client_info *info = (struct proxy_client_info *)proxy_thread_info;
    if (info->proxy_client_fd == -1) {
        fprintf(stderr, "Could not connect to client\n");
        return (void *)-1;
    }
    int remote_server_fd = -1;
    struct buffer *request = NULL, *response = NULL;
    struct buffer forwarded_request = {
        .buffer = NULL,
        .length = 0,
        .size = 0
    };
    char *method = NULL, *URL = NULL, *HTTP_Version = NULL, *host = NULL, *logstring = NULL;

    request = continuous_read(info->proxy_client_fd);
    if (request == NULL) {
        close(info->proxy_client_fd);
        return (void *)-1;
    }

    void * return_status = (void *)0;
    size_t request_line_length = 0;
    request_line_length = strcspn(request->buffer, "\r");
    /* Given each of the following is a substring of the request line, their length will be no more than that of the request line. Add one for a null terminator.*/
    method = calloc(request_line_length + 1, sizeof(char));
    URL = calloc(request_line_length + 1, sizeof(char));
    HTTP_Version = calloc(request_line_length + 1, sizeof(char));
    host = calloc(request_line_length + 1, sizeof(char));
    if (method == NULL || URL == NULL || HTTP_Version == NULL || host == NULL) {
        return_status = (void *)-1;
        goto conclusion;
    }
    sscanf(request->buffer, "%s %s %s\r\n", method, URL, HTTP_Version);
    if (method == NULL || URL == NULL || HTTP_Version == NULL || strstr(URL, "http") == NULL || strstr(HTTP_Version, "HTTP") == NULL) {//Ignore data sent if not all fields are obtained or it doesn't resemble an HTTP request
        return_status = (void *)-1;
        goto conclusion;
    }

    if (strstr(URL, "://") == NULL) {
        return_status = (void *)-1;
        goto conclusion;
    }
    sscanf(strstr(URL, "://"), "://%s", host);
    char *path = NULL;
    if (strstr(host, "/") != NULL) {
        strstr(host, "/")[0] = '\0';
        path = strstr(strstr(URL, "://") + 3, "/");
    } //Remove the path from host if it exists.
    else {
        path = "/";
    }

    /* Get port, if it is explicitly provided. Otherwise, default to port 80. */
    char *port = strstr(host, ":");
    if (port != NULL) {
        port[0] = '\0';
        port++;
        //Remove port from the host for getaddrinfo() purposes.
    }
    else port = "80";

    struct addrinfo *addrlist = NULL;
    if (getaddrinfo(host, port, NULL, &addrlist) != 0) {
        return_status = (void *)-1;
        goto conclusion;
    }

    remote_server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (remote_server_fd == -1) {
        return_status = (void *)-1;
        goto conclusion;
    }
    struct addrinfo *ptr = addrlist;
    int connect_status = -1;
    while (ptr != NULL) {
       if (connect(remote_server_fd, ptr->ai_addr, ptr->ai_addrlen) == 0) {
           connect_status = 0;
           break;
       }
       ptr = ptr->ai_next;
    }
    freeaddrinfo(addrlist);
    if (connect_status == -1) {
        fprintf(stderr, "Cannot connect to server.");
        return_status = (void *)-1;
        goto conclusion;
    }

    /* Construct a new request with one difference from the original: change the URL to a path */
    forwarded_request.size = request->size + request_line_length;
    forwarded_request.buffer = calloc(forwarded_request.size, sizeof(char));
    if (forwarded_request.buffer == NULL) {
        return_status = (void *)-1;
        goto conclusion;
    }
    char *cursor = forwarded_request.buffer;
    int bytes_written = 0;

    bytes_written = sprintf( //HTTP Method, path, and version
        cursor,
        "%s %s %s",
        method,
        path,
        HTTP_Version
    );
    if (bytes_written < 0) {
        printf("Error creating new request to send to server\n");
        return_status = (void *)-1;
        goto conclusion;
    }
    cursor += bytes_written;
    //Rest of the request
    if (strcasestr(request->buffer+request_line_length, "\r\nHost:") == NULL) {
        if (strcmp(port, "80") != 0) port[-1] = ':'; //Adds back the port to the host if it isn't the default (80)
        bytes_written = sprintf(
            cursor,
            "\r\nHost: %s",
            host
        );
        if (bytes_written < 0) {
            fprintf(stderr, "Error creating new request to send to server\n");
            return_status = (void *)-1;
            goto conclusion;
        }
        cursor += bytes_written;
    }

    bytes_written = sprintf(
        cursor,
        "%s",
        request->buffer+request_line_length
    );
    if (bytes_written < 0) {
        fprintf(stderr, "Error creating new request to send to server\n");
        return_status = (void *)-1;
        goto conclusion;
    }
    free(request->buffer);
    free(request);
    request = NULL;

    cursor += bytes_written;
    forwarded_request.length = cursor - forwarded_request.buffer;
    send(remote_server_fd, forwarded_request.buffer, forwarded_request.length, 0);
    free(forwarded_request.buffer);
    forwarded_request.buffer = NULL;

    response = continuous_read(remote_server_fd);
    if (response != NULL) {
        send(info->proxy_client_fd, response->buffer, response->length, 0);
        logstring = malloc((MAXLINE + request_line_length + 21) * sizeof(char));
        format_log_entry(logstring, &(info->clientaddr), URL, response->length);
        pthread_mutex_lock(info->log_file_mutex); //Lock file
        fprintf(info->log_file, "%s\n", logstring);
        fflush(info->log_file);
        pthread_mutex_unlock(info->log_file_mutex); //Unlock file
        free(logstring);
    }
    conclusion: //Free all memory and close all open sockets
    if (request != NULL) free(request->buffer);
    free(request);
    free(forwarded_request.buffer);
    if (response != NULL) free(response->buffer);
    free(response);
    free(method);
    free(URL);
    free(HTTP_Version);
    free(host);
    if (info->proxy_client_fd > -1) close(info->proxy_client_fd);
    if (remote_server_fd > -1) close(remote_server_fd);
    free(info);
    return return_status;
}
