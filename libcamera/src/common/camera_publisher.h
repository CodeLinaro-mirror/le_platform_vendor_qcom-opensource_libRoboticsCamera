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

#include "camera.h"
#include <stdint.h>

#ifndef DISALLOW_COPY_AND_ASSIGN
#define DISALLOW_COPY_AND_ASSIGN(TypeName) \
  TypeName(const TypeName&);               \
  void operator=(const TypeName&)
#endif

namespace camera
{

enum CAMERA_PUBLISHER_FRAME_TYPE
{
    CAMERA_PUBLISHER_PREVIEW_FRAME,
    CAMERA_PUBLISHER_VIDEO_FRAME,
    CAMERA_PUBLISHER_ALL_FRAME_TYPES
};

class ICameraPublisher : public ICameraListener 
{

    public:
        /**
         * Create a publisher instance
         *  A publisher itself is a listener of a particular
         *  ICameraDevice identfied by the cameraId.The listener
         *  callbacks stores the ICameraFrame in a queue, and distrubues
         *  the ICameraFrame fd (ION memory handle) to its subscribers
         *  via binder calls
         * 
         * @param cameraId  -- camera id
         * @param device    -- ICameraDevice instance
         * @param ptrNewInstance[out] newly created publisher instance 
         * 
         * @return bool: true -- the publisher registered itself as 
         *         "IonFdMapper_camera-id" to binder service manager,
         *         e.g. "IonFdMapper_0".
         *        Added itself as a listener to the device, and is ready
         *         to listen to frames, and distribute their fds
         */
        static bool createInstance(uint32_t  cameraId, ICameraDevice *device, ICameraPublisher * & ptrNewInstance);

        /**
         *  Delete the publisher instance
         *     returns all buffered ICameraFrame back to the camera
         *     device stopped listening more frames took itself out the
         *     list of services in binder service manager
         * @param cameraId  camera id associated with the publisher
         * 
         * @return bool true -- all resource releases were OK
         */
        static bool deleteInstance(uint32_t  cameraId);

        /**
         * 
         *  return a publisher instance
         * 
         * @param cameraId 
         * 
         * @return ICameraPublisher* 
         */
        static ICameraPublisher* getInstance(uint32_t  cameraId);

        /** 
         * Demand the publisher to release all frame refrences that it
         * is holding now 
        * 
        * @return bool true -- all buffered frames were released
        */
        static bool releaseAllFrames(uint32_t  cameraId,CAMERA_PUBLISHER_FRAME_TYPE track = CAMERA_PUBLISHER_ALL_FRAME_TYPES);

        /**
         *  ICameraDevice informs that some camera parameters have
         *  changed
         * 
         * @param cameraId 
         */
    
        static void informParameterChange(uint32_t cameraId);

        /* ICameraListener  methods */
        /**
         *  callback to get error nofification from ICameraDevice
         * 
         */
        virtual void onError() = 0;

        /**
         *  callback to get preview frame
         * 
         * @param frame 
         */
        virtual void onPreviewFrame(ICameraFrame* frame) = 0;

        /**
         *  callback to get video frame
         * 
         * @param frame 
         */
        virtual void onVideoFrame(ICameraFrame* frame) = 0;
        /**
         *  callback to get picture frame
         * 
         * @param frame 
         */
        virtual void onPictureFrame(ICameraFrame* frame) = 0;

        /**
         *  callback to get meta data frame
         * 
         * @param frame 
         */
        virtual void onMetadataFrame(ICameraFrame *frame) = 0;
    protected:
        ICameraPublisher() {};
        virtual ~ICameraPublisher() {};
    private:
        DISALLOW_COPY_AND_ASSIGN(ICameraPublisher);
};
   
} /* namespace camera */



