CC ?= gcc
CFLAGS ?= -Wall -Wextra -g
TARGET = myio

.PHONY: all clean

all: $(TARGET)

$(TARGET): myio.o
	$(CC) -o $@ $^

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f $(TARGET) *.o *~
