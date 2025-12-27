CC = gcc
CFLAGS = -Wall -Wextra -Wpedantic -g
LDFLAGS = -lpthread

OBJS = proxy.o proxy_process.o proxy_utils.o proxy_thread.o

all: proxy

proxy: $(OBJS)
	$(CC) $(CFLAGS) $(OBJS) -o $@

proxy.o: proxy.c proxy_process.h proxy_process.o proxy_utils.h proxy_utils.o
	$(CC) $(CFLAGS) -c $<

proxy_process.o: proxy_process.c proxy_utils.h
	$(CC) $(CFLAGS) -c $<

proxy_thread.o: proxy_thread.c proxy_thread.h
	$(CC) $(CFLAGS) -c $<

proxy_process.h: proxy_utils.h proxy_utils.o
proxy_thread.h: proxy_utils.h proxy_utils.o

proxy_utils.o: proxy_utils.c proxy_utils.h
	$(CC) $(CFLAGS) -c $<
clean:
	rm -f *~ *.o proxy proxy.log
