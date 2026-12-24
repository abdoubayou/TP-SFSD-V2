CC := gcc
CFLAGS := -Wall -Wextra -Wpedantic -std=c11

SOURCES := main.c subscribers.c communications.c connections.c abstract_machine.c queries.c stations.c
TARGET := tp_sfsd

.PHONY: all run clean

all: $(TARGET)

$(TARGET): $(SOURCES)
	$(CC) $(CFLAGS) $(SOURCES) -o $(TARGET)

run: $(TARGET)
	./$(TARGET)

clean:
	rm -f $(TARGET)
