CXX = g++
CXXFLAGS = -std=c++17 -Wall -Wextra -O3
LDFLAGS = -lm

TARGET = EDD
SRC = EDD.cpp

all: check_headers $(TARGET)

check_headers:
	@if [ ! -f stb_image.h ] || [ ! -f stb_image_write.h ]; then \
		echo "Error: STB headers not found!"; \
		echo "Please run: ./download_stb.sh"; \
		echo "Or manually download:"; \
		echo "  - https://raw.githubusercontent.com/nothings/stb/master/stb_image.h"; \
		echo "  - https://raw.githubusercontent.com/nothings/stb/master/stb_image_write.h"; \
		exit 1; \
	fi

$(TARGET): $(SRC)
	$(CXX) $(CXXFLAGS) -o $(TARGET) $(SRC) $(LDFLAGS)

clean:
	rm -f $(TARGET)

.PHONY: all clean check_headerss