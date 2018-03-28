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

#include <time.h>
#include <cstdint>
#include <cstring>
#include <cutils/properties.h>

// Sleep for specified seconds to allow settling after parameter change

using namespace std;


namespace camera
{

const char*  gFdMapperHeader = "IonFdMapper_";

void dumpSubscribedFrameMetaData(tFrameMetaData & metaData, std::stringstream & ss)
{
    ss << "seqNo " << metaData.seqNo << endl;
    ss << "size " << metaData.size<< endl;
    ss << "timeStamp " << metaData.timeStamp<< endl;

    ss << "previewFormat " << metaData.previewFormat<< endl;

    ss << "previewSize.height " << metaData.previewSize.height<< endl;
    ss << "previewSize.width " << metaData.previewSize.width << endl;

    ss << "previewFpsRange.min " << metaData.previewFpsRange.min/1000 << endl;
    ss << "previewFpsRange.max " << metaData.previewFpsRange.max/1000 << endl;
    ss << "previewFpsRange.step " << metaData.previewFpsRange.step << endl;

    ss << "videoSize.height " << metaData.videoSize.height<< endl;
    ss << "videoSize.width " << metaData.videoSize.width << endl;

    ss << "focusMode " << metaData.focusMode << endl;
    ss << "ISO " << metaData.theISO << endl;
    ss << "sharpnessMode " << metaData.sharpnessMode << endl;
    ss << "toneMapMode " << metaData.toneMapMode << endl;
    ss << "whiteBalance " << metaData.whiteBalance << endl;

    ss << "sharpness " << metaData.sharpness << endl;
    ss << "brightness " << metaData.brightness << endl;
    ss << "contrast " << metaData.contrast << endl;
    ss << "target exposureTime " << metaData.targetExposureTime << endl;

    ss << "actualFrameExposureTime " << metaData.actualFrameExposureTime << endl;
    ss << "actualFrameGainValue " << metaData.actualFrameGainValue << endl;
    ss << "actualFrameRollingShutterSkew " << metaData.actualFrameRollingShutterSkew << endl;
    ss << "actualFrameReadoutDuration " << metaData.actualFrameReadoutDuration << endl;
    ss << "actualFrameReadoutTimestamp " << metaData.actualFrameReadoutTimestamp << endl; 

    ss << "publisherTimeStamp " << metaData.publisherTimeStamp << endl;
    ss << "subscriberTimeStamp " << metaData.subscriberTimeStamp << endl;
}

uint64_t getTimeStamp()
{
    struct timespec clockTime;
    clock_gettime(CLOCK_REALTIME, &clockTime);
    uint64_t ts = uint64_t(clockTime.tv_sec) * 1000000 + clockTime.tv_nsec /1000;
    return ts;
}


} /* namespace camera */   
