CC = mpicc
CFLAGS ?= -O2 -std=c11 -Wall -Wextra -pedantic -Iinclude
LDFLAGS ?=

TARGET = predator_prey_sim
SRC_DIR = src
SRCS = $(wildcard $(SRC_DIR)/*.c)
OBJS = $(SRCS:.c=.o)

.PHONY: all clean run

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $(OBJS) $(LDFLAGS)

$(SRC_DIR)/%.o: $(SRC_DIR)/%.c
	$(CC) $(CFLAGS) -c $< -o $@

run: $(TARGET)
	mpirun -np 4 ./$(TARGET)

clean:
	rm -f $(OBJS) $(TARGET)
