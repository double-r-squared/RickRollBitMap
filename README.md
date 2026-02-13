# MP4 to Bitmap

This program extracts all frames from an MP4 video file and saves them as PNG images. then conerts .

## Directory Structure

```
/
├── utils/
│   ├── frame-extract.cpp
│   ├── Makefile
│   └── frame-extract (executable, after compilation)
├── video/
│   └── your_video.mp4
└── frames/
    └── (extracted frames will be saved here)
```

## Prerequisites

You need to have FFmpeg development libraries installed:

### macOS (using Homebrew)
```bash
# Install Homebrew if you don't have it
/bin/bash -c "$(curl -fsSL https://raw.githubusercontent.com/Homebrew/install/HEAD/install.sh)"

# Install FFmpeg and pkg-config
brew install ffmpeg pkg-config
```

### Ubuntu/Debian
```bash
sudo apt-get update
sudo apt-get install libavcodec-dev libavformat-dev libavutil-dev libswscale-dev pkg-config
```

### Fedora/RHEL
```bash
sudo dnf install ffmpeg-devel pkg-config
```

## Compilation

Navigate to the `utils` directory and run:

```bash
cd utils
make
```

This will compile both:
- `frame-extract` - Video frame extractor
- `BMPtoMP4` - Bitmap to video compiler

To compile from the root directory:
```bash
make utils
```

Or compile everything (including EDD):
```bash
make
```

## Usage

### frame-extract

1. Place your MP4 video file in the `video/` directory
2. Run the program from the `utils` directory:
   ```bash
   ./frame-extract
   ```
3. Extracted frames will be saved in the `frames/` directory as:
   - `frame_000000.png`
   - `frame_000001.png`
   - `frame_000002.png`
   - etc.

All frames are automatically scaled to **640x350 pixels** for further processing.

### BMPtoMP4

1. Make sure you have 1-bit BMP files in the `bitmaps/` directory (from running EDD)
2. Run the program from the `utils` directory:
   ```bash
   ./BMPtoMP4
   ```
3. The output video will be saved as `output/output.mp4`

**Video Parameters:**
- Format: MP4 (H.264 codec)
- Frame rate: 30 fps
- Quality: CRF 23 (high quality)
- Resolution: Same as input bitmaps (640x350 if using the full pipeline)

## Notes

- The program will automatically find the first MP4 file in the `video/` directory
- Frames are saved as PNG images with 6-digit numbering
- All frames are scaled to 640x350 resolution regardless of input video size
- Progress updates are displayed every 10 frames
- The `frames/` directory will be created automatically if it doesn't exist

## Cleaning Up

To remove the compiled executable:

```bash
cd utils
make clean
```

## Troubleshooting

If you get compilation errors about missing libraries, make sure FFmpeg development packages are installed correctly.

If you get runtime errors, ensure:
1. Your video file is in the `video/` directory
2. The video file is a valid MP4 file
3. You have write permissions for the `frames/` directory

Pipeline Usage: 
cd utils && ./frame-extract
cd ../shaders && ./EDD
cd ../utils && ./BMPtoMP4
