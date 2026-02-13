CXX = g++
CXXFLAGS = -std=c++17 -Wall -Wextra $(shell pkg-config --cflags libavformat libavcodec libavutil libswscale)
LDFLAGS = $(shell pkg-config --libs libavformat libavcodec libavutil libswscale)

TARGETS = frame-extract BMPtoMP4

all: $(TARGETS)

frame-extract: frame-extract.cpp
	$(CXX) $(CXXFLAGS) -o frame-extract frame-extract.cpp $(LDFLAGS)

BMPtoMP4: BMPtoMP4.cpp
	$(CXX) $(CXXFLAGS) -o BMPtoMP4 BMPtoMP4.cpp $(LDFLAGS)

clean:
	rm -f $(TARGETS)

.PHONY: all clean