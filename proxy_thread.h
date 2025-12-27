#include "proxy_utils.h"
#include <pthread.h> //Required for mutex
int proxy_thread_create(int proxy_client_fd, struct sockaddr_in clientaddr, FILE *log_file, pthread_mutex_t *log_file_mutex);
