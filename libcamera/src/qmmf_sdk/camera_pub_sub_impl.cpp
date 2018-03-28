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

#include <iostream>
#include "camera_pub_sub_impl_common.h"
#include "camera_subscriber_meta_data.h"
#include "camera_log.h"
#include "camera_publisher_impl.h"
#include <time.h>
#include <cstdint>
#include <cstring>
#include <cutils/properties.h>

#undef TAG
#define TAG "LIBCAM_PUB_SUB"

// Sleep for specified seconds to allow settling after parameter change

using namespace std;

// declared in camera_log.h
int gLibCameraLogLevel = LIB_CAMERA_LOG_INFO;

namespace camera
{

void getSystemProperties(SystemProperties & properties)
{
    int8_t enablePublishing = property_get_bool("libcam.enable.publish", 1); // default is 1
    CAM_PRINT("libcam.enable.publish  %d", (int)enablePublishing);
    properties.enablePublisher = (enablePublishing != 0);
    
    int8_t  enableDumping = property_get_bool("libcam.enable.publish.dump", 0); // default is 0
    properties.dumpPublisherMetaData =  (enableDumping != 0);
    CAM_PRINT("libcam.enable.publish.dump %d", (int)enableDumping);

    char value[256];

    property_get("libcam.publish.buffer.policy", value, "max"); // default is max, other value is min
    CAM_PRINT("libcam.publish.buffer.policy %s", value);
    properties.leastPublisherBuffering = false;
    if ( strcmp(value, "min") == 0) 
    {
        properties.leastPublisherBuffering = true;
    }

    property_get("libcam.publish.buffer.max", value, "3"); // default is 3
    CAM_PRINT("libcam.publish.buffer.max %s", value);
    properties.publisherMaxBuffers = 3;
    int32_t num =  strtol(value, NULL, 0);
    if (num > 0 && num <= 5) 
    {
        properties.publisherMaxBuffers = num;
    }
   
    property_get("libcam.debug.level", value, "info");
    CAM_PRINT("libcam.debug.level %s", value);
    if ( strcmp(value, "error") == 0) 
    {
        properties.debugLogLevel = LIB_CAMERA_LOG_ERROR;
    }
    else if (strcmp(value, "info") == 0) 
    {
        properties.debugLogLevel = LIB_CAMERA_LOG_INFO;
    }
    else if (strcmp(value, "debug") == 0) 
    {
        properties.debugLogLevel = LIB_CAMERA_LOG_DEBUG;
    }
    else if (strcmp(value, "silent") == 0) 
    {
        properties.debugLogLevel = LIB_CAMERA_LOG_SILENT;
    }
    else
    {
        properties.debugLogLevel = LIB_CAMERA_LOG_INFO;
    }
    gLibCameraLogLevel = properties.debugLogLevel;

    property_get("libcam.dump.dir", value, "/data/misc/camera/dumps");
    CAM_PRINT("libcam.dump.dir %s", value);
    properties.dumpDir = std::string(value);
    
}


void CameraPublisher::populateMetaData(ICameraFrame *ptrFrame,  int32_t seqNo,tFrameMetaData * ptrMetaData)
{
   
    ptrMetaData->seqNo = seqNo;
    ptrMetaData->size = (uint32_t)ptrFrame->size;
    ptrMetaData->timeStamp = ptrFrame->timeStamp;
    
    ptrMetaData->previewFormat = mParams.getPreviewFormat();
    ptrMetaData->previewSize = mParams.getPreviewSize();
    ptrMetaData->previewFpsRange = mParams.getPreviewFpsRange();

    ptrMetaData->videoSize = mParams.getVideoSize();
    ptrMetaData->videoFPS = mParams.getVideoFPS();

    ptrMetaData->focusMode = mParams.getFocusMode();
    ptrMetaData->theISO = mParams.getISO();
    ptrMetaData->sharpnessMode = mParams.getSharpnessMode();
    ptrMetaData->toneMapMode = mParams.getToneMapMode();

    ptrMetaData->whiteBalance  = mParams.getWhiteBalance();
    ptrMetaData->sharpness  = mParams.getSharpness();

    // deprecated APIs for HAL3
    //ptrMetaData->brightness = mParams.getBrightness();
    //ptrMetaData->contrast = mParams.getContrast();
    ptrMetaData->brightness = -1;
    ptrMetaData->contrast = -1;

    // only HAL3 supports exposing following parameters
    ptrMetaData->targetExposureTime = mParams.getExposureTime();
    ptrMetaData->actualFrameExposureTime = mParams.getFrameExposureTime(ptrFrame);
    ptrMetaData->actualFrameGainValue = mParams.getFrameGainValue(ptrFrame);
    ptrMetaData->actualFrameRollingShutterSkew = mParams.getFrameRollingShutterSkew(ptrFrame);
    ptrMetaData->actualFrameReadoutTimestamp = mParams.getFrameReadoutTimestamp(ptrFrame);
    ptrMetaData->actualFrameReadoutDuration = mParams.getFrameReadoutDuration(ptrFrame);
}

} /* namespace camera */   
