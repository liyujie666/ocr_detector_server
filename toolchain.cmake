# 1. 交叉编译器路径
set(CMAKE_C_COMPILER   /home/liyujie/lubancat/toolchain/aarch64-linux-gnu-12.2.0-64/bin/aarch64-linux-gnu-gcc)
set(CMAKE_CXX_COMPILER /home/liyujie/lubancat/toolchain/aarch64-linux-gnu-12.2.0-64/bin/aarch64-linux-gnu-g++)

# 2. sysroot路径
set(CMAKE_SYSROOT      /home/liyujie/lubancat/sysroot)

# 3. 目标架构
set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR aarch64)
set(CMAKE_SYSTEM_VERSION 1)

# 4. 搜索规则
set(CMAKE_FIND_ROOT_PATH ${CMAKE_SYSROOT})
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)

# 5. C++标准
set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 6. 开发板库目录
set(TARGET_LIB_DIR ${CMAKE_SYSROOT}/usr/lib/aarch64-linux-gnu)
set(TARGET_INC_DIR ${CMAKE_SYSROOT}/usr/include)

# 7. 传递编译器/链接器参数
add_compile_options(-I${TARGET_INC_DIR} -I${TARGET_INC_DIR}/aarch64-linux-gnu)
add_link_options(-L${TARGET_LIB_DIR} "-Wl,-rpath-link=${TARGET_LIB_DIR}")
