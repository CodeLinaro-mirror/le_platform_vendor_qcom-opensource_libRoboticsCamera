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

#include "camera_subscriber.h"
#include "camera_pub_sub_impl_common.h"
#include "IIonFdMapper.h"
#include <string>
#include <thread>
#include <mutex>

#ifndef DISALLOW_COPY_AND_ASSIGN
#define DISALLOW_COPY_AND_ASSIGN(TypeName) \
  TypeName(const TypeName&);               \
  void operator=(const TypeName&)
#endif

namespace camera
{


class SubscriberCameraFrame: public ICameraSubscriberFrame
{

public:
    SubscriberCameraFrame() 
        : lastSeqNo(-1)
    {
        fd = -1;
    }

    virtual ~SubscriberCameraFrame()
    {
    }

    virtual bool getMetaData(tFrameMetaData & metaData)
    {
        metaData = this->metaData;
        return true;
    }

    // additional for subscriber frames
    int32_t lastSeqNo;

    tFrameMetaData metaData;

private:
       
};



class CameraSubscriber: public ICameraSubscriber, IIonFdMapperMonitorListener
{
    public:
        CameraSubscriber(uint32_t cameraId);
        virtual ~CameraSubscriber();

        bool initialize();
        bool deIntialize();

        virtual void addListener(ICameraSubsriberListener *listener);
        virtual void removeListener(ICameraSubsriberListener *listener);
        
        uint32_t getCameraId() const
        {
            return mCameraId;
        }

        /**
        * Start preview streaming
        */
        virtual bool startPreview();

        /**
        * Stop preview streaming
        */
        virtual void stopPreview();

        /**
         *  Is the subscriber getting preview frames from the camera and
         *  also distributing those frames to its listeners?
         * 
         * @return bool true -- yes
         */
        virtual bool isPreviewOn();


        /**
        * Start video recording stream 
        */
        virtual bool startRecording();

        /**
        * Stop video recording stream 
        */
        virtual void stopRecording();

         /**
         *  Is the subscriber getting recording(video) frames from the
         *  camera and also distributing those frames to its listeners?
         * 
         * @return bool true -- yes
         */
        virtual bool isRecordingOn();

        /**
         *  Is the pusblishing service of the camera is alive?
         * 
         * @return bool true -- yes
         */
        virtual bool isPublisherAlive();

        //IIonFdMapperDeathListener
       virtual void binderDead();

    private:
        static int  cIonFd;
        static std::mutex cMutex;

        DISALLOW_COPY_AND_ASSIGN(CameraSubscriber);

        uint32_t mCameraId;
        std::string mBinderName;
        sp<IIonFdMapper> mIonFdMapperProxy;
        sp<android::IBinder> mIBinder;
        sp<IonFdMapperBinderMonitor> mMonitor;

        std::vector<ICameraSubsriberListener *> mListeners;
        bool mDistributePreview;
        bool mDistributeVideo;
        SUBSCRIBER_STATUS mStatus;
        bool mIsPreviewPublished;
        bool mIsVideoPublished;
        bool mIsPublisherAlive;

        // frame context
        SubscriberCameraFrame mTracks[MAX_TRACK_NUM];
        SUBSCRIBER_STATUS getFrameDataPtr(FrameType type);
        void  returnIONBuf(FrameType type);
        void* mmapBinderFd(int32_t subscriberFd, uint32_t size);
        void distributeFrame(FrameType type);

        // subscriber thread
        std::thread *mPtrThread;
        static std::mutex mMutex;
        void execute();
        bool mTerminateThread;

};
   
} /* namespace camera */



