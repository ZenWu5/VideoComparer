#pragma once

namespace videocomparer
{
enum class DecoderError
{
    Success = 0,
    NotOpen,
    InvalidArgument,
    StreamNotFound,
    CodecOpenFailed,
    SeekFailed,
    DecodeFailed,
    UnsupportedPixelFormat,
    EndOfStream,
    Cancelled
};
}
