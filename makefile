CXX := g++
CXXFLAGS := -Wall -Wextra -Wno-deprecated-declarations -I src/include -std=c++17 -O2
LDFLAGS := -lcrypto

SRC := $(wildcard src/*.cpp)
OBJ := $(SRC:.cpp=.o)
TARGET := buildt

.PHONY: all
all: $(TARGET)

$(TARGET): $(OBJ)
	$(CXX) $(OBJ) $(LDFLAGS) -o $@

%.o: %.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

.PHONY: clean
clean:
	rm -f $(OBJ) $(TARGET)

