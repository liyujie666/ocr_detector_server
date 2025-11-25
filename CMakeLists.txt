cmake_minimum_required(VERSION 3.10)
set(CMAKE_TOOLCHAIN_FILE /home/liyujie/opencv/toolchain.cmake)
project(face_recognition LANGUAGES CXX)

add_compile_options(-frtti -fexceptions -std=c++14)
set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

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
)


LIST(FILTER SRC_FILES EXCLUDE REGEX "CMakeFiles/.*\\.cpp$")

target_sources(${PROJECT_NAME} PRIVATE ${SRC_FILES})

target_include_directories(${PROJECT_NAME} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include               
    ${CMAKE_CURRENT_SOURCE_DIR}/common/include        
    ${CMAKE_CURRENT_SOURCE_DIR}/server/include
    ${CMAKE_CURRENT_SOURCE_DIR}/capture/include
    /home/liyujie/lubancat/opencv_install/include
    /home/liyujie/lubancat/zmq_install/include
    /home/liyujie/lubancat/ffmpeg_include/include
)

target_link_directories(${PROJECT_NAME} PRIVATE
    /home/liyujie/lubancat/opencv_install/lib
    /home/liyujie/lubancat/zmq_install/lib
    /home/liyujie/lubancat/ffmpeg_install/lib
)

target_link_libraries(${PROJECT_NAME} PRIVATE
    Qt5::Core 
    opencv_core
    opencv_imgproc
    opencv_highgui 
    opencv_face
    ${ZeroMQ_LIBRARIES} 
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
)

target_link_options(${PROJECT_NAME} PRIVATE
    -Wl,--start-group -Wl,--end-group
    -fno-gnu-unique -Wl,--no-as-needed
    # -static-libstdc++

)

install(TARGETS ${PROJECT_NAME} DESTINATION /home/liyujie/projects_lubancat/face_recognition)