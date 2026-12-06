CC = gcc
CFLAGS = -Wall -Wextra -g

TARGET = server
SRCS = third_server.c server.c ../common.c
OBJS = $(SRCS:.c=.o)

all: $(TARGET)

$(TARGET): $(SRCS)
	$(CC) $(CFLAGS) -o $@ $(SRCS)

clean:
	rm -f $(TARGET) $(OBJS)

.PHONY: all clean
