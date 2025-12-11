cmake_minimum_required(VERSION 3.12)
set(CMAKE_TOOLCHAIN_FILE /home/liyujie/opencv/toolchain.cmake)
project(face_recognition LANGUAGES CXX)

add_compile_options(-frtti -fexceptions -std=c++14)
set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Python
set(PYTHON_INCLUDE_DIR "/home/liyujie/lubancat/arm_python_3.10.12/include/python3.10")
set(PYTHON_LIBRARY "/home/liyujie/lubancat/arm_python_3.10.12/lib/libpython3.10.so")

#RKNN SDK
set(RKNN_SDK_PATH /home/liyujie/lubancat/rknn_sdk)

# Qt
set(Qt5_DIR /home/liyujie/lubancat/qt_install/qt-everywhere-src-5.15.17/ext/lib/cmake/Qt5)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE NEVER)
find_package(Qt5 REQUIRED COMPONENTS Core)

# OpenCV / ZMQ
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
set(OpenCV_DIR /home/liyujie/lubancat/opencv_install/share/OpenCV)
find_package(OpenCV REQUIRED COMPONENTS core imgproc highgui)
set(ZeroMQ_DIR /home/liyujie/lubancat/zmq_install/lib/cmake/ZeroMQ)
find_package(ZeroMQ REQUIRED)

add_executable(${PROJECT_NAME})

file(GLOB_RECURSE SRC_FILES
     CONFIGURE_DEPENDS
     ${CMAKE_CURRENT_SOURCE_DIR}/main.cpp
     ${CMAKE_CURRENT_SOURCE_DIR}/common/src/*.cpp
     ${CMAKE_CURRENT_SOURCE_DIR}/server/src/*.cpp
     ${CMAKE_CURRENT_SOURCE_DIR}/capture/src/*.cpp
     ${CMAKE_CURRENT_SOURCE_DIR}/dectector/src/*.cpp
)

LIST(FILTER SRC_FILES EXCLUDE REGEX "CMakeFiles/.*\\.cpp$")

target_sources(${PROJECT_NAME} PRIVATE ${SRC_FILES})

target_include_directories(${PROJECT_NAME} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include               
    ${CMAKE_CURRENT_SOURCE_DIR}/common/include        
    ${CMAKE_CURRENT_SOURCE_DIR}/server/include
    ${CMAKE_CURRENT_SOURCE_DIR}/capture/include
    ${CMAKE_CURRENT_SOURCE_DIR}/dectector/include
    /home/liyujie/lubancat/opencv_install/include
    /home/liyujie/lubancat/zmq_install/include
    /home/liyujie/lubancat/ffmpeg_install/include
    /home/liyujie/lubancat/stb_image/include
    /home/liyujie/lubancat/jpeg_turbo/include
    /home/liyujie/lubancat/librga/include
    ${PYTHON_INCLUDE_DIR}
    /home/liyujie/lubancat/arm_python_3.10.12/include/numpy
    ${RKNN_SDK_PATH}/include
)

target_link_directories(${PROJECT_NAME} PRIVATE
    /home/liyujie/lubancat/opencv_install/lib
    /home/liyujie/lubancat/zmq_install/lib
    /home/liyujie/lubancat/ffmpeg_install/lib
    /home/liyujie/lubancat/arm_python_3.10.12/config/config-3.10-aarch64-linux-gnu
    /home/liyujie/lubancat/arm_python_3.10.12/lib
    /home/liyujie/lubancat/jpeg_turbo/lib 
    /home/liyujie/lubancat/librga/lib 
    ${RKNN_SDK_PATH}/lib
)

target_link_libraries(${PROJECT_NAME} PRIVATE
    Qt5::Core 
    opencv_core
    opencv_imgproc
    opencv_highgui 
    ${ZeroMQ_LIBRARIES} 
    ${PYTHON_LIBRARY}
    zmq
    avcodec
    avformat
    swscale
    avutil
    x264
    z
    stdc++fs
    pthread
    dl
    rt
    v4l2
    rknnrt
    turbojpeg
    rga
)

target_link_options(${PROJECT_NAME} PRIVATE
    -Wl,--start-group -Wl,--end-group
    -fno-gnu-unique -Wl,--no-as-needed
    # -static-libstdc++
)

install(TARGETS ${PROJECT_NAME} DESTINATION /home/liyujie/projects_lubancat/face_recognition)