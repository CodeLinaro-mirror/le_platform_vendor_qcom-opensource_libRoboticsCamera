/* Copyright (c) 2018, The Linux Foundation. All rights reserved.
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

#include <binder/IPCThreadState.h>
#include <binder/ProcessState.h>
#include <binder/IServiceManager.h>
#include <utils/String8.h>
#include <utils/Unicode.h>

#include <linux/msm_ion.h>
#include <sys/ioctl.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/types.h>
#include <sys/stat.h>


#include "camera_subscriber_impl.h"
#include "camera_log.h"
#include <cstdint>
#include <cstring>
#include <sstream>
#include <unistd.h>

#undef TAG
#define TAG "LIBCAM_SUB"

#undef LOG_TAG
#define LOG_TAG "LIBCAM_SUB"

// Sleep for specified seconds to allow settling after parameter change

using namespace std;
using namespace android;

namespace camera
{

// class static data initialization
int CameraSubscriber::cIonFd = -1;
std::mutex CameraSubscriber::cMutex;
std::mutex CameraSubscriber::mMutex;

CameraSubscriber::CameraSubscriber(uint32_t  cameraId)
    : mCameraId(cameraId), mDistributePreview(false), mDistributeVideo(false),
      mStatus(SUBSCRIBER_OK),
      mIsPreviewPublished(true),
      mIsVideoPublished(true),
      mIsPublisherAlive(true),
      mPtrThread(NULL), mTerminateThread(false)
{
    std::stringstream ss;
    ss << gFdMapperHeader << cameraId;
    mBinderName = ss.str(); 
    CAM_INFO("%s created subscriber, camera_id %d",  __func__, mCameraId);
}

CameraSubscriber::~CameraSubscriber()
{
    CAM_INFO("%s destroyed subscriber, camera_id %d",  __func__, mCameraId);
}

bool CameraSubscriber::initialize()
{
    if (1) 
    {
        std::lock_guard<std::mutex> lock(cMutex);
        if (cIonFd < 0) 
        {
            cIonFd = open("/dev/ion", O_RDONLY);
            if (cIonFd < 0) 
            {
                CAM_ERR("%s Failed to open ion device",  __func__);
                return false;
            }
            else
            {
                CAM_INFO("%s, subscriber opened /dev/ion cIonFd %d", __func__, cIonFd);
            }
        }
    }

    sp<android::IServiceManager> sm = defaultServiceManager();
    sp<android::IBinder> binder;
    sp<IIonFdMapper> ionFdMapperProxy;

    for (int i = 0; i < 3; i++) 
    {
        binder = sm->getService(String16(mBinderName.c_str()));
        if (binder != 0)
            break;
        CAM_INFO("%s Service %s not published, waiting...",  __func__, mBinderName.c_str());
        usleep(500000); // 0.5 s
    }
    if (binder == 0) 
    {
        CAM_ERR("%s Service %s not published",  __func__, mBinderName.c_str());
        return false;
    }
    
    mIBinder = binder;
    mIonFdMapperProxy = interface_cast<IIonFdMapper>(binder);
    
    
    mMonitor = new IonFdMapperBinderMonitor(binder, this);
    mMonitor->linkToDeath();
    

    // now start the subscriber thread
    mTerminateThread = false;
    mStatus = SUBSCRIBER_OK;
    //mPtrThread = new std::thread(executeWrapper, (void*)this);
    mPtrThread = new std::thread( [](CameraSubscriber* me) 
        {
            me->execute();
        }, 
        this);

    return true;
}

bool CameraSubscriber::isPublisherAlive()
{
     if ( mIBinder != 0 && mIBinder->isBinderAlive())
     {
         mIsPublisherAlive = true;
     }
     else
     {
         mIsPublisherAlive = false;
         mStatus = PUBLISHER_OUT_OF_SERVICE;
         CAM_ERR("%s Publiser %s is dead", __func__, mBinderName.c_str());
     }
     return mIsPublisherAlive;
}

void CameraSubscriber::execute()
{
    bool isEitherStreamOK = true;

    CAM_INFO("%s Subscriber thread starts for %s", __func__, mBinderName.c_str());
    while (!mTerminateThread)
    {
        if (!mIsPublisherAlive)
        {
            for (size_t i = 0; i < mListeners.size(); i++) 
            {
                ICameraSubsriberListener *ptrListener = mListeners[i];
                ptrListener->onError(PUBLISHER_OUT_OF_SERVICE);
            }
            usleep(100000);
            continue;
        }

        if (!(mDistributePreview || mDistributeVideo) || mListeners.size() == 0 )
        {
            usleep(100000);
            CAM_INFO("%s Subscriber thread waits %s: nListeners %d", __func__, mBinderName.c_str(),  mListeners.size());
            continue;
        }

        if (!isEitherStreamOK)
        {
            CAM_INFO("%s Subscriber thread waits %s: check publisher ", __func__, mBinderName.c_str());
            usleep(30000);
            isPublisherAlive();
        }  
        

        if (mDistributePreview && mIsPreviewPublished && mIsPublisherAlive)
        {
            mStatus = getFrameDataPtr(CAMERA_PREVIEW);
            if (mStatus == PUBLISHER_NO_PREVIEW_STREAM) 
            {
                mIsPreviewPublished = false;
            }
            isEitherStreamOK = (mStatus == SUBSCRIBER_OK);
            if (mStatus == SUBSCRIBER_OK) 
            {
                CAM_DBG("%s %s subscriber pid %d distribute 1 preview frame",  __func__,
                         mBinderName.c_str(), getpid());
                distributeFrame(CAMERA_PREVIEW);
                returnIONBuf(CAMERA_PREVIEW);
            }
            else
            {
                for (size_t i = 0; i < mListeners.size(); i++) 
                {
                    ICameraSubsriberListener *ptrListener = mListeners[i];
                    ptrListener->onError(mStatus);
                }
            }
        }

        if (mDistributeVideo && mIsVideoPublished && mIsPublisherAlive)
        {
            mStatus = getFrameDataPtr(CAMERA_VIDEO);
            if (mStatus == PUBLISHER_NO_VIDEO_STREAM) 
            {
                mIsVideoPublished = false;
            }
            isEitherStreamOK = isEitherStreamOK || (mStatus == SUBSCRIBER_OK);
            if (mStatus == SUBSCRIBER_OK) 
            {
                CAM_DBG("%s %s subscriber pid %d distribute 1 video frame",  __func__,
                         mBinderName.c_str(), getpid());
                distributeFrame(CAMERA_VIDEO);
                returnIONBuf(CAMERA_VIDEO);
            } 
            else
            {
                for (size_t i = 0; i < mListeners.size(); i++) 
                {
                    ICameraSubsriberListener *ptrListener = mListeners[i];
                    ptrListener->onError(mStatus);
                }
            }
        }

    }
}

bool CameraSubscriber::deIntialize()
{
    
    mTerminateThread = true;
    CAM_INFO("%s terminate %s subscriber  pid %d ",  __func__, 
                         mBinderName.c_str(), getpid());

    mPtrThread->join();

    // the subscription shall be terminated when strong pointer object
    // mIonFdMapperProxy is out of scope when CameraSubscriber destructor
    // is called
 
    if (1) 
    {
        std::lock_guard<std::mutex> lock(mMutex);
        mListeners.clear();
    }

    return true;
}

void CameraSubscriber::addListener(ICameraSubsriberListener *listener)
{
    /* check if this listener is already added, to avoid adding
       duplicates */
    std::lock_guard<std::mutex> lock(mMutex);
    for (size_t i=0; i< mListeners.size(); i++) 
    {
        if (listener == mListeners[i]) 
        {
            CAM_ERR("this listener is already added");
            return;
        }
    }
    mListeners.push_back(listener);
}

