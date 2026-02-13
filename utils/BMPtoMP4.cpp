#include <iostream>
#include <string>
#include <vector>
#include <algorithm>
#include <filesystem>
#include <fstream>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libswscale/swscale.h>
#include <libavutil/imgutils.h>
#include <libavutil/opt.h>
}

namespace fs = std::filesystem;

// BMP file header structures
#pragma pack(push, 1)
struct BMPFileHeader {
    uint16_t fileType;
    uint32_t fileSize;
    uint16_t reserved1;
    uint16_t reserved2;
    uint32_t offsetData;
};

struct BMPInfoHeader {
    uint32_t size;
    int32_t width;
    int32_t height;
    uint16_t planes;
    uint16_t bitCount;
    uint32_t compression;
    uint32_t sizeImage;
    int32_t xPixelsPerMeter;
    int32_t yPixelsPerMeter;
    uint32_t colorsUsed;
    uint32_t colorsImportant;
};

struct RGBQuad {
    uint8_t blue;
    uint8_t green;
    uint8_t red;
    uint8_t reserved;
};
#pragma pack(pop)

class BMPReader {
private:
    int width;
    int height;
    std::vector<uint8_t> pixelData;
    
public:
    bool loadBMP(const std::string& filename) {
        std::ifstream file(filename, std::ios::binary);
        if (!file) {
            std::cerr << "Could not open BMP file: " << filename << std::endl;
            return false;
        }
        
        BMPFileHeader fileHeader;
        BMPInfoHeader infoHeader;
        
        file.read(reinterpret_cast<char*>(&fileHeader), sizeof(fileHeader));
        file.read(reinterpret_cast<char*>(&infoHeader), sizeof(infoHeader));
        
        if (fileHeader.fileType != 0x4D42) {
            std::cerr << "Not a valid BMP file: " << filename << std::endl;
            return false;
        }
        
        width = infoHeader.width;
        height = infoHeader.height;
        
        // Read palette (for 1-bit BMPs)
        RGBQuad palette[2];
        if (infoHeader.bitCount == 1) {
            file.read(reinterpret_cast<char*>(palette), sizeof(palette));
        }
        
        // Seek to pixel data
        file.seekg(fileHeader.offsetData, std::ios::beg);
        
        // Calculate row size (padded to 4 bytes)
        int rowSize = ((width + 31) / 32) * 4;
        
        // Read pixel data (BMP is stored bottom to top)
        std::vector<uint8_t> rowData(rowSize);
        pixelData.resize(width * height * 3); // RGB format
        
        for (int y = height - 1; y >= 0; y--) {
            file.read(reinterpret_cast<char*>(rowData.data()), rowSize);
            
            for (int x = 0; x < width; x++) {
                int bytePos = x / 8;
                int bitPos = 7 - (x % 8);
                bool isWhite = (rowData[bytePos] >> bitPos) & 1;
                
                int idx = (y * width + x) * 3;
                uint8_t value = isWhite ? 255 : 0;
                pixelData[idx] = value;     // R
                pixelData[idx + 1] = value; // G
                pixelData[idx + 2] = value; // B
            }
        }
        
        file.close();
        return true;
    }
    
    int getWidth() const { return width; }
    int getHeight() const { return height; }
    const uint8_t* getData() const { return pixelData.data(); }
};

class VideoEncoder {
private:
    AVFormatContext* formatContext;
    AVCodecContext* codecContext;
    AVStream* videoStream;
    AVFrame* frame;
    AVPacket* packet;
    SwsContext* swsContext;
    int frameCount;
    
public:
    VideoEncoder() : formatContext(nullptr), codecContext(nullptr), 
                     videoStream(nullptr), frame(nullptr), packet(nullptr),
                     swsContext(nullptr), frameCount(0) {}
    
    ~VideoEncoder() {
        close();
    }
    
