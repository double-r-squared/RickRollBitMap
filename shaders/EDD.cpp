#include <iostream>
#include <string>
#include <vector>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <cstring>

#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image.h"
#include "stb_image_write.h"

namespace fs = std::filesystem;

// BMP file header structures
#pragma pack(push, 1)
struct BMPFileHeader {
    uint16_t fileType{0x4D42};  // File type always BM (0x4D42)
    uint32_t fileSize{0};        // Size of the file in bytes
    uint16_t reserved1{0};       // Reserved, always 0
    uint16_t reserved2{0};       // Reserved, always 0
    uint32_t offsetData{0};      // Start position of pixel data
};

struct BMPInfoHeader {
    uint32_t size{40};              // Size of this header (40 bytes)
    int32_t width{0};               // Width of bitmap in pixels
    int32_t height{0};              // Height of bitmap in pixels
    uint16_t planes{1};             // Number of color planes
    uint16_t bitCount{1};           // Bits per pixel (1 for monochrome)
    uint32_t compression{0};        // Compression type (0 = uncompressed)
    uint32_t sizeImage{0};          // Image size (can be 0 for uncompressed)
    int32_t xPixelsPerMeter{0};     // Horizontal resolution
    int32_t yPixelsPerMeter{0};     // Vertical resolution
    uint32_t colorsUsed{2};         // Number of colors in palette
    uint32_t colorsImportant{2};    // Important colors
};

struct RGBQuad {
    uint8_t blue;
    uint8_t green;
    uint8_t red;
    uint8_t reserved{0};
};
#pragma pack(pop)

class ErrorDiffusionDithering {
private:
    int width;
    int height;
    std::vector<float> grayData;
    
    // Convert RGB to grayscale using luminance weights
    float rgbToGray(uint8_t r, uint8_t g, uint8_t b) {
        return 0.299f * r + 0.587f * g + 0.114f * b;
    }
    
    // Floyd-Steinberg error diffusion
    void floydSteinbergDither() {
        for (int y = 0; y < height; y++) {
            for (int x = 0; x < width; x++) {
                int idx = y * width + x;
                float oldPixel = grayData[idx];
                float newPixel = (oldPixel > 127.5f) ? 255.0f : 0.0f;
                grayData[idx] = newPixel;
                
                float error = oldPixel - newPixel;
                
                // Distribute error to neighboring pixels
                // Right pixel (x+1, y) gets 7/16 of error
                if (x + 1 < width) {
                    grayData[idx + 1] += error * 7.0f / 16.0f;
                }
                
                // Bottom-left pixel (x-1, y+1) gets 3/16 of error
                if (y + 1 < height && x - 1 >= 0) {
                    grayData[idx + width - 1] += error * 3.0f / 16.0f;
                }
                
                // Bottom pixel (x, y+1) gets 5/16 of error
                if (y + 1 < height) {
                    grayData[idx + width] += error * 5.0f / 16.0f;
                }
                
                // Bottom-right pixel (x+1, y+1) gets 1/16 of error
                if (y + 1 < height && x + 1 < width) {
                    grayData[idx + width + 1] += error * 1.0f / 16.0f;
                }
            }
        }
    }
    
public:
    ErrorDiffusionDithering(const uint8_t* imageData, int w, int h, int channels) 
        : width(w), height(h) {
        grayData.resize(width * height);
        
        // Convert to grayscale
        for (int i = 0; i < width * height; i++) {
            if (channels >= 3) {
                grayData[i] = rgbToGray(
                    imageData[i * channels],
                    imageData[i * channels + 1],
                    imageData[i * channels + 2]
                );
            } else {
                grayData[i] = imageData[i * channels];
            }
        }
    }
    
