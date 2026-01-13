# cmake_minimum_required(VERSION 3.12)
# set(CMAKE_TOOLCHAIN_FILE /home/liyujie/opencv/toolchain.cmake)
# project(ocr_detector LANGUAGES CXX)

# add_compile_options(-frtti -fexceptions -std=c++14)
# set(CMAKE_CXX_STANDARD 14)
# set(CMAKE_CXX_STANDARD_REQUIRED ON)

# # Python
# set(PYTHON_INCLUDE_DIR "/home/liyujie/lubancat/arm_python_3.10.12/include/python3.10")
# set(PYTHON_LIBRARY "/home/liyujie/lubancat/arm_python_3.10.12/lib/libpython3.10.so")

# #RKNN SDK
# set(RKNN_SDK_PATH /home/liyujie/lubancat/rknn_sdk)

# # Qt
# # set(Qt5_DIR /home/liyujie/lubancat/qt_install/qt-everywhere-src-5.15.17/ext/lib/cmake/Qt5)
# # set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE NEVER)
# # find_package(Qt5 REQUIRED COMPONENTS Core)

# # OpenCV / ZMQ
# set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
# set(OpenCV_DIR /home/liyujie/lubancat/opencv_install/share/OpenCV)
# find_package(OpenCV REQUIRED COMPONENTS core imgproc highgui)
# set(ZeroMQ_DIR /home/liyujie/lubancat/zmq_install/lib/cmake/ZeroMQ)
# find_package(ZeroMQ REQUIRED)

# file(GLOB_RECURSE SRC_FILES
#     CONFIGURE_DEPENDS
#     main.cpp
#     common/src/*.cpp
#     server/src/*.cpp
#     capture/src/*.cpp
#     dectector/src/*.cpp
# )

# add_executable(${PROJECT_NAME} ${SRC_FILES})

# LIST(FILTER SRC_FILES EXCLUDE REGEX "CMakeFiles/.*\\.cpp$")

# target_sources(${PROJECT_NAME} PRIVATE ${SRC_FILES})

# target_include_directories(${PROJECT_NAME} PRIVATE
#     ${CMAKE_CURRENT_SOURCE_DIR}/include               
#     ${CMAKE_CURRENT_SOURCE_DIR}/common/include        
#     ${CMAKE_CURRENT_SOURCE_DIR}/server/include
#     ${CMAKE_CURRENT_SOURCE_DIR}/capture/include
#     ${CMAKE_CURRENT_SOURCE_DIR}/dectector/include
#     /home/liyujie/lubancat/opencv_install/include
#     /home/liyujie/lubancat/zmq_install/include
#     /home/liyujie/lubancat/ffmpeg_install/include
#     /home/liyujie/lubancat/stb_image/include
#     /home/liyujie/lubancat/jpeg_turbo/include
#     /home/liyujie/lubancat/librga/include
#     ${PYTHON_INCLUDE_DIR}
#     /home/liyujie/lubancat/arm_python_3.10.12/include/numpy
#     ${RKNN_SDK_PATH}/include
# )

# target_link_directories(${PROJECT_NAME} PRIVATE
#     /home/liyujie/lubancat/opencv_install/lib
#     /home/liyujie/lubancat/zmq_install/lib
#     /home/liyujie/lubancat/ffmpeg_install/lib
#     /home/liyujie/lubancat/arm_python_3.10.12/config/config-3.10-aarch64-linux-gnu
#     /home/liyujie/lubancat/arm_python_3.10.12/lib
#     /home/liyujie/lubancat/jpeg_turbo/lib 
#     /home/liyujie/lubancat/librga/lib 
#     ${RKNN_SDK_PATH}/lib
# )

# target_link_libraries(${PROJECT_NAME} PRIVATE
#     # Qt5::Core 
#     opencv_core
#     opencv_imgproc
#     opencv_highgui 
#     ${ZeroMQ_LIBRARIES} 
#     ${PYTHON_LIBRARY}
#     zmq
#     avcodec
#     avformat
#     swscale
#     avutil
#     x264
#     z
#     stdc++fs
#     pthread
#     dl
#     rt
#     v4l2
#     rknnrt
#     turbojpeg
#     rga
# )

# target_link_options(${PROJECT_NAME} PRIVATE
#     -Wl,--start-group -Wl,--end-group
#     -fno-gnu-unique -Wl,--no-as-needed
#     # -static-libstdc++
# )

# install(TARGETS ${PROJECT_NAME} DESTINATION /home/liyujie/projects_lubancat/face_recognition)


