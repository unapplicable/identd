CC = gcc
CFLAGS = -Wall -Wextra -Werror -O2 -std=c99

TARGET = identd
TEST_TARGET = identd_test

all: $(TARGET)

$(TARGET): identd.c main.c identd.h
	$(CC) $(CFLAGS) -o $(TARGET) identd.c main.c -lpthread

$(TEST_TARGET): identd_test.c identd.c identd.h
	$(CC) $(CFLAGS) -o $(TEST_TARGET) identd_test.c identd.c

test: $(TEST_TARGET)
	./$(TEST_TARGET)

clean:
	rm -f $(TARGET) $(TEST_TARGET)

.PHONY: all test clean
