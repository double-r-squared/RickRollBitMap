# Master Makefile for Video Processing Pipeline
# Compiles frame-extract, EDD, and BMPtoMP4 from root directory

.PHONY: all utils edd clean clean-all help

# Default target - build everything
all: utils edd
	@echo "========================================="
	@echo "All programs compiled successfully!"
	@echo "========================================="
	@echo "Executables:"
	@echo "  utils/frame-extract  - Extract and scale video frames"
	@echo "  utils/BMPtoMP4       - Compile bitmaps to MP4 video"
	@echo "  shaders/EDD          - Apply error diffusion dithering"
	@echo ""
	@echo "Run 'make help' for usage instructions"

# Compile both programs in utils/ (frame-extract and BMPtoMP4)
utils:
	@echo "========================================="
	@echo "Compiling utils programs..."
	@echo "========================================="
	@cd utils && $(MAKE)
	@echo ""

# Compile EDD in shaders/
edd:
	@echo "========================================="
	@echo "Compiling EDD..."
	@echo "========================================="
	@cd shaders && $(MAKE)
	@echo ""

# Clean all build artifacts
clean:
	@echo "Cleaning build artifacts..."
	@cd utils && $(MAKE) clean
	@cd shaders && $(MAKE) clean
	@echo "Clean complete!"

# Clean build artifacts and output files
clean-all: clean
	@echo "Removing output files..."
	@rm -rf frames/*.png
	@rm -rf bitmaps/*.bmp
	@rm -rf output/*.mp4
	@echo "All clean!"

# Display help information
help:
	@echo "========================================="
	@echo "Video Processing Pipeline - Build System"
	@echo "========================================="
	@echo ""
	@echo "PREREQUISITES:"
	@echo "  - FFmpeg development libraries (libavcodec, libavformat, etc.)"
	@echo "  - pkg-config"
	@echo "  - STB image headers (for EDD only)"
	@echo ""
	@echo "TARGETS:"
	@echo "  make              - Compile all programs"
	@echo "  make utils        - Compile frame-extract and BMPtoMP4"
	@echo "  make edd          - Compile only EDD"
	@echo "  make clean        - Remove compiled executables"
	@echo "  make clean-all    - Remove executables and output files"
	@echo "  make help         - Show this help message"
	@echo ""
	@echo "USAGE WORKFLOW:"
	@echo "  1. Install FFmpeg libraries:"
	@echo "     brew install ffmpeg pkg-config"
	@echo ""
	@echo "  2. Download STB headers for EDD:"
	@echo "     cd shaders && ./download_stb.sh && cd .."
	@echo ""
	@echo "  3. Compile all programs:"
	@echo "     make"
	@echo ""
	@echo "  4. Place MP4 video in video/ folder"
	@echo ""
	@echo "  5. Run the pipeline:"
	@echo "     cd utils && ./frame-extract"
	@echo "     cd ../shaders && ./EDD"
	@echo "     cd ../utils && ./BMPtoMP4"
	@echo ""
	@echo "  6. Output video will be in output/output.mp4"
	@echo ""
	@echo "DIRECTORY STRUCTURE:"
	@echo "  utils/          - frame-extract and BMPtoMP4 programs"
	@echo "  shaders/        - EDD dithering program"
	@echo "  video/          - Input MP4 videos"
	@echo "  frames/         - Extracted PNG frames (640x350)"
	@echo "  bitmaps/        - Dithered 1-bit BMP files"
	@echo "  output/         - Final processed MP4 video"
	@echo ""