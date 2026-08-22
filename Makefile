CXX ?= g++
CXXFLAGS ?= -std=c++17 -Wall -Wextra -pedantic -O2
LDFLAGS ?= 

SRCS = main.cpp menu.cpp vfs.cpp ds_engine.cpp
OBJS = $(SRCS:.cpp=.o)
TARGET = trooperos

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CXX) $(CXXFLAGS) -o $(TARGET) $(OBJS) $(LDFLAGS)

%.o: %.cpp terminal.hpp spatial_keyboard.hpp menu.hpp vfs.hpp ds_engine.hpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

clean:
	rm -f $(OBJS) $(TARGET)

.PHONY: all clean
