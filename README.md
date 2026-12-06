# ImageEditor

Cross-platform C++17 / Qt6 Widgets desktop application for algorithmic image processing.

## Requirements

- CMake >= 3.20
- Ninja
- C++17 compiler (MSVC 2022/2026 on Windows, GCC/Clang on Linux/macOS)
- Qt 6.8 (`Core`, `Gui`, `Widgets`, `Concurrent`, optional `Core5Compat`)

## Build (Windows MSVC + Ninja)

```powershell
cmake --preset windows-msvc-debug
cmake --build --preset windows-msvc-debug
```

## Build (Linux / macOS)

```bash
cmake --preset linux-debug
cmake --build --preset linux-debug
```
