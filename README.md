# YouKeep

**Version:** 1.0.0
**Application:** YouKeep
**Platforms:** Windows 7 and newer, including Windows 8.x, Windows 10 and 11(ALL VERSIONS)
**Language:** C++17 (C++ version 2017)
**Interface:** uses the native Windows Win32 API

## About

YouKeep is a native Windows desktop applications designed to download authorized YouTube videos and produce MP4 files.

## Features 

- Native Windows GUI
- YouTube URL input
- Eight (8) resolution selections, including 144p, 240p, 360p, 480p, 720p HD, 1080p FHD, 1440p QHD, 2160p 4K UHD.
- Download directory selection
- Video and audio merging
- Error notifications

## Project Structure

    YouKeep/
    |----CMakeLists.txt
    |----README.md
    |----.gitignore
    |----include/
    |   |-----resource.h
    |   |_____app_config.h
    |----src/
    |   |_____main.cpp
    |----resources/
    |   |_____app.rc
    |----tools/
        |-----yt-dlp.exe
        |_____ffmpeg.exe

## Requirements

- Windows 7 or newer
- A C++17 compiler
- CMake version 3.16 or newer
- MinGW-w64 or MSVC
- I recommend Ninja
- yt-dlp.exe
- ffmpeg.exe

The external tools MUST be compatible with the Windows version and architecture being targeted.

## Building with MinGW-w64

Open the appropriate MSYS2 MinGW terminal.

Configure:

``` cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release ``` 

Compile:

``` cmake --build build ```

## Runtime installation

Place the required tools alongside the application:

build/
|-----YouKeep.exe
|_____tools/
    |-----yt-dlp.exe
    |_____ffmpeg.exe


## Running

``` ./build/YouKeep.exe ```

## Version information

Product: YouKeep
Version: 1.0.0
Executable: YouKeep.exe
Output: MP4

## Compatibility

This application uses the Windows 7 Win32 API baseline.

The compiler runtime and external dependencies must also support the target OS.

## Legal Notice

Users are responsible for ensuring that they have permission to download and use the videos they process.

YouKeep is not affiliated in any way with, or endorsed by YouTube.