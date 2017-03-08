ACLOCAL_AMFLAGS = -I m4

## build libcamera ##
lib_LTLIBRARIES = libcamera.la

include_HEADERS = inc/camera.h
include_HEADERS += inc/camera_parameters.h

if USE_QMMF
  libcamera_la_SOURCES  = src/qmmf_sdk/qmmf_camera.cpp
  libcamera_la_SOURCES += src/qmmf_sdk/camera_parameters.cpp

  libcamera_la_CXXFLAGS  = -fPIC
  libcamera_la_CXXFLAGS += -I$(srcdir)/qmmf_sdk/src/ 
  libcamera_la_CXXFLAGS += -I$(srcdir)/inc/

  libcamera_la_CXXFLAGS += -I$(SYSROOT)/usr/include/mm-core 

  libcamera_la_CPPFLAGS = -I$(CAMERAHAL_CFLAGS) -Werror 
  libcamera_la_LDFLAGS  = -lutils -lcutils -llog -lqmmf_recorder_client
endif


if USE_CAMHAL1
  libcamera_la_CXXFLAGS  = -fPIC

  libcamera_la_CXXFLAGS += -I src/camera_hal1
  libcamera_la_CXXFLAGS += -I inc/
  libcamera_la_CXXFLAGS += -I ../QCamera2/HAL
  libcamera_la_CXXFLAGS += -I ../QCamera2/util
  libcamera_la_CXXFLAGS += -I ../QCamera2/stack/common
  libcamera_la_CXXFLAGS += -I ../mm-image-codec/qomx_core
  libcamera_la_CXXFLAGS += -I ../mm-image-codec/qexif

  libcamera_la_SOURCES  = src/camera_hal1/qcamera2.cpp
  libcamera_la_SOURCES += src/camera_hal1/camera_memory.cpp
  libcamera_la_SOURCES += src/camera_hal1/camera_parameters.cpp

  libcamera_la_LDFLAGS = -shared
  libcamera_la_LIBADD = -ldl -lrt -lcamparams
endif


## build camera-test ##
bin_PROGRAMS = camera-test

camera_test_SOURCES = test/camera_test.cpp

camera_test_CXXFLAGS = -I$(srcdir)/inc/
camera_test_CXXFLAGS += -Werror 

camera_test_LDFLAGS  = -lutils -lcutils -llog
camera_test_LDADD = libcamera.la -lpthread
