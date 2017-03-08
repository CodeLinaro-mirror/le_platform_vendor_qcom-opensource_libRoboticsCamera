/* Copyright (c) 2015, The Linux Foundataion. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions are
 * met:
 *     * Redistributions of source code must retain the above copyright
 *       notice, this list of conditions and the following disclaimer.
 *     * Redistributions in binary form must reproduce the above
 *       copyright notice, this list of conditions and the following
 *       disclaimer in the documentation and/or other materials provided
 *       with the distribution.
 *     * Neither the name of The Linux Foundation nor the names of its
 *       contributors may be used to endorse or promote products derived
 *       from this software without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED "AS IS" AND ANY EXPRESS OR IMPLIED
 * WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF
 * MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NON-INFRINGEMENT
 * ARE DISCLAIMED.  IN NO EVENT SHALL THE COPYRIGHT OWNER OR CONTRIBUTORS
 * BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
 * CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
 * SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR
 * BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
 * WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE
 * OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN
 * IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 *
 */
#include <hardware/camera.h>
#include <system/camera.h>
#include <dlfcn.h>
#include <cstdlib>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/time.h>
#include <utils/Log.h>
#include <utils/String8.h>
#include <assert.h>
#include <system/graphics.h>
#include <QCamera3VendorTags.h>
#include <iostream>
#include <time.h>
#include <sys/param.h>
#include <map>
#include <vector>

#include "camera_log.h"
#include "camera.h"
#include "qmmf_camera.h"

using namespace std;

