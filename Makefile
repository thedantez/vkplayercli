#variables
CXX = g++
CXXFLAGS = -std=c++17 -Wall -Wextra -g -O2
#libs
LDFLAGS = -lcurl -lmpv
#names
TARGET = vk_player
#original files
SRCS = main.cpp auth.cpp network.cpp parser.cpp audio_engine.cpp ui.cpp
#auto .cpp to .o
OBJS = $(SRCS:.cpp=.o)
#target
all: $(TARGET)
#how to build final file
$(TARGET): $(OBJS)
	$(CXX) $(OBJS) -o $(TARGET) $(LDFLAGS)
#header dependencies
main.o: main.cpp auth.hpp network.hpp parser.hpp audio_engine.hpp ui.hpp
auth.o: auth.cpp auth.hpp
network.o: network.cpp network.hpp
parser.o: parser.cpp parser.hpp
audio_engine.o: audio_engine.cpp audio_engine.hpp
ui.o: ui.cpp ui.hpp parser.hpp audio_engine.hpp network.hpp
#rename everyone .cpp to .o (obj file)
%.o: %.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@
