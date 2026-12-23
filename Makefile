# Üretici-Tüketici ve kilitlenme algılama projesi
CC      = cc
CFLAGS  = -std=c11 -Wall -Wextra -Wpedantic -O2 -pthread -D_DEFAULT_SOURCE -Isrc
LDFLAGS = -pthread

TARGET = pc_sim
SRCS   = $(wildcard src/*.c) $(wildcard src/common/*.c)
HDRS   = $(wildcard src/*.h) $(wildcard src/common/*.h)
OBJS   = $(SRCS:src/%.c=build/%.o)

.PHONY: all clean run experiments

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(LDFLAGS) -o $@ $(OBJS)

build/%.o: src/%.c $(HDRS)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c -o $@ $<

run: $(TARGET)
	./$(TARGET) configs/ornek.txt

experiments: $(TARGET)
	sh scripts/run_experiments.sh

clean:
	rm -rf build $(TARGET)
