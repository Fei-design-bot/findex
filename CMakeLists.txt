cmake_minimum_required(VERSION 3.15)
project(findex CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

add_executable(findex
    src/main.cpp
    src/indexer.cpp
    src/semantic.cpp
)

target_include_directories(findex PRIVATE src)

# Windows(MinGW)下静态链接 C++ 运行库，避免运行时抓错 libstdc++-6.dll
# (常见于装了第三方 Python 发行版的机器，会导致段错误/退出码 127)
# 注意：程序内部统一用 UTF-8，靠 main 里的 SetConsoleCP/OutputCP 把控制台切到 UTF-8，
# 因此不要加 -fexec-charset=GBK，否则源码字面量会变 GBK、与 UTF-8 文件名不匹配。
if(WIN32 AND NOT MSVC)
    target_link_options(findex PRIVATE -static-libgcc -static-libstdc++)
endif()
