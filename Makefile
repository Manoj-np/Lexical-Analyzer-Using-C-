CC      = gcc
CFLAGS  = -Wall -Wextra -Werror -pedantic -std=c11
TARGET  = lexer
SOURCES = main.c lexer.c
HEADERS = lexer.h

.PHONY: all run test clean

all: $(TARGET)

$(TARGET): $(SOURCES) $(HEADERS)
	$(CC) $(CFLAGS) $(SOURCES) -o $(TARGET)

run: $(TARGET)
	./$(TARGET) input.c

test: $(TARGET)
	./$(TARGET) sample_full.c

clean:
	rm -f $(TARGET) $(TARGET).exe a.out
