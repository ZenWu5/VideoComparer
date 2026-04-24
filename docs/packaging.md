# VideoComparer 打包说明

## 推荐方式
给别人分发时，优先打 `Release` 便携包，不要直接发 `Debug` 目录。

## 命令
```powershell
cmake --preset vs2019-x64
cmake --build --preset release
cmake --build build --config Release --target bundle_portable
```

如果使用 vcpkg，请先设置 `VCPKG_ROOT`，否则预设无法定位 toolchain 文件。

## 产物
打包目录会生成在：
`build/portable/Release/VideoComparer`

这个目录里会包含：
- `videocomparer_app.exe`
- Qt 运行时 DLL
- FFmpeg DLL
- `platforms/`
- `assets/shaders/`
- `qt.conf`

把整个 `VideoComparer` 文件夹压缩后发给别人即可，不要只发 exe。

## 给对方的使用方式
- 解压整个文件夹
- 双击 `videocomparer_app.exe`
- 保持 `platforms` 和 `assets` 文件夹与 exe 同级
