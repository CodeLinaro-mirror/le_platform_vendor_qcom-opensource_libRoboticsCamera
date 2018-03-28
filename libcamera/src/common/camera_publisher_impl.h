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
#pragma once

#include "camera_publisher.h"
#include "camera_parameters.h"
#include "camera_pub_sub_impl_common.h"
#include "camera_subscriber_meta_data.h"
#include "IIonFdMapper.h"
#include <stdint.h>
#include <string>
#include <mutex>
#include <condition_variable>
#include <map>
#include <fstream>

using namespace std;
using namespace android;

// Sleep for specified seconds to allow settling after parameter change

namespace camera
{

class tCameraFrame
{
    public:
        ICameraFrame * pFrame;
        int32_t refCount;
        int32_t seqNo;
        tFrameMetaData metaData;

        tCameraFrame()
        : pFrame(NULL), refCount(0), seqNo(-1)
        {
        }
        ~tCameraFrame() 
        {
        }
} ;

class CameratTrackContext
{
    public:
        int32_t firstSeqNo;
        int32_t lastSeqNo;
        std::map<int32_t, tCameraFrame> fd_map;
        std::mutex mtx;
        std::mutex cv_mtx;
        std::condition_variable cv;
        int32_t accuCount;
        int32_t totalRefCount;
        int32_t size;
        bool inService;
        CameratTrackContext()
        : firstSeqNo(-1), lastSeqNo(-1), accuCount(0), totalRefCount(0),size(0),inService(false)
        {
        }
        ~CameratTrackContext()
        {
        }
};

class CameraPublisher : public ICameraPublisher, public BnIonFdMapper
{
    public:
        CameraPublisher(uint32_t  camereId, ICameraDevice *device);
        ~CameraPublisher();
        bool initialize();
        void deIntialize();

        /* ICameraListener  methods */
        virtual void onError();
        virtual void onPreviewFrame(ICameraFrame* frame);
        virtual void onVideoFrame(ICameraFrame* frame);
        virtual void onPictureFrame(ICameraFrame* frame);
        virtual void onMetadataFrame(ICameraFrame *frame) {};

        /* tell the publisher that camera paramters have been changed*/
        virtual void onParameterChange();

        /* BnIonFdMapper methods*/
        virtual int32_t mapFd(int32_t frame_type,  int32_t prev_seq_no, int32_t *error_code, camera::tFrameMetaData *meta_data);
        virtual int32_t releaseFd(int32_t frame_type,int32_t seq_no);
        virtual status_t onTransact(uint32_t code, const Parcel& data, Parcel* reply, uint32_t flags);

        /* onTransact helper functions*/
        void writeMetaData(Parcel* reply, tFrameMetaData & metaData);

    /**
     * Demand the publisher to release all frame refrences that it 
     * is holding now 
     * 
     * @return bool 
     */
    
        virtual bool releaseAllFrames(CAMERA_PUBLISHER_FRAME_TYPE track = CAMERA_PUBLISHER_ALL_FRAME_TYPES);

        // store least number of frames for clients
        static bool cBufferingLeast;
        // for debugging purpose
        static bool cDumpFrames;
        static int32_t cMaxBuffers;
        static std::string cDumpDir;
    private:
        // class member, singleton among all instances of publishers
        static bool intializeBinderService();
        static int  cIonFd;
        static std::mutex cMutex;
  

        // for debugging purpose
        std::ofstream mDumpStream;   

        bool insertFrame(ICameraFrame* frame, FrameType t);
        void populateMetaData(ICameraFrame *ptrFrame, int32_t seqNo, tFrameMetaData * ptrMetaData);
        ICameraFrame* getNextFrame(bool add_ref, int frame_type, int32_t prevSeqNo, tFrameMetaData * ptrMetaData,int32_t *errorCode);
        void releaseFrameRefCount(int frameType, int32_t seqNo);
        void returnFramesToCamera(FrameType t);
        void dumpFrame(FrameType t, tCameraFrame * ptrFrameRecord);
         
        DISALLOW_COPY_AND_ASSIGN(CameraPublisher);
        // the camera that this publisher is listening for frames
        uint32_t  mCameraId;
        ICameraDevice*  mPtrCamera;
        CameraParams mParams;
        bool mDeviceError;

        // frame bookkeeping
        CameratTrackContext mCameraTracks[MAX_TRACK_NUM];

        // subscriber bookkeeping
        string mBinderName;

};   
     
} /* namespace camera */     