    bool open(const std::string& filename, int width, int height, int fps) {
        // Allocate output format context
        avformat_alloc_output_context2(&formatContext, nullptr, nullptr, filename.c_str());
        if (!formatContext) {
            std::cerr << "Could not create output context" << std::endl;
            return false;
        }
        
        // Find H.264 encoder
        const AVCodec* codec = avcodec_find_encoder(AV_CODEC_ID_H264);
        if (!codec) {
            std::cerr << "H.264 codec not found" << std::endl;
            return false;
        }
        
        // Create video stream
        videoStream = avformat_new_stream(formatContext, nullptr);
        if (!videoStream) {
            std::cerr << "Could not create video stream" << std::endl;
            return false;
        }
        
        // Allocate codec context
        codecContext = avcodec_alloc_context3(codec);
        if (!codecContext) {
            std::cerr << "Could not allocate codec context" << std::endl;
            return false;
        }
        
        // Set codec parameters
        codecContext->codec_id = AV_CODEC_ID_H264;
        codecContext->codec_type = AVMEDIA_TYPE_VIDEO;
        codecContext->pix_fmt = AV_PIX_FMT_YUV420P;
        codecContext->width = width;
        codecContext->height = height;
        codecContext->time_base = {1, fps};
        codecContext->framerate = {fps, 1};
        codecContext->gop_size = 10;
        codecContext->max_b_frames = 1;
        
        // Set quality
        av_opt_set(codecContext->priv_data, "preset", "medium", 0);
        av_opt_set(codecContext->priv_data, "crf", "23", 0);
        
        // Some formats require global headers
        if (formatContext->oformat->flags & AVFMT_GLOBALHEADER) {
            codecContext->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;
        }
        
        // Open codec
        if (avcodec_open2(codecContext, codec, nullptr) < 0) {
            std::cerr << "Could not open codec" << std::endl;
            return false;
        }
        
        // Copy codec parameters to stream
        avcodec_parameters_from_context(videoStream->codecpar, codecContext);
        videoStream->time_base = codecContext->time_base;
        
        // Allocate frame
        frame = av_frame_alloc();
        if (!frame) {
            std::cerr << "Could not allocate frame" << std::endl;
            return false;
        }
        
        frame->format = codecContext->pix_fmt;
        frame->width = codecContext->width;
        frame->height = codecContext->height;
        
        if (av_frame_get_buffer(frame, 0) < 0) {
            std::cerr << "Could not allocate frame buffer" << std::endl;
            return false;
        }
        
        // Allocate packet
        packet = av_packet_alloc();
        if (!packet) {
            std::cerr << "Could not allocate packet" << std::endl;
            return false;
        }
        
        // Initialize SWS context for RGB to YUV420P conversion
        swsContext = sws_getContext(
            width, height, AV_PIX_FMT_RGB24,
            width, height, AV_PIX_FMT_YUV420P,
            SWS_BILINEAR, nullptr, nullptr, nullptr
        );
        
        if (!swsContext) {
            std::cerr << "Could not initialize SWS context" << std::endl;
            return false;
        }
        
        // Open output file
        if (!(formatContext->oformat->flags & AVFMT_NOFILE)) {
            if (avio_open(&formatContext->pb, filename.c_str(), AVIO_FLAG_WRITE) < 0) {
                std::cerr << "Could not open output file: " << filename << std::endl;
                return false;
            }
        }
        
        // Write file header
        if (avformat_write_header(formatContext, nullptr) < 0) {
            std::cerr << "Could not write header" << std::endl;
            return false;
        }
        
        return true;
    }
    
    bool addFrame(const uint8_t* rgbData, int width, int height) {
        // Prepare source data
        const uint8_t* srcData[1] = { rgbData };
        int srcLinesize[1] = { width * 3 };
        
        // Convert RGB to YUV420P
        sws_scale(swsContext, srcData, srcLinesize, 0, height,
                 frame->data, frame->linesize);
        
        frame->pts = frameCount++;
        
        // Encode frame
        int ret = avcodec_send_frame(codecContext, frame);
        if (ret < 0) {
            std::cerr << "Error sending frame for encoding" << std::endl;
            return false;
        }
        
        while (ret >= 0) {
            ret = avcodec_receive_packet(codecContext, packet);
            if (ret == AVERROR(EAGAIN) || ret == AVERROR_EOF) {
                break;
            } else if (ret < 0) {
                std::cerr << "Error encoding frame" << std::endl;
                return false;
            }
            
            av_packet_rescale_ts(packet, codecContext->time_base, videoStream->time_base);
            packet->stream_index = videoStream->index;
            
            ret = av_interleaved_write_frame(formatContext, packet);
            av_packet_unref(packet);
            
            if (ret < 0) {
                std::cerr << "Error writing frame" << std::endl;
                return false;
            }
        }
        
        return true;
    }
    
