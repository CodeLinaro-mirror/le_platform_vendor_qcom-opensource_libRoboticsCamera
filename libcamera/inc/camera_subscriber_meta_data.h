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

#include <cstdint>
#include <string>
#include <sstream>
#include "camera_parameters.h"

#ifndef DISALLOW_COPY_AND_ASSIGN
#define DISALLOW_COPY_AND_ASSIGN(TypeName) \
  TypeName(const TypeName&);               \
  void operator=(const TypeName&)
#endif

namespace camera
{

typedef struct
{
    int32_t seqNo;
    uint32_t size;
    uint64_t timeStamp;

    std::string previewFormat;
    ImageSize previewSize;
    Range previewFpsRange;

    ImageSize videoSize;
    VideoFPS videoFPS;

    std::string focusMode;
    std::string theISO;
    std::string sharpnessMode;
    std::string toneMapMode;

    std::string whiteBalance;
    int sharpness;
    int brightness;
    int contrast;

    int targetExposureTime;
    uint64_t actualFrameExposureTime;
    int32_t  actualFrameGainValue; 
    uint64_t actualFrameRollingShutterSkew;
    uint64_t actualFrameReadoutTimestamp;
    uint64_t actualFrameReadoutDuration;

    // for profiling purpose
    // time when this frame is sent from the publisher
    uint64_t publisherTimeStamp;
    // time when this frame is received by the subscriber
    uint64_t subscriberTimeStamp;
} tFrameMetaData;

void dumpSubscribedFrameMetaData(tFrameMetaData & metaData, std::stringstream & ss);

} /* namespace camera */



