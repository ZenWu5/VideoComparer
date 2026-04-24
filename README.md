# VideoComparer

VideoComparer is a Windows desktop application for comparing two video sources frame by frame with Qt 6, FFmpeg, and OpenGL.

## Requirements
- Windows 10 or newer
- CMake 3.24+
- Visual Studio 2019 or 2022 with the Desktop development with C++ workload
- Qt 6 with Core, Widgets, OpenGL, OpenGLWidgets, and Test
- FFmpeg with avformat, avcodec, avutil, and swscale
- vcpkg, or another setup that can provide Qt and FFmpeg to CMake

## Build
If you use vcpkg, set `VCPKG_ROOT` so the preset can resolve the toolchain file.

```powershell
cmake --preset vs2019-x64
cmake --build --preset debug
ctest --test-dir build -C Debug --output-on-failure
```

## Packaging
```powershell
cmake --preset vs2019-x64
cmake --build --preset release
cmake --build build --config Release --target bundle_portable
```

The portable bundle is generated under `build/portable/Release/VideoComparer`.

## Project Layout
- `include/videocomparer/common`: shared types, logging, FFmpeg RAII, bounded queue
- `include/videocomparer/decoder`: frame-accurate decoder and time-base conversion
- `include/videocomparer/render`: OpenGL YUV420P dual-view renderer
- `include/videocomparer/controller`: synchronized playback controller
- `src/app`: main window and application entry point
- `assets/shaders`: GLSL shaders
- `tests`: unit tests

## License
MIT