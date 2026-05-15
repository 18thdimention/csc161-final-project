CC := cc
CFLAGS := -Wall -Wextra -Wpedantic
SDL_CFLAGS := $(shell sdl2-config --cflags)
SDL_LIBS := $(shell sdl2-config --libs)
TARGET := cad
SRC := src/main.c src/drawing/line.c src/drawing/edge.c src/camera/camera.c src/calculations/flow.c

.PHONY: all clean

all: $(TARGET)

$(TARGET): $(SRC)
	$(CC) $(CFLAGS) $(SDL_CFLAGS) $(SRC) -o $(TARGET) $(SDL_LIBS)

clean:
	rm -f $(TARGET)
