CC     = gcc
CFLAGS = -std=c11 -Wall -Wextra
SRCS   = main.c store.c storage.c
HDRS   = store.h

inventory: $(SRCS) $(HDRS)
	$(CC) $(CFLAGS) $(SRCS) -o inventory -lm
