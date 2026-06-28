CC = gcc
CFLAGS = -Wall -Wextra -O2
LDFLAGS = -lncurses

SRC = main.c cpu.c mem.c disk.c boot.c proc.c net.c json_dump.c
OBJ = $(SRC:.c=.o)
TARGET = vaxptop

all: $(TARGET)

$(TARGET): $(OBJ)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f $(OBJ) $(TARGET)
