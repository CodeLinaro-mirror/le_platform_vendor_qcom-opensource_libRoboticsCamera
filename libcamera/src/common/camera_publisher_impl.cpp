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

#include <sstream>
#include <iostream>
#include <chrono>
#include <unistd.h>
#include <binder/ProcessState.h>
#include <binder/IServiceManager.h>
#include <binder/Parcel.h>

#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>

#include "camera_publisher_impl.h"
#include "camera_log.h"

#undef TAG
#define TAG "LIBCAM_PUB"

#undef LOG_TAG
#define LOG_TAG "LIBCAM_PUB"

// Sleep for specified seconds to allow settling after parameter change

using namespace std;
using namespace android;

namespace camera
{

int  CameraPublisher::cIonFd = -1;
bool CameraPublisher::cDumpFrames = false;
bool CameraPublisher::cBufferingLeast;
int32_t  CameraPublisher::cMaxBuffers = 3;
std::mutex CameraPublisher::cMutex;
std::string CameraPublisher::cDumpDir(".");

CameraPublisher::CameraPublisher(uint32_t  camereId, ICameraDevice *device)
    : mCameraId(camereId), mPtrCamera(device), mDeviceError(false)
{
}

CameraPublisher::~CameraPublisher()
{
    CAM_ERR("%s destruct publisher camera_id %d",  __func__, mCameraId);
}

bool  CameraPublisher::intializeBinderService()
{
    static bool isBinderInitialized = false;
    std::lock_guard<std::mutex> lock(cMutex);
    if (!isBinderInitialized) 
    {
         // We open the ION device here.
        cIonFd = open("/dev/ion", O_RDONLY);
        if (cIonFd < 0) 
        {
            CAM_ERR("%s Failed to open ion device",  __func__);
        }
        else
        {
            CAM_INFO("%s Opened ion_fd %d ",   __func__, cIonFd);
            CAM_INFO("%s Starting ION_CameraBufferPublisher's Binder server",  __func__);
            ProcessState::self()->startThreadPool();
            isBinderInitialized = true;
        }
    }
    return isBinderInitialized;
}

bool CameraPublisher::initialize()
{
    bool ok = intializeBinderService();
    if (ok) 
    {
        ok = (0 == mParams.init(mPtrCamera));
    }
 
 
    std::stringstream ss;
    ss << gFdMapperHeader << mCameraId;
    mBinderName = ss.str(); 

    if (ok) {
        sp<android::IServiceManager> sm(defaultServiceManager());
        sp<IBinder> ptrExistBinder = sm->checkService(String16(mBinderName.c_str()));
        if (! (ptrExistBinder == 0)) 
        {
            ok = false;
            CAM_ERR("%s binder %s already existed ",   __func__, mBinderName.c_str());
        }
        else
        {
            if (cDumpFrames) 
            {
                std::stringstream ss2;
                ss2 << cDumpDir << "/binder_" << mBinderName.c_str() << "_metadata_" << getTimeStamp() << ".txt";
                mDumpStream.open(ss2.str().c_str(), ios_base::out | ios_base::trunc);
                CAM_INFO("%s Tried open log file %s",  __func__, ss2.str().c_str());
            }
            sm->addService(String16(mBinderName.c_str()), this, false);
            CAM_INFO("%s publisher register binder %s ",   __func__, mBinderName.c_str());   
            
            for (int t = 0; t < MAX_TRACK_NUM; t++) 
            {
                mCameraTracks[t].mtx.lock();
                mCameraTracks[t].inService = true;
                mCameraTracks[t].mtx.unlock();
            }
            mPtrCamera->addListener(this);
            CAM_INFO("%s publisher camera_id %d starts listening to camera frames",   __func__, mCameraId);     
        }
    }
    
    return ok;
}

void CameraPublisher::deIntialize()
{
    // stop getting more frame callbacks from the camera device
    mPtrCamera->removeListener(this);
   
    // TBD release all frame references
    releaseAllFrames();

    // TBD remove the binder, how?
    CAM_INFO("%s TBD (dont know how) remove binder %s",  __func__, mBinderName.c_str()); 
    if (mDumpStream.is_open()) 
    {
        mDumpStream.close();
    }
}

void CameraPublisher::onError()
{
    mDeviceError = true;
    // TBD, what to do, terminate the binder? Or do
    //nothing, waiting for the master app of camera api caller
    // to take action and delete this camera instance and thus
    // also terminates the binder
    CAM_ERR("%s camera device (camera-id %d ) reported error",  __func__, mCameraId);
}

void CameraPublisher::returnFramesToCamera(FrameType t)
{
    tCameraFrame discardFrame;
    std::map<int, tCameraFrame>::iterator itr;
    bool stop = false;
    int purgeCount  = 0;
    int maxPurgeNum = (cBufferingLeast) ? cMaxBuffers:1;

    if (mCameraTracks[t].size < cMaxBuffers && !cBufferingLeast) 
    {
        return;
    }

    for (int seqNo = mCameraTracks[t].firstSeqNo; purgeCount < maxPurgeNum && seqNo >= 0 && seqNo <= mCameraTracks[t].lastSeqNo; seqNo++)
    {
        itr = mCameraTracks[t].fd_map.find(seqNo);
        discardFrame = itr->second;
        if (discardFrame.refCount > 1 &&  mCameraTracks[t].size < cMaxBuffers ) 
        {
            stop = true;
            CAM_DBG("%s stop purge, publisher track %d, buffer size %d seqNo %d refCount %d",  __func__, t,
                     mCameraTracks[t].size, seqNo, discardFrame.refCount);
        }
        
        if (stop)
        {
            break;
        }
        else
        {
            CAM_DBG("%s publisher track %d, buffer size %d fd_map_size %d purged frame seqNo %d fd %d",  __func__, t,
                    mCameraTracks[t].size,
                    mCameraTracks[t].fd_map.size(),
                    discardFrame.seqNo, discardFrame.pFrame->fd);
        
            mCameraTracks[t].fd_map.erase(itr);
            mCameraTracks[t].firstSeqNo++;
            if (mCameraTracks[t].firstSeqNo > mCameraTracks[t].lastSeqNo) 
            {
                mCameraTracks[t].firstSeqNo = -1;
                mCameraTracks[t].lastSeqNo = -1;
            }
            mCameraTracks[t].size--;
            purgeCount++;
            if ( discardFrame.refCount > 1) 
            {

                CAM_INFO("%s track %d release %d refs for fd %d, some client has risk of invalid data", 
                          __func__, t, discardFrame.refCount, discardFrame.pFrame->fd);
            }
            else
            {
                CAM_DBG("%s track %d release %d refs  for fd %d ",  __func__, t, discardFrame.refCount, discardFrame.pFrame->fd);
            }

            for (int i = 0; i < discardFrame.refCount; i++) 
            {
                discardFrame.pFrame->releaseRef();
                mCameraTracks[t].totalRefCount--;
            }
        }
    }

}

bool CameraPublisher::insertFrame(ICameraFrame* frame, FrameType t)
{
    
    CAM_DBG("%s publisher track %d buffers acquireRef frame fd %d",  __func__, t, frame->fd);
    tCameraFrame bufferedFrame;

    bufferedFrame.pFrame = frame;
    frame->acquireRef();  
    bufferedFrame.refCount = 1;
    bufferedFrame.metaData.publisherTimeStamp = camera::getTimeStamp();
    bufferedFrame.metaData.subscriberTimeStamp = 0;

    mCameraTracks[t].totalRefCount++;

    mCameraTracks[t].mtx.lock();
    returnFramesToCamera(t);
    std::map<int, tCameraFrame>::iterator it_fd_map;

    bufferedFrame.seqNo = mCameraTracks[t].accuCount++;

    if (mCameraTracks[t].firstSeqNo == -1)
    {
        mCameraTracks[t].firstSeqNo =  bufferedFrame.seqNo;
    }
    mCameraTracks[t].lastSeqNo =  bufferedFrame.seqNo;

    populateMetaData(frame, bufferedFrame.seqNo, &(bufferedFrame.metaData));

    mCameraTracks[t].fd_map[bufferedFrame.seqNo] = bufferedFrame;
    mCameraTracks[t].size++;
    
    
    CAM_DBG("%s publisher track %d buffers frame seqNo %d fd %d, qSize %d ",  __func__, t, bufferedFrame.seqNo,
             frame->fd, mCameraTracks[t].size);
    if (cDumpFrames) 
    {
        dumpFrame(t, &bufferedFrame);
    }
    std::unique_lock<std::mutex> lk(mCameraTracks[t].cv_mtx);
    mCameraTracks[t].cv.notify_all();
 
    mCameraTracks[t].mtx.unlock();
    return true;
}


ICameraFrame* CameraPublisher::getNextFrame(bool add_ref, int frame_type, int32_t prevSeqNo, tFrameMetaData * ptrMetaData, int32_t *errorCode) 
{
    ICameraFrame* f = 0;
    FrameType t = (FrameType) frame_type;

    if (mDeviceError) 
    {
        *errorCode = IION_FD_MAPPER_CODE_OTHER_PUBLISHER_ERROR;
        CAM_ERR("%s track %d stops publishing frames due to camera device error",  __func__, t );
        return f;
    }
    int isTrackRunning =  (frame_type == CAMERA_PREVIEW) ? (mPtrCamera->isPreviewRunning()) : (mPtrCamera->isRecordingRunning());
    if (isTrackRunning == 0) 
    {
        *errorCode = IION_FD_MAPPER_CODE_FRAME_TYPE_NOT_PUBLISHED;
         CAM_ERR("%s track %d is not running",  __func__, t);
         return f;
    }

    mCameraTracks[t].mtx.lock();
    if (mCameraTracks[t].size == 0 || !mCameraTracks[t].inService || prevSeqNo == mCameraTracks[t].lastSeqNo)
    {
        mCameraTracks[t].mtx.unlock();
        CAM_DBG("%s track %d need to wait for a new frame",  __func__, t);
        std::unique_lock<std::mutex> lk(mCameraTracks[t].cv_mtx);
        while (mCameraTracks[t].size == 0 || !mCameraTracks[t].inService || prevSeqNo == mCameraTracks[t].lastSeqNo)
        {
            if ( std::cv_status::timeout == mCameraTracks[t].cv.wait_for(lk,std::chrono::seconds(5)))
            {
                break;
            }
        }
        
        mCameraTracks[t].mtx.lock();
        CAM_DBG("%s track %d waited...and got one new frame back, qSize %d ",  __func__, t, mCameraTracks[t].size);
        if (mCameraTracks[t].size == 0 || !mCameraTracks[t].inService  || prevSeqNo == mCameraTracks[t].lastSeqNo) 
        {
            mCameraTracks[t].mtx.unlock();
            *errorCode = IION_FD_MAPPER_CODE_FRAME_TRACK_TIMED_OUT;
            return f;
        }
    }

    int32_t seqNo;
    if (prevSeqNo == -1)
    {
        seqNo = mCameraTracks[t].lastSeqNo;
    }
    else if (prevSeqNo >=  mCameraTracks[t].lastSeqNo) 
    {
        seqNo = mCameraTracks[t].lastSeqNo;
    }
    else if (prevSeqNo <  mCameraTracks[t].firstSeqNo) 
    {
        seqNo = mCameraTracks[t].firstSeqNo;
    }
    else
    {
        seqNo = prevSeqNo + 1;       
    }

    tCameraFrame bufferedFrame = mCameraTracks[t].fd_map[seqNo];
    f = bufferedFrame.pFrame;

    CAM_DBG("%s track %d  Got frame: seqNo %d , fd %d ",  __func__, t, bufferedFrame.seqNo, f->fd);
    if (add_ref) 
    {
        bufferedFrame.pFrame->acquireRef();
        bufferedFrame.refCount++;
        mCameraTracks[t].totalRefCount++;
        mCameraTracks[t].fd_map[seqNo] = bufferedFrame;
        CAM_DBG("%s track %d   acquireRef for fd %d ",  __func__, t, f->fd);
    }
    mCameraTracks[t].mtx.unlock();
    *ptrMetaData = bufferedFrame.metaData;
    *errorCode = IION_FD_MAPPER_CODE_OK;
    return f;
}

void CameraPublisher::releaseFrameRefCount(int type, int32_t seqNo)
{
    std::map<int, tCameraFrame>::iterator it_fd_map;
    FrameType t = (FrameType) type;
    ICameraFrame *frame = NULL;

    mCameraTracks[t].mtx.lock();
    if (seqNo < mCameraTracks[t].firstSeqNo ||seqNo > mCameraTracks[t].lastSeqNo) 
    {
        CAM_ERR("%s track %d  seqNo %d is outside %d ..  %d ",  __func__, t, 
                seqNo, mCameraTracks[t].firstSeqNo, mCameraTracks[t].lastSeqNo);
        return;
    }
    it_fd_map = mCameraTracks[t].fd_map.find(seqNo);
    if (it_fd_map != mCameraTracks[t].fd_map.end())
    {
        tCameraFrame bufferedFrame = it_fd_map->second;
        frame = bufferedFrame.pFrame;
        CAM_DBG("%s track %d   releaseRef for fd %d, refCount %d  ",  __func__, t, frame->fd,bufferedFrame.refCount);
        frame->releaseRef();
        bufferedFrame.refCount--;
        mCameraTracks[t].totalRefCount--;
        mCameraTracks[t].fd_map[seqNo] = bufferedFrame;
    } 
    else
    {
         CAM_ERR("%s track %d   fd %d is not found in all buffered frames ",  __func__, t, frame->fd);
    }

    mCameraTracks[t].mtx.unlock();
}

bool CameraPublisher::releaseAllFrames(CAMERA_PUBLISHER_FRAME_TYPE track)
{
    bool trackReleaseFrames[MAX_TRACK_NUM] =  {false, false};
    if (track == CAMERA_PUBLISHER_PREVIEW_FRAME || track == CAMERA_PUBLISHER_ALL_FRAME_TYPES) 
    {
        trackReleaseFrames[CAMERA_PREVIEW] = true;
    }
    if (track == CAMERA_PUBLISHER_VIDEO_FRAME || track == CAMERA_PUBLISHER_ALL_FRAME_TYPES)
{
        trackReleaseFrames[CAMERA_VIDEO] = true;
    }

    for ( int t = 0; t < MAX_TRACK_NUM; t++)
    {
        if (trackReleaseFrames[t]) 
    {
        mCameraTracks[t].mtx.lock();
        mCameraTracks[t].inService = false;
        mCameraTracks[t].mtx.unlock();
        }
    }

    for ( int t = 0; t < MAX_TRACK_NUM; t++) 
    {
        if (!trackReleaseFrames[t]) 
    {
            continue;
        }
        int maxWaitCycles = 3;
        while ( (mCameraTracks[t].totalRefCount > mCameraTracks[t].size) && (maxWaitCycles-- > 0))
        {
            // some clients haven't returned the fd, wait a while
            CAM_INFO("%s track %d totalRef %d wait ... ",  __func__, t, mCameraTracks[t].totalRefCount);
            usleep(150000);
        }
        if ( mCameraTracks[t].totalRefCount > mCameraTracks[t].size)
        {
            CAM_INFO("%s track %d totalRef %d, some clients are now risking accessing invalid data ", 
                                 __func__, t, mCameraTracks[t].totalRefCount);
        }
       
        mCameraTracks[t].mtx.lock();
        int32_t seqNo = mCameraTracks[t].firstSeqNo;
        while ( mCameraTracks[t].size > 0) 
        {
            tCameraFrame discardFrame = mCameraTracks[t].fd_map[seqNo];
            mCameraTracks[t].size-- ;

            CAM_INFO("%s track %d seqNo %d (last SeqNo %d ) release %d refs for fd %d ",  __func__, t, discardFrame.seqNo, 
                     mCameraTracks[t].lastSeqNo, discardFrame.refCount, discardFrame.pFrame->fd);
            for (int i = 0; i < discardFrame.refCount; i++) 
            {
                discardFrame.pFrame->releaseRef();
                mCameraTracks[t].totalRefCount--;
                
            }
            seqNo++;
        }
        mCameraTracks[t].fd_map.clear();
        mCameraTracks[t].totalRefCount = 0;
        mCameraTracks[t].size = 0;
        mCameraTracks[t].firstSeqNo = -1;
        mCameraTracks[t].lastSeqNo = -1;
        mCameraTracks[t].inService = true;
        mCameraTracks[t].mtx.unlock();
    }
    return true;
}

void CameraPublisher::onPreviewFrame(ICameraFrame* frame)
{
    std::stringstream ss;
    ss << "preview frame ts " << frame->timeStamp << " size " << frame->size; 
    CAM_DBG("%s  %s",  __func__, ss.str().c_str());

    insertFrame(frame, CAMERA_PREVIEW);
 
}
void CameraPublisher::onVideoFrame(ICameraFrame* frame)
{
    std::stringstream ss;
    ss << "video frame ts " << frame->timeStamp << " size " << frame->size; 
    CAM_DBG("%s %s",  __func__, ss.str().c_str());

    insertFrame(frame, CAMERA_VIDEO);
}
void CameraPublisher::onPictureFrame(ICameraFrame* frame)
{
     CAM_ERR("%s NO_OP", __func__);
}


void CameraPublisher::onParameterChange()
{
    CAM_INFO("%s re-initialize the parameter object mParams", __func__);
    mParams.init(mPtrCamera);
}
 



int32_t  CameraPublisher::mapFd(int32_t frame_type,  int32_t prev_seq_no, int32_t *error_code, camera::tFrameMetaData *meta_data) {

    ICameraFrame* f = getNextFrame(true, frame_type, prev_seq_no, meta_data, error_code);
    
    if (f) 
    {
        CAM_DBG("%s: got fd %d with increased RefCount",  __func__, f->fd);
        *error_code = IION_FD_MAPPER_CODE_OK;
        return f->fd;
    }
    else
    {
        CAM_ERR("%s: track %d no frame to publish for this client",  __func__, frame_type);
        return -1;
    }
}

int32_t CameraPublisher::releaseFd(int32_t frame_type,int32_t seq_no) 
{
    CAM_DBG("%s: track %d seqNo %d",  __func__, frame_type, seq_no);
    releaseFrameRefCount(frame_type, seq_no);
    return 1;
}

status_t CameraPublisher::onTransact(uint32_t code, const Parcel& data, Parcel* reply, uint32_t flags) 
{
  data.checkInterface(this);
  switch(code) 
  {
    case MAPFD: 
    {
        tFrameMetaData metaData;
        int32_t errorCode;
        int32_t clientId = data.readInt32();
        int32_t inType = data.readInt32();
        int32_t prevSeqNo = data.readInt32();
        CAM_DBG("%s: client %d request fd for track %d prevSeqNo %d ",  __func__, clientId, inType, prevSeqNo);
        int32_t serverFd = mapFd(inType,prevSeqNo, &errorCode, &metaData);
        CAM_DBG("%s: client %d mapFd returns fd %d  seqNo %d errorCode %d for track %d ",  __func__, clientId, serverFd,
                 metaData.seqNo,
                 errorCode, inType);
        
        reply->writeInt32(errorCode);

        if (serverFd >= 0) 
        {

            reply->writeFileDescriptor(serverFd);
           

            // write meta data
            writeMetaData(reply,  metaData);
        }
        
        return NO_ERROR;
    } 
    break;
    case RELEASEFD: 
    {
        int32_t clientId = data.readInt32();
        int32_t inType = data.readInt32();
        int32_t inSeqNo = data.readInt32();
        CAM_DBG("%s: client %d release  track %d seqNo %d ",  __func__, clientId, inType, inSeqNo);
        releaseFd(inType, inSeqNo);
        return NO_ERROR;
    } 
    break;
    default:
        return BBinder::onTransact(code, data, reply, flags);
  }
}

void CameraPublisher::writeMetaData(Parcel* reply, tFrameMetaData &metaData)
{
    reply->writeInt32(metaData.seqNo);
    reply->writeUint32(metaData.size);
    reply->writeUint64(metaData.timeStamp);
    reply->writeCString(metaData.previewFormat.c_str());

    reply->writeInt32((int32_t)metaData.previewSize.height);
    reply->writeInt32((int32_t)metaData.previewSize.width);

    reply->writeInt32((int32_t)metaData.previewFpsRange.min);
    reply->writeInt32((int32_t)metaData.previewFpsRange.max);
    reply->writeInt32((int32_t)metaData.previewFpsRange.step);
    
    reply->writeInt32((int32_t)metaData.videoSize.height);
    reply->writeInt32((int32_t)metaData.videoSize.width);
    
    reply->writeInt32((int32_t)metaData.videoFPS);

    reply->writeCString(metaData.focusMode.c_str());
    reply->writeCString(metaData.theISO.c_str());
    reply->writeCString(metaData.sharpnessMode.c_str());
    reply->writeCString(metaData.toneMapMode.c_str());
    reply->writeCString(metaData.whiteBalance.c_str());

    reply->writeInt32(metaData.sharpness);
    reply->writeInt32(metaData.brightness);
    reply->writeInt32(metaData.contrast);
    reply->writeInt32(metaData.targetExposureTime);

    reply->writeUint64(metaData.actualFrameExposureTime);
    reply->writeUint32(metaData.actualFrameGainValue);
    
    reply->writeUint64(metaData.actualFrameRollingShutterSkew);
    reply->writeUint64(metaData.actualFrameReadoutDuration);
    reply->writeUint64(metaData.actualFrameReadoutTimestamp);

    // for profiling purpose
    reply->writeUint64(metaData.publisherTimeStamp);
}

void CameraPublisher::dumpFrame(FrameType t, tCameraFrame * ptrFrameRecord)
{
    
    if ( mDumpStream.is_open())
    {
        std::stringstream ss;
        ss << ((t == CAMERA_PREVIEW)? "P " : "V ");
        dumpSubscribedFrameMetaData(ptrFrameRecord->metaData, ss);
        mDumpStream << ss.str() << endl;
    }
}

} /* namespace camera */