namespace camera
{

const char* CAMERA_HAL_LIB_NAME = "camera.msm8996.so";
const int ID_STR_LEN = 16;

static camera_module_t* g_halModule = NULL;
static pthread_mutex_t halMutex = PTHREAD_MUTEX_INITIALIZER;

static vector<int> g_openCameras;

/* load module, if not already loaded */
static camera_module_t* getCameraHalModule()
{
    /* serialize access to hal module using mutex */
    pthread_mutex_lock(&halMutex);
    if (NULL == g_halModule) {
        /* load the module library */
        void* handle = dlopen(CAMERA_HAL_LIB_NAME, RTLD_NOW);
        if (NULL != handle) {
            camera_module_t* module = (camera_module_t*)
                dlsym(handle, HAL_MODULE_INFO_SYM_AS_STR);
            if (NULL == dlerror()) {
                g_halModule = module;
            } else {
                CAM_ERR("dlsym failed for %s:%s", CAMERA_HAL_LIB_NAME,
                        HAL_MODULE_INFO_SYM_AS_STR);
                dlclose(handle);
            }
        } else {
            CAM_ERR("dlopen failed for %s, %s", CAMERA_HAL_LIB_NAME, dlerror());
        }
    }
    pthread_mutex_unlock(&halMutex);
    return g_halModule;
}

/**
 * check if given camera ID is already open
 *
 * @param id
 *
 * @return bool
 */
static bool isOpen(int id)
{
    bool ret = false;
    pthread_mutex_lock(&halMutex);
    for (unsigned int i=0; i < g_openCameras.size(); i++) {
        if (g_openCameras[i] == id) {
            ret = true;
            break;
        }
    }
    pthread_mutex_unlock(&halMutex);
    return ret;
}

int getNumberOfCameras()
{
  
    camera_module_t* mod = getCameraHalModule();
    if (!mod) {
        CAM_ERR("failed");
        return -ELIBACC;
    }
    return mod->get_number_of_cameras(); 
}

int getCameraInfo(int id, struct CameraInfo& info)
{
    struct camera_info priv_info;
    camera_module_t* mod = getCameraHalModule();
    if (!mod) {
        CAM_ERR("failed");
        return ELIBACC;
    }
    mod->get_camera_info(id, &priv_info);
    info.func = priv_info.facing;
    return 0;
}

#if 0
inline static EventType toEventType(int32_t msgType)
{
    switch (msgType) {
      case CAMERA_MSG_FOCUS:
          return CAMERA_EVT_FOCUS;
      default:
          return CAMERA_EVT_NONE;
    }
}
#endif 
/* convert camera event bitmask to device message type bitmask */
inline static int32_t toDeviceMsgType(uint32_t eventMask)
{
    int32_t msgType = 0x00;
//    if (eventMask & CAMERA_EVT_FOCUS) {
//        msgType |= CAMERA_MSG_FOCUS;
//    }
    return msgType;
}

qmmfCameraFrame::~qmmfCameraFrame()
{
   status_t ret;
   // Return buffers back to service.
   ret = recorder_->ReturnTrackBuffer(session_id_,track_id_,buffers_);
   assert(ret == 0);
   meta_buffers_ = NULL;
}

uint32_t qmmfCameraFrame::acquireRef()
{
    return refs_++;
}

uint32_t qmmfCameraFrame::releaseRef()
{
    if (refs_ <= 0) {
        return 0;
    }
    refs_--;
    if (0 == refs_) {
        if (type_ == CAMERA_QMMF_TRACK_VIDEO) {
            //ToDo:
            delete this; 
            return 0;
        } else if (type_ == CAMERA_QMMF_TRACK_PREVIEW) {
           delete this; 
           return 0;
        }
    }
    return refs_;
}

void qmmfCameraFrame::dispatchFrame(ICameraListener* listener,
                                  qmmf::recorder::Recorder *recorder,
                                  std::vector<BufferDescriptor> &buffers, std::vector<MetaData> *meta_buffers, 
                                  CameraMetadata &frameMetadata,
                                  uint32_t  session_id, uint32_t  track_id)
{

    if (meta_buffers == NULL) {
        CAM_ERR("%s:%d Error ",__func__, __LINE__);
        return;
    }

    if (meta_buffers->size()==0 || buffers.size()==0 ) {
        CAM_ERR("%s:%d Error : buffer is empty ",__func__, __LINE__);
        return;
    }

	CAM_DBG("ResultCB : TS = %lld  A_TS = %lld Exp_t =  %lld \n",buffers[0].timestamp, \
														 frameMetadata.find(ANDROID_SENSOR_TIMESTAMP).data.i64[0] , \
                                                         frameMetadata.find(ANDROID_SENSOR_EXPOSURE_TIME).data.i64[0]);

    qmmfCameraFrame *frame = new qmmfCameraFrame(buffers.begin()->fd,buffers.begin()->size);
    assert(frame != NULL);
    frame->recorder_ = recorder;
    frame->buffers_ = buffers;
    frame->meta_buffers_ = meta_buffers;
	frame->frame_info_metadata_ = frameMetadata;
    frame->session_id_ = session_id;
    frame->track_id_ = track_id; 


    frame->timeStamp = buffers.begin()->timestamp;;
    frame->data = (uint8_t*)buffers.begin()->data;
    frame->size = buffers.begin()->size;
    frame->fd = buffers.begin()->fd;
    frame->metadata = &(frame->metadata_);

    frame->acquireRef();
    switch (frame->track_id_) {
      case CAMERA_QMMF_TRACK_PREVIEW:
          frame->type_ = CAMERA_QMMF_TRACK_PREVIEW;
          listener->onPreviewFrame(static_cast<ICameraFrame*>(frame));
          break;
      case CAMERA_QMMF_TRACK_VIDEO:
          frame->type_ = CAMERA_QMMF_TRACK_VIDEO;
          listener->onVideoFrame(static_cast<ICameraFrame*>(frame));
          break;
      case CAMERA_QMMF_TRACK_PICTURE:
          frame->type_ = CAMERA_QMMF_TRACK_PICTURE;
          listener->onPictureFrame(static_cast<ICameraFrame*>(frame));
          break;
      default:
          CAM_ERR("unsupported track_id %d", track_id);
    }
    frame->releaseRef();
}

qmmfCAMERA::qmmfCAMERA() :
    isPreviewRunning_(false),
    isVideoRunning_(false),
	session_enabled_(false)
{
}

int qmmfCAMERA::init(int idx)
{

    status_t ret = EXIT_SUCCESS;

    camera_id_ = idx;

    ret = qmmfRecorderConnect();
    if (ret != 0){
        assert(ret == 0);
        goto bail;
    }

    ret = qmmfStartCamera();
    if (ret != 0){
        assert(ret == 0);
        goto bail;
    }
    ret = qmmfCreateSession();
    if (ret != 0){
        assert(ret == 0);
        goto bail;
    }

	for (uint32_t i = CAMERA_QMMF_TRACK_PREVIEW; i < CAMERA_QMMF_TRACK_MAX ; i++  ) {
		qmmfTrackArray_[i].init(this,&recorder_,camera_id_, session_id_,i, \
								&(qmmf_camera_params_.track_params_ptr[i]));
	}

	  //ToDo: Remove starting preview during qmmfCAMERA init and delete track in startPreview function.
	// This is work around for the limitation that we cannot call GetCameraParam in
	// qmmfCAMERA init function without creating a track. 
	qmmfTrackArray_[CAMERA_QMMF_TRACK_PREVIEW].qmmfCreateTrack();

	ret = recorder_.GetCameraParam(camera_id_, qmmf_camera_params_.static_session_meta_info);
	if (NO_ERROR != ret) {
	CAM_INFO("%s:%s:%d Unable to query default capture parameters!\n",
		  TAG, __func__,__LINE__);
	assert(ret == NO_ERROR);
	} 

bail:
    return ret;
}

qmmfCAMERA::~qmmfCAMERA()
{
	status_t ret = qmmfTrackArray_[CAMERA_QMMF_TRACK_PREVIEW].qmmfDeleteTrack();
	if (ret != 0){
	 assert(ret == 0);
	}

    //ToDo: Check how we can notify user about failure
    qmmfDeleteSession();
    qmmfStopCamera();
    qmmfRecorderDisconnect();
}


int qmmfCAMERA::setParameters(const ICameraParameters& params)
{

    status_t ret = EXIT_SUCCESS;
    int32_t status;

	qmmf_camera_params_.mutexLock();
	if (qmmf_camera_params_.static_session_meta_info_updated_flag == false ) {
		goto bail;
	}else{
		qmmf_camera_params_.static_session_meta_info_updated_flag = false;
	}

    status = recorder_.SetCameraParam(camera_id_, qmmf_camera_params_.static_session_meta_info);
    if (NO_ERROR != status) {
        CAM_ERR("%s:%s:%d Failed \n", TAG, __func__,__LINE__);
        ret = EXIT_FAILURE;
    }else{
        CAM_DBG("%s:%s:%d Success \n",TAG,__func__,__LINE__);
    }

bail:
	qmmf_camera_params_.mutexUnlock();
    return ret;
}

int qmmfCAMERA::getParameters(uint8_t* buf, uint32_t bufSize, int* bufSizeRequired)
{
    return EXIT_FAILURE;
}

void* qmmfCAMERA::getParameters()
{
    return &qmmf_camera_params_;
}

void qmmfCAMERA::addListener(ICameraListener* listener)
{
    /* check if this listener is already added, to avoid adding
       duplicates */
    for (unsigned int i=0; i<listeners_.size(); i++) {
        if (listener == listeners_[i]) {
            CAM_ERR("this listener is already added");
            return;
        }
    }
    listeners_.push_back(listener);
}

void qmmfCAMERA::removeListener(ICameraListener* listener)
{
    /* erase if this listener is added */
    for (unsigned int i=0; i<listeners_.size(); i++) {
        if (listener == listeners_[i]) {
            listeners_.erase(listeners_.begin() + i);
            return;
        }
    }
}

void qmmfCAMERA::subscribe(uint32_t eventMask)
{
 
}

void qmmfCAMERA::unsubscribe(uint32_t eventMask)
{
 
}

int qmmfCAMERA::takePicture()
{
    return EXIT_SUCCESS;
}

int qmmfCAMERA::startPreview()
{
	status_t ret = EXIT_SUCCESS;
	ret = qmmfStartTrack(CAMERA_QMMF_TRACK_PREVIEW);
    isPreviewRunning_ = true;
    return ret;
}

void qmmfCAMERA::stopPreview()
{
	if (session_enabled_ == true) {
		qmmfStopSession();
	}
    isPreviewRunning_ = false;
    return;
}

int qmmfCAMERA::startRecording()
{
	qmmfStartTrack(CAMERA_QMMF_TRACK_VIDEO);
    isVideoRunning_ = true;
    return EXIT_SUCCESS;
}

void qmmfCAMERA::stopRecording()
{
	status_t ret = EXIT_SUCCESS;

	if (isVideoRunning_ != true){
		CAM_ERR("%s:%d Error: Recording not started",__func__,__LINE__);
		return;
	}
	if (session_enabled_ == true) {
		qmmfStopSession();
	}
	isVideoRunning_ = false;
	ret = qmmfTrackArray_[CAMERA_QMMF_TRACK_VIDEO].qmmfDeleteTrack();
    if (ret != 0){
        assert(ret == 0);
    }

	if (isPreviewRunning_ == true) {
		qmmfStartSession();
	}
	return;
}

int ICameraDevice::createInstance(int index, ICameraDevice** device)
{
    int rc = 0;
    qmmfCAMERA* me = NULL;

    if (isOpen(index) == true) {
        rc = EBUSY;
        goto bail;
    }

    me = new qmmfCAMERA;
    if (me == NULL) {
        rc = ENOMEM;
        goto bail;
    }
    rc = me->init(index);
    if (rc != 0) {
        rc = ENODEV;
        goto bail;
    }
    /* add entry to openCameras vector */
    pthread_mutex_lock(&halMutex);
    g_openCameras.push_back(index);
    pthread_mutex_unlock(&halMutex);
    *device = static_cast<ICameraDevice*>(me);
    return 0;
bail:
    delete me;
    return rc;
}

void ICameraDevice::deleteInstance(ICameraDevice** device)
{
    qmmfCAMERA* me = static_cast<qmmfCAMERA*>(*device);
    if (me == NULL) {
        return;
    }
   

    delete me;
    *device = NULL;
}



status_t qmmfCAMERA::qmmfRecorderConnect() {

  CAM_INFO("%s:%s: Enter", TAG, __func__);

  RecorderCb recorder_status_cb;
  recorder_status_cb.event_cb = [&] ( qmmf::recorder::EventType event_type, void *event_data,
      size_t event_data_size) { qmmfCAMERA::RecorderCallbackHandler(event_type, event_data,
      event_data_size); };

  auto ret = recorder_.Connect(recorder_status_cb);
  CAM_INFO("%s:%s: Exit", TAG, __func__);

  return ret;
}

status_t qmmfCAMERA::qmmfRecorderDisconnect() {

  CAM_INFO("%s:%s: Enter", TAG, __func__);
  auto ret = recorder_.Disconnect();
  CAM_INFO("%s:%s: Exit", TAG, __func__);
  return ret;
}

status_t qmmfCAMERA::qmmfStartCamera(){
 
  status_t ret;  
  CAM_INFO("%s:%s: Enter", TAG, __func__);
  CameraResultCb result_cb;
  result_cb = [&] (uint32_t camera_id,
      const CameraMetadata &result) {
    CameraResultCallbackHandler(camera_id, result); };

  ret = recorder_.StartCamera(camera_id_, qmmf_camera_params_.start_params, result_cb);
  if(NO_ERROR != ret) {
      CAM_INFO("%s:%s StartCamera Failed!!", TAG, __func__);
      goto bail;
  }

  ret = recorder_.GetDefaultCaptureParam(camera_id_, qmmf_camera_params_.static_default_meta_info);
  if (NO_ERROR != ret) {
    CAM_INFO("%s:%s Unable to query default capture parameters!\n",
          TAG, __func__);
    goto bail;
  }
  
bail:
  CAM_INFO("%s:%s: Exit", TAG, __func__);
  return ret;
}

status_t qmmfCAMERA::qmmfStopCamera() {

  CAM_INFO("%s:%s: Enter", TAG, __func__);

  auto ret = recorder_.StopCamera(camera_id_);
  if(ret != 0) {
    CAM_INFO("%s:%s StopCamera Failed!!", TAG, __func__);
	return ret;
  }

  qmmf_camera_params_.mutexLock();
  qmmf_camera_params_.static_default_meta_info.clear();
  qmmf_camera_params_.static_session_meta_info.clear();
  qmmf_camera_params_.mutexUnlock();
  CAM_INFO("%s:%s: Exit", TAG, __func__);
  return ret;
}

#if 0

status_t qmmfCAMERA::TakeSnapshot() {

  CAM_INFO("%s:%s: Enter", TAG, __func__);
  int32_t ret = EXIT_SUCCESS;
  int32_t input;
  camera_metadata_entry_t entry;
  CameraMetadata meta;
  ret = recorder_.GetDefaultCaptureParam(camera_id_, meta);
  assert(ret == 0);
  uint32_t num_images = 1;

  do {
    printf("\n");
    printf("****** Take Snapshot *******\n" );
    printf("  1. JPEG - 4K\n" );
    printf("  2. RAW:YUV - 1080p \n" );
    printf("  3. RAW:BAYER \n" );
    printf("  4. JPEG Burst (3 frames) - 1080p \n" );
    printf("  0. exit \n");
    printf("\n");
    printf("Enter option:\n");
    scanf("%d", &input);

    uint32_t w, h;
    ImageParam image_param;
    memset(&image_param, 0x0, sizeof image_param);
    switch(input) {
      case 0:
        break;
      case 1:
        image_param.width         = 3840;
        image_param.height        = 2160;
        image_param.image_format  = ImageFormat::kJPEG;
        image_param.image_quality = 95;
        break;
      case 2:
        // Check available raw YUV resolutions.
        if (meta.exists(ANDROID_SCALER_AVAILABLE_STREAM_CONFIGURATIONS)) {
          entry = meta.find(ANDROID_SCALER_AVAILABLE_STREAM_CONFIGURATIONS);
          for (uint32_t i = 0 ; i < entry.count; i += 4) {
            if (HAL_PIXEL_FORMAT_IMPLEMENTATION_DEFINED == entry.data.i32[i]) {
              if (ANDROID_SCALER_AVAILABLE_STREAM_CONFIGURATIONS_OUTPUT ==
                  entry.data.i32[i+3]) {
                CAM_INFO("%s:%s:(%d) Supported Raw YUV:(%d)x(%d)", TAG,
                    __func__, i, entry.data.i32[i+1], entry.data.i32[i+2]);
              }
            }
          }
        }
        image_param.width        = 1920;
        image_param.height       = 1080;
        image_param.image_format = ImageFormat::kNV12;
        break;
      case 3:
        if (meta.exists(ANDROID_SCALER_AVAILABLE_RAW_SIZES)) {
          entry = meta.find(ANDROID_SCALER_AVAILABLE_RAW_SIZES);
          if (entry.count < 2) {
            printf("ANDROID_SCALER_AVAILABLE_RAW_SIZES count is wrong\n");
            input = 0;
            break;
          }
          for (uint32_t i = 0 ; i < entry.count; i += 2) {
            w = entry.data.i32[i+0];
            h = entry.data.i32[i+1];
            CAM_INFO("%s:%s: (%d) Supported RAW RDI W(%d):H(%d)", TAG,
                __func__, i, w, h);
          }
        } else {
          printf("ANDROID_SCALER_AVAILABLE_RAW_SIZES not found\n");
          input = 0;
          break;
        }
        image_param.width        = w; // 5344
        image_param.height       = h; // 4016
        image_param.image_format = ImageFormat::kBayerRDI;
        break;
      default:
         printf("Wrong value entered(%d)\n", input);
         input = 0;
         break;
      case 4:
        // Check available raw YUV resolutions.
        if (meta.exists(ANDROID_SCALER_AVAILABLE_STREAM_CONFIGURATIONS)) {
          entry = meta.find(ANDROID_SCALER_AVAILABLE_STREAM_CONFIGURATIONS);
          for (uint32_t i = 0 ; i < entry.count; i += 4) {
            if (HAL_PIXEL_FORMAT_IMPLEMENTATION_DEFINED == entry.data.i32[i]) {
              if (ANDROID_SCALER_AVAILABLE_STREAM_CONFIGURATIONS_OUTPUT ==
                  entry.data.i32[i+3]) {
                CAM_INFO("%s:%s:(%d) Supported Raw YUV:(%d)x(%d)", TAG,
                    __func__, i, entry.data.i32[i+1], entry.data.i32[i+2]);
              }
            }
          }
        }
        image_param.width        = 1920;
        image_param.height       = 1080;
        image_param.image_format = ImageFormat::kJPEG;
        num_images = 30;
        break;
    }

    if (input != 0) {
      ImageCaptureCb cb = [&] (uint32_t camera_id_, uint32_t image_count,
                               BufferDescriptor buffer, MetaData meta_data)
          { SnapshotCb(camera_id_, image_count, buffer, meta_data); };

      assert(ret == NO_ERROR);

      uint8_t awb_mode = ANDROID_CONTROL_AWB_MODE_INCANDESCENT;
      ret = meta.update(ANDROID_CONTROL_AWB_MODE, &awb_mode, 1);
      assert(ret == NO_ERROR);

      std::vector<CameraMetadata> meta_array;
      for (uint32_t i = 0; i < num_images; i++) {
        meta_array.push_back(meta);
      }
      ret = recorder_.CaptureImage(camera_id_, image_param, num_images, meta_array, cb);
      if(ret != 0) {
        CAM_INFO("%s:%s CaptureImage Failed!!", TAG, __func__);
      }
      input = 0;
    }

  } while(input);

  CAM_INFO("%s:%s: Exit", TAG, __func__);


  return ret;
}
#endif 


// This session has two YUV video tracks 4K and 1080p.
status_t qmmfCAMERA::qmmfCreateSession() {

  CAM_INFO("%s:%s: Enter", TAG, __func__);
  SessionCb session_status_cb;
  session_status_cb.event_cb = [&] ( qmmf::recorder::EventType event_type, void *event_data,
      size_t event_data_size) { SessionCallbackHandler(event_type,
      event_data, event_data_size); };

  auto ret = recorder_.CreateSession(session_status_cb, &session_id_);
  CAM_INFO("%s:%s: sessions_id = %d", TAG, __func__, session_id_);
  return ret;
}

status_t qmmfCAMERA::qmmfStartTrack(FrameType trackType)
{
	status_t ret = EXIT_SUCCESS;
	if (session_enabled_ == true) {
	    ret = qmmfStopSession();
		if (ret != 0){
			assert(ret == 0);
			goto bail;
		}
	}

    //ToDo: Remove starting preview during qmmfCAMERA init and delete track in startPreview function.
	// This is work around for the limitation that we cannot call GetCameraParam in
	// qmmfCAMERA init function without creating a track. 
	if (trackType == CAMERA_QMMF_TRACK_PREVIEW) {
		qmmfTrackArray_[trackType].qmmfDeleteTrack();
	}

	ret = qmmfTrackArray_[trackType].qmmfCreateTrack();
    if (ret != 0){
        assert(ret == 0);
        goto bail;
    }

    ret = qmmfStartSession();
    if (ret != 0){
        assert(ret == 0);
        goto bail;
    }

bail:
	return ret;
}

status_t QMMFTrack::qmmfCreateTrack()
{
  status_t ret = EXIT_SUCCESS;
  TrackCb video_track_cb;

  CAM_INFO("%s:%s:%d Enter", TAG, __func__,__LINE__);

  video_track_cb.data_cb = [&] (uint32_t track_id,
        std::vector<BufferDescriptor> buffers, std::vector<MetaData>
        meta_buffers) { qmmf_camera_ptr_->qmmfTrackDataCB(track_id, buffers, meta_buffers); };

  video_track_cb.event_cb = [&] (uint32_t track_id, qmmf::recorder::EventType event_type,
        void *event_data, size_t data_size) { qmmf_camera_ptr_->qmmfTrackEventCB(track_id,
        event_type, event_data, data_size); };

  ret = recorder_ptr_->CreateVideoTrack(session_id_,
              track_id_, track_params_, video_track_cb);
  if (NO_ERROR != ret) {
    CAM_INFO("%s:%s Unable to query default capture parameters!\n",
          TAG, __func__);
    assert(ret == NO_ERROR);
    goto bail;
  }

bail:
  CAM_INFO("%s:%s: Exit", TAG, __func__);
  return ret;
}

status_t QMMFTrack::qmmfDeleteTrack()
{
	status_t ret = EXIT_SUCCESS;
	ret = recorder_ptr_->DeleteVideoTrack(session_id_,track_id_);
    if (ret != 0){
        assert(ret == 0);
        return ret;
    }
	return ret;
}

status_t qmmfCAMERA::qmmfStartSession() {

  CAM_INFO("%s:%s: Enter", TAG, __func__);

  
  status_t ret = EXIT_SUCCESS;

  ret = recorder_.StartSession(session_id_);
  assert(ret == NO_ERROR);

  session_enabled_ = true;

  ret = recorder_.GetCameraParam(camera_id_, qmmf_camera_params_.static_session_meta_info);
  if (NO_ERROR != ret) {
    CAM_INFO("%s:%s Unable to initialize static session parameters!\n",
          TAG, __func__);
    assert(ret == NO_ERROR);
    
  }
  CAM_INFO("%s:%s: Exit", TAG, __func__);
  return ret;
}

status_t qmmfCAMERA::qmmfStopSession() {

  CAM_INFO("%s:%s: Enter", TAG, __func__);

  auto result = recorder_.StopSession(session_id_, true /*flush buffers*/);
  assert(result == NO_ERROR);

  session_enabled_ = false;
  CAM_INFO("%s:%s: Exit", TAG, __func__);
  return NO_ERROR;
}

status_t qmmfCAMERA::qmmfPauseSession() {

  CAM_INFO("%s:%s: Enter", TAG, __func__);
  auto ret = recorder_.PauseSession(session_id_);
  assert(ret == 0);
  CAM_INFO("%s:%s: Exit", TAG, __func__);
  return NO_ERROR;
}

status_t qmmfCAMERA::qmmfResumeSession() {

  CAM_INFO("%s:%s: Enter", TAG, __func__);
  auto ret = recorder_.ResumeSession(session_id_);
  assert(ret == 0);
  CAM_INFO("%s:%s: Exit", TAG, __func__);

  return NO_ERROR;
}

status_t qmmfCAMERA::qmmfDeleteSession() {

  CAM_INFO("%s:%s: Enter", TAG, __func__);
  status_t ret;

/*
  // Delete all the tracks associated to session.
  ret = recorder_.DeleteVideoTrack(session_id_,track_id_);
  assert(ret == 0);
*/

  // Once all tracks are deleted successfully delete session.
  ret = recorder_.DeleteSession(session_id_);
  assert(ret == 0);

  CAM_INFO("%s:%s: Exit", TAG, __func__);
  return 0;
}

void qmmfCAMERA::CameraResultCallbackHandler(uint32_t camera_id,
                                                const CameraMetadata &result) {
	uint64_t frameTimestamp = 0; 
    //std::pair<std::map<const uint64_t,CameraMetadata>::iterator,bool> ret;
    camera_metadata_ro_entry entry;

    entry = result.find(ANDROID_SENSOR_TIMESTAMP);
	if (0 < entry.count) {
        frameTimestamp = *entry.data.i64;
	}else{
        CAM_ERR("Did not find timestamp metadata");
        assert(1);
    }

    result_metadata_cache_mutex_.lock();
    if (result_metadata_cache_.size() >= 120) {
        result_metadata_cache_.erase(result_metadata_cache_.begin());
    }

    auto ret = result_metadata_cache_.insert((result_metadata_cache_.end())--,std::pair<const uint64_t,CameraMetadata>(frameTimestamp,result));
    if (ret == result_metadata_cache_.end()) 
    {
        CAM_ERR("%s:%d Could not store result metadata : frame_ts = %lld",__func__,__LINE__ , frameTimestamp );
        assert(0);
    }else{
        CAM_DBG("ResultCB : A_TS = %lld Exp_t =  %lld \n", result.find(ANDROID_SENSOR_TIMESTAMP).data.i64[0] \
                                                        , result.find(ANDROID_SENSOR_EXPOSURE_TIME).data.i64[0]);
    }
    result_metadata_cache_mutex_.unlock();
}


void qmmfCAMERA::SnapshotCb(uint32_t camera_id,
                              uint32_t image_sequence_count,
                              BufferDescriptor buffer, MetaData meta_data) {

  CAM_INFO("%s:%s Enter", TAG, __func__);
#if 0
  String8 file_path;
  static uint32_t snapshot_count = 0;
  const char* ext_str;

  if (meta_data.meta_flag  &
      static_cast<uint32_t>(MetaParamType::kCamBufMetaData)) {
    CameraBufferMetaData cam_buf_meta = meta_data.cam_buffer_meta_data;
    CAM_DBG("%s:%s: format(0x%x)", TAG, __func__, cam_buf_meta.format);
    CAM_DBG("%s:%s: num_planes=%d", TAG, __func__, cam_buf_meta.num_planes);
    for (uint8_t i = 0; i < cam_buf_meta.num_planes; ++i) {
      CAM_DBG("%s:%s: plane[%d]:stride(%d)", TAG, __func__, i,
          cam_buf_meta.plane_info[i].stride);
      CAM_DBG("%s:%s: plane[%d]:scanline(%d)", TAG, __func__, i,
          cam_buf_meta.plane_info[i].scanline);
      CAM_DBG("%s:%s: plane[%d]:width(%d)", TAG, __func__, i,
          cam_buf_meta.plane_info[i].width);
      CAM_DBG("%s:%s: plane[%d]:height(%d)", TAG, __func__, i,
          cam_buf_meta.plane_info[i].height);
    }


    switch (cam_buf_meta.format) {
      case BufferFormat::kNV12:
      ext_str = "nv12";
      break;
      case BufferFormat::kNV21:
      ext_str = "nv21";
      break;
      case BufferFormat::kBLOB:
      ext_str = "jpg";
      break;
      case BufferFormat::kRAW10:
      ext_str = "raw10";
      break;
      case BufferFormat::kRAW16:
      ext_str = "raw16";
      break;
      default:
      assert(0);
      break;
    }
    snapshot_count++;
  }
#endif 
  // Return buffer back to recorder service.
  recorder_.ReturnImageCaptureBuffer(camera_id, buffer);
  CAM_INFO("%s:%s Exit", TAG, __func__);
}

void qmmfCAMERA::RecorderCallbackHandler(qmmf::recorder::EventType event_type,
                                           void *event_data,
                                           size_t event_data_size) {
  CAM_INFO("%s:%s: Enter", TAG, __func__);
  CAM_INFO("%s:%s: Exit", TAG, __func__);
}

void qmmfCAMERA::SessionCallbackHandler(qmmf::recorder::EventType event_type,
                                          void *event_data,
                                          size_t event_data_size) {
  CAM_INFO("%s:%s: Enter", TAG, __func__);
  CAM_INFO("%s:%s: Exit", TAG, __func__);
}



void qmmfCAMERA::qmmfTrackEventCB(uint32_t track_id, qmmf::recorder::EventType event_type,
                             void *event_data, size_t event_data_size) {

  CAM_DBG("%s:%s: Enter", TAG, __func__);
  CAM_DBG("%s:%s: Exit", TAG, __func__);
}

#define FRAME_METADATA_WAIT_US 250
#define FRAME_METADATA_WAIT_MAX_ATTEMPT 5

void qmmfCAMERA::qmmfTrackDataCB(uint32_t track_id, std::vector<BufferDescriptor>
                            buffers, std::vector<MetaData> meta_buffers) {

  CameraMetadata meta;
  //printf("%s:%s: Enter track_id(%dd)\n", TAG, __func__, track_id);
  CameraMetadata result;
  int findCameraMetaDataCount = 0;

  for (uint32_t i = 0; i < meta_buffers.size(); ++i) {
	    while ( findCameraMetaDataCount < FRAME_METADATA_WAIT_MAX_ATTEMPT) {
            result_metadata_cache_mutex_.lock();
            auto it = result_metadata_cache_.find(buffers[i].timestamp);
		    if (it == result_metadata_cache_.end()){
                findCameraMetaDataCount--;
                result_metadata_cache_mutex_.unlock();
                usleep(FRAME_METADATA_WAIT_US);
            }else{
                result = it->second;
                result_metadata_cache_mutex_.unlock();
                break;
            }
        }
	  
      if (findCameraMetaDataCount >= FRAME_METADATA_WAIT_MAX_ATTEMPT)
      {
          CAM_ERR("Preview CB : ------- Element not found %lld -----------",buffers[i].timestamp );
          assert(0);
      }else{
		  CAM_DBG("ResultCB : TS = %lld  A_TS = %lld Exp_t =  %lld \n",buffers[i].timestamp, \
														 result.find(ANDROID_SENSOR_TIMESTAMP).data.i64[0] , \
                                                         result.find(ANDROID_SENSOR_EXPOSURE_TIME).data.i64[0]);
          /* Here the assumption is that each callback returns only buffer in the BufferDescriptor*/
          /* notify each listener */
          for (unsigned int i=0; i < this->listeners_.size(); i++) {
              qmmfCameraFrame::dispatchFrame(this->listeners_[i],&recorder_ ,buffers, &meta_buffers,result, session_id_ ,track_id);
          }
      }
  }
  CAM_DBG("%s:%s: Exit \n", TAG, __func__);
}

qmmfCameraFrame::qmmfCameraFrame(int fd,uint32_t size) : recorder_(NULL),meta_buffers_(NULL){
		        /* populate buffer metadata */
        metadata_.buffer_type = android::kMetadataBufferTypeCameraSource;
        native_handle_t *nh =  (native_handle_t *)nh_mem_;
        nh->version = sizeof(native_handle_t);
        nh->numFds = NH_NUM_FDS;
        nh->numInts = NH_NUM_INTS;
        nh->data[0] = fd;
        nh->data[1] = 0; /* offset */
        nh->data[2] = size;
        nh->data[3] = 0; /* usage */
        nh->data[4] = 0; /* timestamp */
        nh->data[5] = QOMX_COLOR_FORMATYUV420PackedSemiPlanar32m; /* color_format */

		metadata_.meta_handle = nh;
}

QMMFTrack::QMMFTrack(){
	track_id_ = CAMERA_QMMF_TRACK_PREVIEW;
	session_id_ = 0;

	memset(&track_params_, 0x0, sizeof track_params_);
	track_params_.camera_id   = 0;
	track_params_.width       = DEFAULT_SENSOR_WIDTH;
	track_params_.height      = DEFAULT_SENSOR_HEIGHT;
	track_params_.frame_rate  = DEFAULT_SENSOR_FRAME_RATE;
	track_params_.out_device  = 0x01;
	track_params_.format_type = VideoFormat::kYUV;
	track_params_.low_power_mode = false;
}


int QMMFTrack::init(qmmfCAMERA *qmmf_camera_ptr,  \
		  Recorder *recorder_ptr, uint32_t camera_id, \
		  uint32_t session_id,  uint32_t track_id, \
		  VideoTrackCreateParam **track_params_ptr){

	int ret = EXIT_SUCCESS;
	qmmf_camera_ptr_ = qmmf_camera_ptr;
	if (qmmf_camera_ptr == NULL || recorder_ptr == NULL) {
		CAM_ERR("%s:%d : Error ",__func__,__LINE__);
		ret = EXIT_FAILURE;
		return ret;
	}
	recorder_ptr_ = recorder_ptr;
	track_params_.camera_id = camera_id;
	session_id_ = session_id;
	track_id_ = track_id;
	*(track_params_ptr) = &track_params_;
	if (track_params_ptr == NULL) {
		assert(1);
	}
	return ret;
}
} /* namespace camera */