void CameraSubscriber::removeListener(ICameraSubsriberListener *listener)
{
    std::lock_guard<std::mutex> lock(mMutex);
      /* erase if this listener is added */
    for (size_t i=0; i<mListeners.size(); i++) 
    {
        if (listener == mListeners[i]) 
        {
            mListeners.erase(mListeners.begin() + i);
            return;
        }
    }
}


bool CameraSubscriber::startPreview()
{
    CAM_INFO("%s start distribute %s preview frames",  __func__, mBinderName.c_str());
    mDistributePreview = true;
    return true;
}

void CameraSubscriber::stopPreview()
{
    CAM_INFO("%s stop distribute %s preview frames",  __func__, mBinderName.c_str());
    mDistributePreview = false;
}

bool CameraSubscriber::isPreviewOn()
{
    return (mDistributePreview && mIsPreviewPublished);
}

bool CameraSubscriber::startRecording()
{
    CAM_INFO("%s start distribute %s video frames",  __func__, mBinderName.c_str());
    mDistributeVideo = true;
    return true;
}

void CameraSubscriber::stopRecording()
{
    CAM_INFO("%s stop distribute %s video frames",  __func__, mBinderName.c_str());
    mDistributeVideo = false;
}

bool CameraSubscriber::isRecordingOn()
{
    return (mDistributeVideo && mIsVideoPublished);
}

