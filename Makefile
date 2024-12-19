TARGET = VulkanTest
SRC_FILES = piXle/main.cpp piXle/LowLevelRenderer.cpp
OBJECTS = $(SRC_FILES:.cpp=.o)

CFLAGS = -std=c++23 -O0 -g
LDFLAGS = -lglfw -lvulkan -ldl -lpthread -lX11 -lXxf86vm -lXrandr -lXi -lglm
#CCFLAGS_SANITIZER = -fsanitize=address -fsanitize=pointer-compare -fsanitize=pointer-subtract -fsanitize=leak -fsanitize=undefined

export ASAN_OPTIONS=detect_invalid_pointer_pairs=2

all: $(TARGET)

$(TARGET): $(OBJECTS)
	g++ -o $@ $(CCFLAGS_SANITIZER) $^ $(LDFLAGS)

.cpp.o:
	g++ $(DEBUG) $(CFLAGS) $(CCFLAGS_SANITIZER) -o $@ -c $<

test: $(TARGET)
	./$(TARGET)

clean:
	rm -f $(TARGET) $(OBJECTS)

.PHONY: all test clean
