# Install script for directory: /home/liyujie/projects_lubancat/face_recognition

# Set the install prefix
if(NOT DEFINED CMAKE_INSTALL_PREFIX)
  set(CMAKE_INSTALL_PREFIX "/usr/local")
endif()
string(REGEX REPLACE "/$" "" CMAKE_INSTALL_PREFIX "${CMAKE_INSTALL_PREFIX}")

# Set the install configuration name.
if(NOT DEFINED CMAKE_INSTALL_CONFIG_NAME)
  if(BUILD_TYPE)
    string(REGEX REPLACE "^[^A-Za-z0-9_]+" ""
           CMAKE_INSTALL_CONFIG_NAME "${BUILD_TYPE}")
  else()
    set(CMAKE_INSTALL_CONFIG_NAME "")
  endif()
  message(STATUS "Install configuration: \"${CMAKE_INSTALL_CONFIG_NAME}\"")
endif()

# Set the component getting installed.
if(NOT CMAKE_INSTALL_COMPONENT)
  if(COMPONENT)
    message(STATUS "Install component: \"${COMPONENT}\"")
    set(CMAKE_INSTALL_COMPONENT "${COMPONENT}")
  else()
    set(CMAKE_INSTALL_COMPONENT)
  endif()
endif()

# Install shared libraries without execute permission?
if(NOT DEFINED CMAKE_INSTALL_SO_NO_EXE)
  set(CMAKE_INSTALL_SO_NO_EXE "1")
endif()

# Is this installation the result of a crosscompile?
if(NOT DEFINED CMAKE_CROSSCOMPILING)
  set(CMAKE_CROSSCOMPILING "TRUE")
endif()

# Set default install directory permissions.
if(NOT DEFINED CMAKE_OBJDUMP)
  set(CMAKE_OBJDUMP "/home/liyujie/lubancat/toolchain/aarch64-linux-gnu-11.4.0-64/bin/aarch64-linux-gnu-objdump")
endif()

if("x${CMAKE_INSTALL_COMPONENT}x" STREQUAL "xUnspecifiedx" OR NOT CMAKE_INSTALL_COMPONENT)
  if(EXISTS "$ENV{DESTDIR}/home/liyujie/projects_lubancat/face_recognition/face_recognition" AND
     NOT IS_SYMLINK "$ENV{DESTDIR}/home/liyujie/projects_lubancat/face_recognition/face_recognition")
    file(RPATH_CHECK
         FILE "$ENV{DESTDIR}/home/liyujie/projects_lubancat/face_recognition/face_recognition"
         RPATH "")
  endif()
  list(APPEND CMAKE_ABSOLUTE_DESTINATION_FILES
   "/home/liyujie/projects_lubancat/face_recognition/face_recognition")
  if(CMAKE_WARN_ON_ABSOLUTE_INSTALL_DESTINATION)
    message(WARNING "ABSOLUTE path INSTALL DESTINATION : ${CMAKE_ABSOLUTE_DESTINATION_FILES}")
  endif()
  if(CMAKE_ERROR_ON_ABSOLUTE_INSTALL_DESTINATION)
    message(FATAL_ERROR "ABSOLUTE path INSTALL DESTINATION forbidden (by caller): ${CMAKE_ABSOLUTE_DESTINATION_FILES}")
  endif()
  file(INSTALL DESTINATION "/home/liyujie/projects_lubancat/face_recognition" TYPE EXECUTABLE FILES "/home/liyujie/projects_lubancat/face_recognition/build/face_recognition")
  if(EXISTS "$ENV{DESTDIR}/home/liyujie/projects_lubancat/face_recognition/face_recognition" AND
     NOT IS_SYMLINK "$ENV{DESTDIR}/home/liyujie/projects_lubancat/face_recognition/face_recognition")
    file(RPATH_CHANGE
         FILE "$ENV{DESTDIR}/home/liyujie/projects_lubancat/face_recognition/face_recognition"
         OLD_RPATH "/home/liyujie/lubancat/opencv_install/lib:/home/liyujie/lubancat/zmq_install/lib:/home/liyujie/lubancat/ffmpeg_install/lib:/home/liyujie/lubancat/arm_python_3.10.12/config/config-3.10-aarch64-linux-gnu:/home/liyujie/lubancat/arm_python_3.10.12/lib:/home/liyujie/lubancat/jpeg_turbo/lib:/home/liyujie/lubancat/librga/lib:/home/liyujie/lubancat/rknn_sdk/lib:/home/liyujie/lubancat/qt_install/qt-everywhere-src-5.15.17/ext/lib:"
         NEW_RPATH "")
    if(CMAKE_INSTALL_DO_STRIP)
      execute_process(COMMAND "/home/liyujie/lubancat/toolchain/aarch64-linux-gnu-11.4.0-64/bin/aarch64-linux-gnu-strip" "$ENV{DESTDIR}/home/liyujie/projects_lubancat/face_recognition/face_recognition")
    endif()
  endif()
endif()

if(CMAKE_INSTALL_COMPONENT)
  set(CMAKE_INSTALL_MANIFEST "install_manifest_${CMAKE_INSTALL_COMPONENT}.txt")
else()
  set(CMAKE_INSTALL_MANIFEST "install_manifest.txt")
endif()

string(REPLACE ";" "\n" CMAKE_INSTALL_MANIFEST_CONTENT
       "${CMAKE_INSTALL_MANIFEST_FILES}")
file(WRITE "/home/liyujie/projects_lubancat/face_recognition/build/${CMAKE_INSTALL_MANIFEST}"
     "${CMAKE_INSTALL_MANIFEST_CONTENT}")
