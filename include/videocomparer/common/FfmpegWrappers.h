#pragma once

extern "C"
{
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libswscale/swscale.h>
}

#include <memory>

namespace videocomparer
{
struct AVFormatContextDeleter
{
    void operator()(AVFormatContext* context) const noexcept
    {
        if (context != nullptr)
        {
            avformat_close_input(&context);
        }
    }
};

struct AVCodecContextDeleter
{
    void operator()(AVCodecContext* context) const noexcept
    {
        if (context != nullptr)
        {
            avcodec_free_context(&context);
        }
    }
};

struct AVFrameDeleter
{
    void operator()(AVFrame* frame) const noexcept
    {
        if (frame != nullptr)
        {
            av_frame_free(&frame);
        }
    }
};

struct AVPacketDeleter
{
    void operator()(AVPacket* packet) const noexcept
    {
        if (packet != nullptr)
        {
            av_packet_free(&packet);
        }
    }
};

struct SwsContextDeleter
{
    void operator()(SwsContext* context) const noexcept
    {
        if (context != nullptr)
        {
            sws_freeContext(context);
        }
    }
};

using AVFormatContextPtr = std::unique_ptr<AVFormatContext, AVFormatContextDeleter>;
using AVCodecContextPtr = std::unique_ptr<AVCodecContext, AVCodecContextDeleter>;
using AVFramePtr = std::unique_ptr<AVFrame, AVFrameDeleter>;
using AVPacketPtr = std::unique_ptr<AVPacket, AVPacketDeleter>;
using SwsContextPtr = std::unique_ptr<SwsContext, SwsContextDeleter>;
}
