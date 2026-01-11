CC=gcc
CFLAGS=-O2 -Wall -Wextra -pedantic -pthread
LDFLAGS=-pthread

all: server client

server: server.o
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

client: client.o
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

server.o: server.c server.h
	$(CC) $(CFLAGS) -c server.c

client.o: client.c client.h
	$(CC) $(CFLAGS) -c client.c

run: all
	./client

clean:
	rm -f *.o server client