SUBSCRIBER_STATUS CameraSubscriber::getFrameDataPtr(FrameType type)
{
    int32_t errorCode;
    SUBSCRIBER_STATUS retStatus = SUBSCRIBER_OK ;
    CAM_DBG("%s call mapFd track %d prevSeqNo %d ",  __func__, type, mTracks[type].lastSeqNo);
    mTracks[type].fd = mIonFdMapperProxy->mapFd(type, mTracks[type].lastSeqNo, &errorCode, &mTracks[type].metaData);
    if (errorCode != IION_FD_MAPPER_CODE_OK) 
    {
        if (errorCode == IION_FD_MAPPER_CODE_FRAME_TRACK_TIMED_OUT) 
        {
            retStatus = (type == CAMERA_PREVIEW)? PUBLISHER_PREVIEW_STREAM_TIMED_OUT: PUBLISHER_VIDEO_STREAM_TIMED_OUT;
            CAM_ERR("%s calling mapFd failed on track %d prevSeqNo %d, error TIMEOUT",  __func__,
                     type, mTracks[type].lastSeqNo);
        }
        else if (errorCode == IION_FD_MAPPER_CODE_FRAME_TYPE_NOT_PUBLISHED) 
        {
            retStatus = (type == CAMERA_PREVIEW) ? PUBLISHER_NO_PREVIEW_STREAM : PUBLISHER_NO_VIDEO_STREAM;
            CAM_ERR("%s calling mapFd failed on track %d prevSeqNo %d, error NO_STREAM",  __func__,
                     type, mTracks[type].lastSeqNo);
        }
        else if (errorCode == IION_FD_MAPPER_CODE_OTHER_PUBLISHER_ERROR)
        {
            CAM_ERR("%s calling mapFd failed on track %d prevSeqNo %d, error UNSPECIFIED_PUBLISHER_ERROR",  __func__,
                     type, mTracks[type].lastSeqNo);
            retStatus = PUBLISHER_OTHER_ERRORS;
        }
        
        return retStatus;
    }

    // just for profiling
    mTracks[type].metaData.subscriberTimeStamp = getTimeStamp();

    if (mTracks[type].lastSeqNo == mTracks[type].metaData.seqNo)
    {
        CAM_INFO("%s mapFd returns seqNo %d, same as last one, skip",  __func__, mTracks[type].metaData.seqNo);
        if (mIsPublisherAlive)
        {
            mIonFdMapperProxy->releaseFd(type, mTracks[type].metaData.seqNo);
        }
        close(mTracks[type].fd);
        mTracks[type].data = NULL;
    }
    else
    {
        CAM_DBG("%s  mapFd returns track %d seqNo %d ",  __func__, type, mTracks[type].metaData.seqNo);
        mTracks[type].lastSeqNo = mTracks[type].metaData.seqNo;
        mTracks[type].data = (uint8_t *)mmapBinderFd(mTracks[type].fd, mTracks[type].metaData.size);
        if (NULL == mTracks[type].data) 
        {
            if (mIsPublisherAlive) 
            {
                mIonFdMapperProxy->releaseFd(type, mTracks[type].metaData.seqNo);
            }
            close(mTracks[type].fd);
            CAM_ERR("%s mmap failed on track %d currentFd %d, returns seqNo %d",  __func__, 
                    type, mTracks[type].fd, mTracks[type].metaData.seqNo);
            retStatus = SUBSCRIBER_MMAP_ERROR;
        }
        else
        {
            mTracks[type].size = mTracks[type].metaData.size;
            mTracks[type].timeStamp = mTracks[type].metaData.timeStamp;
            CAM_DBG("%s mmap succeeded on track %d currentFd %d, seqNo %d ",  __func__,
                     type, mTracks[type].fd,  mTracks[type].metaData.seqNo);
            retStatus = SUBSCRIBER_OK;
        }
    }
    return retStatus;
}