    void close() {
        if (codecContext) {
            // Flush encoder
            avcodec_send_frame(codecContext, nullptr);
            
            while (true) {
                int ret = avcodec_receive_packet(codecContext, packet);
                if (ret == AVERROR_EOF || ret == AVERROR(EAGAIN)) {
                    break;
                }
                if (ret >= 0) {
                    av_packet_rescale_ts(packet, codecContext->time_base, videoStream->time_base);
                    packet->stream_index = videoStream->index;
                    av_interleaved_write_frame(formatContext, packet);
                    av_packet_unref(packet);
                }
            }
        }
        
        if (formatContext) {
            av_write_trailer(formatContext);
            
            if (!(formatContext->oformat->flags & AVFMT_NOFILE)) {
                avio_closep(&formatContext->pb);
            }
        }
        
        if (packet) {
            av_packet_free(&packet);
        }
        if (frame) {
            av_frame_free(&frame);
        }
        if (swsContext) {
            sws_freeContext(swsContext);
        }
        if (codecContext) {
            avcodec_free_context(&codecContext);
        }
        if (formatContext) {
            avformat_free_context(formatContext);
        }
    }
};

int main() {
    std::string bitmapsDir = "../bitmaps";
    std::string outputFile = "../output/output.mp4";
    
    // Get list of BMP files
    std::vector<std::string> bmpFiles;
    try {
        for (const auto& entry : fs::directory_iterator(bitmapsDir)) {
            if (entry.path().extension() == ".bmp" || entry.path().extension() == ".BMP") {
                bmpFiles.push_back(entry.path().string());
            }
        }
    } catch (const std::exception& e) {
        std::cerr << "Error scanning bitmaps directory: " << e.what() << std::endl;
        return 1;
    }
    
    if (bmpFiles.empty()) {
        std::cerr << "No BMP files found in " << bitmapsDir << std::endl;
        return 1;
    }
    
    // Sort files to process in order
    std::sort(bmpFiles.begin(), bmpFiles.end());
    
    std::cout << "Found " << bmpFiles.size() << " bitmap frames" << std::endl;
    
    // Load first frame to get dimensions
    BMPReader firstFrame;
    if (!firstFrame.loadBMP(bmpFiles[0])) {
        std::cerr << "Could not load first frame" << std::endl;
        return 1;
    }
    
    int width = firstFrame.getWidth();
    int height = firstFrame.getHeight();
    int fps = 30; // Default frame rate
    
    std::cout << "Video dimensions: " << width << "x" << height << std::endl;
    std::cout << "Frame rate: " << fps << " fps" << std::endl;
    std::cout << "Creating video..." << std::endl;
    
    // Create output directory
    fs::create_directories("../output");
    
    // Initialize video encoder
    VideoEncoder encoder;
    if (!encoder.open(outputFile, width, height, fps)) {
        std::cerr << "Failed to open video encoder" << std::endl;
        return 1;
    }
    
    // Process each frame
    int processed = 0;
    for (const auto& bmpFile : bmpFiles) {
        BMPReader reader;
        if (!reader.loadBMP(bmpFile)) {
            std::cerr << "Failed to load: " << bmpFile << std::endl;
            continue;
        }
        
        if (!encoder.addFrame(reader.getData(), width, height)) {
            std::cerr << "Failed to encode frame" << std::endl;
            break;
        }
        
        processed++;
        if (processed % 10 == 0) {
            std::cout << "Encoded " << processed << " / " << bmpFiles.size() << " frames..." << std::endl;
        }
    }
    
    encoder.close();
    
    std::cout << "Video creation complete!" << std::endl;
    std::cout << "Output saved to: " << outputFile << std::endl;
    std::cout << "Total frames: " << processed << std::endl;
    std::cout << "Duration: " << (processed / (float)fps) << " seconds" << std::endl;
    
    return 0;
}