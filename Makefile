# Makefile for Advanced Huffman Compression System
# Usage:
#   make          -> build the project
#   make clean    -> remove build artifacts
#   make run      -> build and run

CC      = gcc
CFLAGS  = -Wall -Wextra -std=c99 -pedantic -g
# Link math library (needed for log2() in file_handler.c)
LIBS    = -lm

TARGET  = huffman_project
SRCS    = main.c huffman.c compression.c file_handler.c
OBJS    = $(SRCS:.c=.o)

# Default target
all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $(TARGET) $(OBJS) $(LIBS)
	@echo ""
	@echo "  Build successful! Run with: ./$(TARGET)"
	@echo ""

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

run: all
	./$(TARGET)

clean:
	rm -f $(OBJS) $(TARGET)

.PHONY: all run clean