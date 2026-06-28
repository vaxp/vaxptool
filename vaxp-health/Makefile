CC = gcc
CFLAGS = -Wall -Wextra -O2
LDFLAGS = -lncurses

SRC = main.c health.c packages.c fs.c json_dump.c
OBJ = $(SRC:.c=.o)
TARGET = vaxphealth

all: $(TARGET)

$(TARGET): $(OBJ)
	$(CC) $(CFLAGS) -o $(TARGET) $(OBJ) $(LDFLAGS)

%.o: %.c vaxphealth.h
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f $(OBJ) $(TARGET)
