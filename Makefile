CC = gcc
CFLAGS = -Iinclude -Wall -Wextra
LIBS = -lwiringPi -lmosquitto
TARGET = pi-bme280-mqtt
SRC = src/main.c src/bme280.c src/cmdline.c

all: $(TARGET)

$(TARGET): $(SRC)
	$(CC) $(CFLAGS) $(SRC) -o $(TARGET) $(LIBS)

src/cmdline.c: data/options.ggo
	gengetopt --output-dir=src/ --header-output-dir=include/ -i data/options.ggo

debug: CFLAGS += -g -O0
debug: $(TARGET)

clean:
	rm -f $(TARGET)
