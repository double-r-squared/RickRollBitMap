#include <iostream>
#include <string>
#include <iomanip>
#include <sstream>
#include <filesystem>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libswscale/swscale.h>
#include <libavutil/imgutils.h>
}

namespace fs = std::filesystem;

bool saveFrameAsPNG(AVFrame* frame, int width, int height, int frameNumber, const std::string& outputDir) {
    // Construct output filename
    std::ostringstream filename;
    filename << outputDir << "/frame_" << std::setw(6) << std::setfill('0') << frameNumber << ".png";
    
    // Use FFmpeg to encode and save as PNG
    const AVCodec* pngCodec = avcodec_find_encoder(AV_CODEC_ID_PNG);
    if (!pngCodec) {
        std::cerr << "PNG codec not found" << std::endl;
        return false;
    }
    
    AVCodecContext* pngContext = avcodec_alloc_context3(pngCodec);
    if (!pngContext) {
        std::cerr << "Could not allocate PNG codec context" << std::endl;
        return false;
    }
    
    pngContext->width = width;
    pngContext->height = height;
    pngContext->pix_fmt = AV_PIX_FMT_RGB24;
    pngContext->time_base = {1, 25};
    
    if (avcodec_open2(pngContext, pngCodec, nullptr) < 0) {
        std::cerr << "Could not open PNG codec" << std::endl;
        avcodec_free_context(&pngContext);
        return false;
    }
    
    // Set frame properties to match codec context
    frame->width = width;
    frame->height = height;
    frame->format = AV_PIX_FMT_RGB24;
    
    AVPacket* pkt = av_packet_alloc();
    int ret = avcodec_send_frame(pngContext, frame);
    if (ret < 0) {
        std::cerr << "Error sending frame to encoder" << std::endl;
        av_packet_free(&pkt);
        avcodec_free_context(&pngContext);
        return false;
    }
    
    ret = avcodec_receive_packet(pngContext, pkt);
    if (ret < 0) {
        std::cerr << "Error receiving packet from encoder" << std::endl;
        av_packet_free(&pkt);
        avcodec_free_context(&pngContext);
        return false;
    }
    
    // Write to file
    FILE* file = fopen(filename.str().c_str(), "wb");
    if (!file) {
        std::cerr << "Could not open output file: " << filename.str() << std::endl;
        av_packet_free(&pkt);
        avcodec_free_context(&pngContext);
        return false;
    }
    
    fwrite(pkt->data, 1, pkt->size, file);
    fclose(file);
    
    av_packet_free(&pkt);
    avcodec_free_context(&pngContext);
    
    return true;
}

