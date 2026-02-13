#!/bin/bash
# Download STB image libraries
# Run this script to download the required header files

echo "Downloading stb_image.h..."
curl -O https://raw.githubusercontent.com/nothings/stb/master/stb_image.h

echo "Downloading stb_image_write.h..."
curl -O https://raw.githubusercontent.com/nothings/stb/master/stb_image_write.h

echo "Done! You can now compile EDD.cpp"