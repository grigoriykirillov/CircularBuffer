<div align="center">

# Circular Buffer

[![CI](https://github.com/grigoriykirillov/CircularBuffer/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/grigoriykirillov/CircularBuffer/actions/workflows/ci.yml)
![C++17](https://img.shields.io/badge/C%2B%2B-17-00599C?style=flat-square&logo=cplusplus&logoColor=white)
![Header-only](https://img.shields.io/badge/library-header--only-087F73?style=flat-square)
![CMake](https://img.shields.io/badge/build-CMake-064F8C?style=flat-square&logo=cmake&logoColor=white)
![Google Test](https://img.shields.io/badge/tests-Google%20Test-5C4B8A?style=flat-square)
[![License: MIT](https://img.shields.io/badge/license-MIT-357A38?style=flat-square)](LICENSE)

</div>

Circular Buffer is a header-only C++17 library for telemetry collectors, event logs, and live dashboards. It supports move-only types, custom allocators, and random-access iterators. The library depends only on the C++ standard library.

## Choose a capacity policy

A frame time monitor receives five readings in milliseconds. Both buffers start with three slots.

| Frame time | Fixed buffer | Growing buffer |
| ---: | :--- | :--- |
| 16 ms | `16` | `16` |
| 18 ms | `16 18` | `16 18` |
| 15 ms | `16 18 15` | `16 18 15` |
| 21 ms | `18 15 21` | `16 18 15 21` |
| 17 ms | `15 21 17` | `16 18 15 21 17` |

- **Fixed capacity.** Use `circular_buffer<int> frames(3);` for a live display. When the buffer is full, adding a reading at either end evicts one from the opposite end in constant time.
- **Growing capacity.** Use `circular_buffer<int, true> frames(3);` to record the entire session. The fourth reading doubles the capacity from three to six. Adding a reading takes amortized constant time.

Both modes support constant-time removal at either end.

## C++17 and STL compatibility

The library requires **C++17 or newer**. It uses `if constexpr` and C++17 type traits. Iterators follow logical order across the wrap point, so algorithms such as `std::sort` work directly on the buffer.

Both modes meet the C++17 `Container` and `ReversibleContainer` requirements. Mutable and const iterators meet `LegacyRandomAccessIterator` and support `constexpr` arithmetic and traversal.

- Both modes meet the **`AllocatorAwareContainer`** requirements.
- **`SequenceContainer`** is satisfied in growing mode. Fixed mode provides the same C++17 operations with one key difference. Inserting into a full buffer evicts existing elements.

## Quick start

Create a project directory and save this example as `main.cpp`. It prints the three most recent frame times from oldest to newest.

```cpp
#include <circular_buffer.hpp>
#include <iostream>

int main() {
    circular_buffer<int> frames(3);

    for (int ms : {16, 18, 15, 21, 17}) {
        frames.push_back(ms);
    }

    for (int ms : frames) {
        std::cout << ms << " ms\n";
    }
}
```

### CMake integration

Save the following as `CMakeLists.txt` alongside `main.cpp`. CMake downloads the library during configuration. The `circular_buffer::circular_buffer` target provides the include path and the C++17 requirement.

```cmake
cmake_minimum_required(VERSION 3.24)
project(frame_monitor LANGUAGES CXX)

include(FetchContent)
FetchContent_Declare(
    circular_buffer
    GIT_REPOSITORY https://github.com/grigoriykirillov/CircularBuffer.git
    GIT_TAG main
)
FetchContent_MakeAvailable(circular_buffer)

add_executable(frame_monitor main.cpp)
target_link_libraries(frame_monitor PRIVATE circular_buffer::circular_buffer)
```

### Run the example

On Ubuntu, use Git, CMake 3.24 or newer, Make, and a C++17 compiler. Run these commands from the example directory.

```bash
cmake -S . -B build
cmake --build build --parallel
./build/frame_monitor
```

**Expected output**

```text
15 ms
21 ms
17 ms
```

## Build and test the library

Run these commands from the root of the Circular Buffer repository. CMake downloads Google Test if it cannot find a local installation.

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

All **65 Google Tests** passed in a local C++17 build with ASan and UBSan. LLVM measured **93.55% line coverage** and **81.70% branch coverage** for `circular_buffer.hpp`. The Clang sanitizer job in GitHub Actions publishes the HTML report.

## License

Released under the [MIT License](LICENSE).