int main(int, char**) {
    std::string videoDir = "../video";
    std::string outputDir = "../frames";
    
    // Find the first MP4 file in the video directory
    std::string inputFile;
    try {
        for (const auto& entry : fs::directory_iterator(videoDir)) {
            if (entry.path().extension() == ".mp4" || entry.path().extension() == ".MP4") {
                inputFile = entry.path().string();
                break;
            }
        }
    } catch (const std::exception& e) {
        std::cerr << "Error scanning video directory: " << e.what() << std::endl;
        return 1;
    }
    
    if (inputFile.empty()) {
        std::cerr << "No MP4 file found in " << videoDir << std::endl;
        return 1;
    }
    
    std::cout << "Processing video: " << inputFile << std::endl;
    
    // Create output directory if it doesn't exist
    fs::create_directories(outputDir);
    
    // Open video file
    AVFormatContext* formatContext = nullptr;
    if (avformat_open_input(&formatContext, inputFile.c_str(), nullptr, nullptr) != 0) {
        std::cerr << "Could not open video file: " << inputFile << std::endl;
        return 1;
    }
    
    // Retrieve stream information
    if (avformat_find_stream_info(formatContext, nullptr) < 0) {
        std::cerr << "Could not find stream information" << std::endl;
        avformat_close_input(&formatContext);
        return 1;
    }
    
    // Find the video stream
    int videoStreamIndex = -1;
    AVCodecParameters* codecParameters = nullptr;
    const AVCodec* codec = nullptr;
    
    for (unsigned int i = 0; i < formatContext->nb_streams; i++) {
        codecParameters = formatContext->streams[i]->codecpar;
        codec = avcodec_find_decoder(codecParameters->codec_id);
        
        if (codecParameters->codec_type == AVMEDIA_TYPE_VIDEO) {
            videoStreamIndex = i;
            break;
        }
    }
    
    if (videoStreamIndex == -1) {
        std::cerr << "Could not find video stream" << std::endl;
        avformat_close_input(&formatContext);
        return 1;
    }
    
    // Set up codec context
    AVCodecContext* codecContext = avcodec_alloc_context3(codec);
    if (!codecContext) {
        std::cerr << "Could not allocate codec context" << std::endl;
        avformat_close_input(&formatContext);
        return 1;
    }
    
    if (avcodec_parameters_to_context(codecContext, codecParameters) < 0) {
        std::cerr << "Could not copy codec parameters to context" << std::endl;
        avcodec_free_context(&codecContext);
        avformat_close_input(&formatContext);
        return 1;
    }
    
    if (avcodec_open2(codecContext, codec, nullptr) < 0) {
        std::cerr << "Could not open codec" << std::endl;
        avcodec_free_context(&codecContext);
        avformat_close_input(&formatContext);
        return 1;
    }
    
    // Allocate frames
    AVFrame* frame = av_frame_alloc();
    AVFrame* frameRGB = av_frame_alloc();
    AVFrame* frameScaled = av_frame_alloc();
    
    if (!frame || !frameRGB || !frameScaled) {
        std::cerr << "Could not allocate frames" << std::endl;
        av_frame_free(&frame);
        av_frame_free(&frameRGB);
        av_frame_free(&frameScaled);
        avcodec_free_context(&codecContext);
        avformat_close_input(&formatContext);
        return 1;
    }
    
    // Target dimensions for output
    const int targetWidth = 640;
    const int targetHeight = 350;
    
    // Allocate buffer for RGB frame (original size)
    int numBytes = av_image_get_buffer_size(AV_PIX_FMT_RGB24, codecContext->width, codecContext->height, 32);
    uint8_t* buffer = (uint8_t*)av_malloc(numBytes * sizeof(uint8_t));
    
    av_image_fill_arrays(frameRGB->data, frameRGB->linesize, buffer, AV_PIX_FMT_RGB24,
                        codecContext->width, codecContext->height, 32);
    
    // Allocate buffer for scaled frame
    int numBytesScaled = av_image_get_buffer_size(AV_PIX_FMT_RGB24, targetWidth, targetHeight, 32);
    uint8_t* bufferScaled = (uint8_t*)av_malloc(numBytesScaled * sizeof(uint8_t));
    
    av_image_fill_arrays(frameScaled->data, frameScaled->linesize, bufferScaled, AV_PIX_FMT_RGB24,
                        targetWidth, targetHeight, 32);
    
    // Initialize SWS context for color conversion (original size)
    struct SwsContext* swsContext = sws_getContext(
        codecContext->width, codecContext->height, codecContext->pix_fmt,
        codecContext->width, codecContext->height, AV_PIX_FMT_RGB24,
        SWS_BILINEAR, nullptr, nullptr, nullptr
    );
    
    // Initialize SWS context for scaling to 640x350
    struct SwsContext* swsScaleContext = sws_getContext(
        codecContext->width, codecContext->height, AV_PIX_FMT_RGB24,
        targetWidth, targetHeight, AV_PIX_FMT_RGB24,
        SWS_BILINEAR, nullptr, nullptr, nullptr
    );
    
    if (!swsContext || !swsScaleContext) {
        std::cerr << "Could not initialize SWS context" << std::endl;
        av_free(buffer);
        av_free(bufferScaled);
        av_frame_free(&frame);
        av_frame_free(&frameRGB);
        av_frame_free(&frameScaled);
        avcodec_free_context(&codecContext);
        avformat_close_input(&formatContext);
        return 1;
    }
    
    // Read frames
    AVPacket* packet = av_packet_alloc();
    int frameNumber = 0;
    
    std::cout << "Extracting frames..." << std::endl;
    
    while (av_read_frame(formatContext, packet) >= 0) {
        if (packet->stream_index == videoStreamIndex) {
            // Decode video frame
            int ret = avcodec_send_packet(codecContext, packet);
            if (ret < 0) {
                std::cerr << "Error sending packet for decoding" << std::endl;
                continue;
            }
            
            while (ret >= 0) {
                ret = avcodec_receive_frame(codecContext, frame);
                if (ret == AVERROR(EAGAIN) || ret == AVERROR_EOF) {
                    break;
                } else if (ret < 0) {
                    std::cerr << "Error during decoding" << std::endl;
                    break;
                }
                
                // Convert to RGB
                sws_scale(swsContext, frame->data, frame->linesize, 0, codecContext->height,
                         frameRGB->data, frameRGB->linesize);
                
                // Scale to 640x350
                sws_scale(swsScaleContext, frameRGB->data, frameRGB->linesize, 0, codecContext->height,
                         frameScaled->data, frameScaled->linesize);
                
                // Save scaled frame as PNG
                if (saveFrameAsPNG(frameScaled, targetWidth, targetHeight, frameNumber, outputDir)) {
                    frameNumber++;
                    if (frameNumber % 10 == 0) {
                        std::cout << "Extracted " << frameNumber << " frames..." << std::endl;
                    }
                }
            }
        }
        av_packet_unref(packet);
    }
    
    std::cout << "Extraction complete! Total frames: " << frameNumber << std::endl;
    std::cout << "All frames scaled to 640x350 pixels" << std::endl;
    
    // Cleanup
    av_packet_free(&packet);
    av_free(buffer);
    av_free(bufferScaled);
    av_frame_free(&frame);
    av_frame_free(&frameRGB);
    av_frame_free(&frameScaled);
    sws_freeContext(swsContext);
    sws_freeContext(swsScaleContext);
    avcodec_free_context(&codecContext);
    avformat_close_input(&formatContext);
    
    return 0;
}