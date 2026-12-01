CC = gcc
CFLAGS = -Wall -Wextra -std=c11

NAME = ocsh
SRC = src/ocsh.c

all: $(NAME)

$(NAME): $(SRC)
	$(CC) $(CFLAGS) $(SRC) -o $(NAME)

clean:
	rm -f $(NAME)

re: clean all

.PHONY: all clean re