void CameraSubscriber::returnIONBuf(FrameType type)
{

  if(munmap(mTracks[type].data, mTracks[type].size) != 0)
  {
  }
  mTracks[type].data = NULL;
  close(mTracks[type].fd);
  if (mStatus != PUBLISHER_OUT_OF_SERVICE) 
  {
      mIonFdMapperProxy->releaseFd(type, mTracks[type].metaData.seqNo);
  }
  CAM_DBG("%s close currentFd %d and returns track %d seqNo %d ",  __func__,
                    mTracks[type].fd, type, mTracks[type].metaData.seqNo);
}

void* CameraSubscriber::mmapBinderFd(int32_t subscriberFd,uint32_t size)
{
    CAM_DBG("%s current subscriber fd %d, size %d ",  __func__,  subscriberFd, size);
    struct ion_fd_data fdData;

    fdData.fd = subscriberFd ;
    int rc = ioctl(cIonFd, ION_IOC_IMPORT, &fdData);
    if (rc < 0) {
        CAM_ERR("%s ioctl(ION_IOC_IMPORT) failed, ionFd %d subscriberFd %d ",  __func__, cIonFd, subscriberFd);
        return NULL;
    }
    
    void *data = mmap(NULL, 
		      size,
		      PROT_READ | PROT_WRITE, 
		      MAP_SHARED,
		      fdData.fd,
		      0);
    if (data == 0) 
    {
        CAM_ERR("%s mmap failed, ionFd %d subscriberFd %d ",  __func__, cIonFd, subscriberFd);
    }
    else
    {
        CAM_DBG("%s mmap succeeded, ionFd %d subscriberFd %d, data %p ",  __func__, cIonFd, subscriberFd, data);
    }
      
    static bool file_dumped = false;
    if (file_dumped == false) {
        //dumpToFile((uint8_t *)data, size, "//client.yuv", 0);
        file_dumped = true;
    }
    
    return data;
  }

void CameraSubscriber::distributeFrame(FrameType type)
{
    SubscriberCameraFrame *pFrame = &mTracks[type];
   
    
    for (size_t i = 0; i < mListeners.size(); i++) 
    {
        ICameraSubsriberListener *ptrListener = mListeners[i];
        if (type == CAMERA_PREVIEW)
        {
            ptrListener->onPreviewFrame(static_cast<ICameraSubscriberFrame *>(pFrame));
            CAM_DBG("%s distrubute preview frame seqNo %d, size %d, timestamp %llu ",  __func__, pFrame->metaData.seqNo,
                     pFrame->size, pFrame->timeStamp);
        }
        else
        {
            ptrListener->onVideoFrame(static_cast<ICameraSubscriberFrame *>(pFrame));
            CAM_DBG("%s distrubute video frame seqNo %d, size %d, timestamp %llu ",  __func__, pFrame->metaData.seqNo,
                     pFrame->size, pFrame->timeStamp);
        }

    }
}

// Monitor Listener
void CameraSubscriber::binderDead()
{
    CAM_ERR("%s binder %s is dead ",  __func__, mBinderName.c_str());
    mStatus = PUBLISHER_OUT_OF_SERVICE;
    mIsPublisherAlive = false;
    for (size_t i = 0; i < mListeners.size(); i++) 
    {
        ICameraSubsriberListener *ptrListener = mListeners[i];
        ptrListener->onError(PUBLISHER_OUT_OF_SERVICE);
    }
}

} /* namespace camera */   