    bool ditherAndSaveBMP(const std::string& outputPath) {
        // Apply Floyd-Steinberg dithering
        floydSteinbergDither();
        
        // Calculate row size (must be multiple of 4 bytes)
        int rowSize = ((width + 31) / 32) * 4;
        int imageSize = rowSize * height;
        
        // Create BMP headers
        BMPFileHeader fileHeader;
        BMPInfoHeader infoHeader;
        
        fileHeader.offsetData = sizeof(BMPFileHeader) + sizeof(BMPInfoHeader) + 2 * sizeof(RGBQuad);
        fileHeader.fileSize = fileHeader.offsetData + imageSize;
        
        infoHeader.width = width;
        infoHeader.height = height;
        infoHeader.sizeImage = imageSize;
        
        // Color palette (black and white)
        RGBQuad palette[2];
        palette[0] = {0, 0, 0, 0};      // Black
        palette[1] = {255, 255, 255, 0}; // White
        
        // Open output file
        std::ofstream file(outputPath, std::ios::binary);
        if (!file) {
            std::cerr << "Could not create output file: " << outputPath << std::endl;
            return false;
        }
        
        // Write headers
        file.write(reinterpret_cast<const char*>(&fileHeader), sizeof(fileHeader));
        file.write(reinterpret_cast<const char*>(&infoHeader), sizeof(infoHeader));
        file.write(reinterpret_cast<const char*>(palette), sizeof(palette));
        
        // Write pixel data (bottom to top, as per BMP format)
        std::vector<uint8_t> rowData(rowSize, 0);
        
        for (int y = height - 1; y >= 0; y--) {
            std::fill(rowData.begin(), rowData.end(), 0);
            
            for (int x = 0; x < width; x++) {
                int idx = y * width + x;
                if (grayData[idx] > 127.5f) {
                    // Set bit to 1 for white
                    int bytePos = x / 8;
                    int bitPos = 7 - (x % 8);
                    rowData[bytePos] |= (1 << bitPos);
                }
            }
            
            file.write(reinterpret_cast<const char*>(rowData.data()), rowSize);
        }
        
        file.close();
        return true;
    }
};

int main() {
    std::string framesDir = "../frames";
    std::string bitmapsDir = "../bitmaps";
    
    // Create output directory
    fs::create_directories(bitmapsDir);
    
    // Get list of PNG files
    std::vector<std::string> pngFiles;
    try {
        for (const auto& entry : fs::directory_iterator(framesDir)) {
            if (entry.path().extension() == ".png" || entry.path().extension() == ".PNG") {
                pngFiles.push_back(entry.path().string());
            }
        }
    } catch (const std::exception& e) {
        std::cerr << "Error scanning frames directory: " << e.what() << std::endl;
        return 1;
    }
    
    if (pngFiles.empty()) {
        std::cerr << "No PNG files found in " << framesDir << std::endl;
        return 1;
    }
    
    // Sort files to process in order
    std::sort(pngFiles.begin(), pngFiles.end());
    
    std::cout << "Found " << pngFiles.size() << " frames to process" << std::endl;
    std::cout << "Applying Floyd-Steinberg error diffusion dithering..." << std::endl;
    
    int processed = 0;
    for (const auto& inputPath : pngFiles) {
        // Load image
        int width, height, channels;
        uint8_t* imageData = stbi_load(inputPath.c_str(), &width, &height, &channels, 0);
        
        if (!imageData) {
            std::cerr << "Failed to load: " << inputPath << std::endl;
            continue;
        }
        
        // Get filename without extension
        std::string filename = fs::path(inputPath).stem().string();
        std::string outputPath = bitmapsDir + "/" + filename + ".bmp";
        
        // Apply error diffusion dithering and save
        ErrorDiffusionDithering edd(imageData, width, height, channels);
        if (edd.ditherAndSaveBMP(outputPath)) {
            processed++;
            if (processed % 10 == 0) {
                std::cout << "Processed " << processed << " / " << pngFiles.size() << " frames..." << std::endl;
            }
        }
        
        stbi_image_free(imageData);
    }
    
    std::cout << "Complete! Processed " << processed << " frames" << std::endl;
    std::cout << "1-bit bitmaps saved to: " << bitmapsDir << std::endl;
    
    return 0;
}