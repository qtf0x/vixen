TARGET = VulkanTest
SRC_FILES = piXle/main.cpp piXle/HelloTriangleApplication.cpp
OBJECTS = $(SRC_FILES:.cpp=.o)

CFLAGS = -std=c++20 -Og -g
LDFLAGS = -lglfw -lvulkan -ldl -lpthread -lX11 -lXxf86vm -lXrandr -lXi

all: $(TARGET)

$(TARGET): $(OBJECTS)
	g++ $(LDFLAGS) -o $@ $^

.cpp.o:
	g++ $(DEBUG) $(CFLAGS) -o $@ -c $<

test: $(TARGET)
	./$(TARGET)

clean:
	rm -f $(TARGET) $(OBJECTS)

.PHONY: all test clean
