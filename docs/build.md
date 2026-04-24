# VideoComparer 构建说明

## 依赖
- Qt 6：`Core`、`Widgets`、`OpenGL`、`OpenGLWidgets`、`Test`
- FFmpeg：`avformat`、`avcodec`、`avutil`、`swscale`
- CMake 3.24+
- Windows + vcpkg + Visual Studio 2019/2022 工具链
- 如果使用 vcpkg，请先设置 `VCPKG_ROOT`，让 CMake 预设能够找到本地的 toolchain 文件

## 构建
```powershell
cmake --preset vs2019-x64
cmake --build --preset debug
ctest --test-dir build -C Debug --output-on-failure
```

## 当前工程结构
- `include/videocomparer/common`: 公共类型、日志、FFmpeg RAII、限长队列
- `include/videocomparer/decoder`: 精准解码器与时间基换算
- `include/videocomparer/render`: OpenGL YUV420P 双路渲染
- `include/videocomparer/controller`: 双线程同步控制
- `src/app`: 主窗口与入口
- `assets/shaders`: GLSL Shader
- `tests`: 基础单元测试