cmake_minimum_required(VERSION 3.12)
set(CMAKE_TOOLCHAIN_FILE /home/liyujie/3rdparty/toolchain.cmake)
project(ocr_detector LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
add_compile_options(-fexceptions -frtti)

file(GLOB_RECURSE SRC_FILES
    CONFIGURE_DEPENDS
    main.cpp
    common/src/*.cpp
    server/src/*.cpp
    capture/src/*.cpp
    dectector/src/*.cpp
)

add_executable(${PROJECT_NAME} ${SRC_FILES})

set(AARCH64_SDK_ROOT /home/liyujie/3rdparty/aarch64)

# opencv
set(OPENCV_VERSION 3.4.5)
set(OPENCV_ROOT ${AARCH64_SDK_ROOT}/opencv/${OPENCV_VERSION})
set(OPENCV_INCLUDE_DIR ${OPENCV_ROOT}/include)
set(OPENCV_LIB_DIR     ${OPENCV_ROOT}/lib)

# ffmpeg
set(FFMPEG_VERSION 4.4.1)
set(FFMPEG_ROOT ${AARCH64_SDK_ROOT}/ffmpeg/${FFMPEG_VERSION})
set(FFMPEG_INCLUDE_DIR ${FFMPEG_ROOT}/include)
set(FFMPEG_LIB_DIR     ${FFMPEG_ROOT}/lib)

# python
# set(PYTHON_VERSION 3.10.12)
# set(PYTHON_ROOT ${AARCH64_SDK_ROOT}/python/${PYTHON_VERSION})
# set(PYTHON_INCLUDE_DIR ${PYTHON_ROOT}/include/python3.10)
# set(PYTHON_LIB_DIR  ${PYTHON_ROOT}/lib)

# qt
set(QT_VERSION 5.15.17)
set(QT_ROOT ${AARCH64_SDK_ROOT}/qt/${QT_VERSION})
set(QT_INCLUDE_DIR ${QT_ROOT}/include)
set(QT_LIB_DIR     ${QT_ROOT}/lib)

# zmq
set(ZMQ_ROOT ${AARCH64_SDK_ROOT}/zmq)
set(ZMQ_INCLUDE_DIR ${ZMQ_ROOT}/include)
set(ZMQ_LIB_DIR     ${ZMQ_ROOT}/lib)

# rknn
set(RKNN_ROOT ${AARCH64_SDK_ROOT}/rknn)
set(RKNN_INCLUDE_DIR ${RKNN_ROOT}/include)
set(RKNN_LIB_DIR     ${RKNN_ROOT}/lib)

# rga
set(RGA_ROOT ${AARCH64_SDK_ROOT}/rga)
set(RGA_INCLUDE_DIR ${RGA_ROOT}/include)
set(RGA_LIB_DIR     ${RGA_ROOT}/lib)

# jpeg
set(JPEG_ROOT ${AARCH64_SDK_ROOT}/jpeg)
set(JPEG_INCLUDE_DIR ${JPEG_ROOT}/include)
set(JPEG_LIB_DIR     ${JPEG_ROOT}/lib)

# stb_image
set(STB_IMAGE_INCLUDE_DIR ${AARCH64_SDK_ROOT}/stb_image/include)

target_include_directories(${PROJECT_NAME} PRIVATE
    ${OPENCV_INCLUDE_DIR}
    ${FFMPEG_INCLUDE_DIR}
    #${PYTHON_INCLUDE_DIR}
    ${QT_INCLUDE_DIR}
    ${ZMQ_INCLUDE_DIR}
    ${RKNN_INCLUDE_DIR}
    ${RGA_INCLUDE_DIR}
    ${JPEG_INCLUDE_DIR}
    ${STB_IMAGE_INCLUDE_DIR}

    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/common/include
    ${CMAKE_CURRENT_SOURCE_DIR}/server/include
    ${CMAKE_CURRENT_SOURCE_DIR}/capture/include
    ${CMAKE_CURRENT_SOURCE_DIR}/dectector/include
)

target_link_directories(${PROJECT_NAME} PRIVATE
    ${OPENCV_LIB_DIR}
    ${FFMPEG_LIB_DIR}
    #${PYTHON_LIB_DIR}
    ${QT_LIB_DIR}
    ${ZMQ_LIB_DIR}
    ${RKNN_LIB_DIR}
    ${RGA_LIB_DIR}
    ${JPEG_LIB_DIR}

)

target_link_libraries(${PROJECT_NAME} PRIVATE
    # opencv
    opencv_core
    opencv_imgproc
    opencv_highgui
    opencv_videoio
    opencv_imgcodecs
    # ffmepg
    avcodec
    avformat
    avutil
    swscale
    # python
    #python3.10
    # qt
    Qt5Core
    # zmq
    zmq
    # rknn
    rknnrt
    # rga
    rga
    # jpeg
    turbojpeg
    # sys
    pthread
    dl
    rt
    z
    v4l2
    stdc++fs

)

target_link_options(${PROJECT_NAME} PRIVATE
    -Wl,--no-as-needed
)
