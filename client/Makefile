CC = gcc
CFLAGS = -Wall -Wextra -g

TARGET = client
SRCS = third_client.c client.c ../common.c
OBJS = $(SRCS:.c=.o)

all: $(TARGET)

$(TARGET): $(SRCS)
	$(CC) $(CFLAGS) -o $@ $(SRCS)

clean:
	rm -f $(TARGET) $(OBJS)

.PHONY: all clean

