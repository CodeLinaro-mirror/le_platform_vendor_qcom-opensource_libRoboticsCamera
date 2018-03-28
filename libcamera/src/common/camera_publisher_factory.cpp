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

#include "camera_publisher_impl.h"
#include "camera_log.h"
#include <stdint.h>
#include <cstdlib>
#include <cstring>
#include <sys/stat.h>
#include <sys/types.h>


#undef TAG
#define TAG "LIBCAM_PUB"

#undef LOG_TAG
#define LOG_TAG "LIBCAM_PUB"

// Sleep for specified seconds to allow settling after parameter change

using namespace std;
using namespace android;

namespace camera
{


std::map<uint32_t, CameraPublisher*> gPublisherMap;

bool ICameraPublisher::createInstance(uint32_t cameraId, ICameraDevice *device, ICameraPublisher * & ptrNewInstance)
{
    SystemProperties properties;
    getSystemProperties(properties);

   if (!properties.enablePublisher )
    {
        CAM_PRINT("%s system property libcam.enable.publish is 0, no publisher for cameraId %d",  __func__, cameraId);
        return false;
    }
    
    CameraPublisher::cDumpFrames =  properties.dumpPublisherMetaData;
    CameraPublisher::cBufferingLeast = properties.leastPublisherBuffering;
    CameraPublisher::cMaxBuffers = properties.publisherMaxBuffers;
    CameraPublisher::cDumpDir = properties.dumpDir;
    if (access(CameraPublisher::cDumpDir.c_str(), 0) != 0)
    {
        int status = mkdir(CameraPublisher::cDumpDir.c_str(), 0666);
        if(status==0)
        {
            CAM_PRINT("%s created dump directory %s!\n", __func__,CameraPublisher::cDumpDir.c_str());
        }
        else
        {
            CAM_ERR("%s failed to create dump directory %s, use current directory instead\n", __func__,CameraPublisher::cDumpDir.c_str());
            CameraPublisher::cDumpDir = std::string(".");   
        }
    }
   

    std::map<uint32_t, CameraPublisher*>::iterator it;
    it =  gPublisherMap.find((uint32_t)cameraId);
    if (it != gPublisherMap.end()) 
    {
        CAM_ERR("%s publisher already created",  __func__);
        return false;
    }

    CameraPublisher * ptrNewImplInstance = new CameraPublisher(cameraId, device);
    bool ok = ptrNewImplInstance->initialize();
    if (ok) 
    {
        gPublisherMap[(uint32_t)cameraId] = ptrNewImplInstance; 
        ptrNewInstance = static_cast<ICameraPublisher *>(ptrNewImplInstance);
        CAM_INFO("%s created publisher, camera_id %d ",  __func__, cameraId);
    }
    else
    {
        delete ptrNewImplInstance;
    }
    return ok;
}

bool ICameraPublisher::deleteInstance(uint32_t  cameraId)
{
    std::map<uint32_t, CameraPublisher*>::iterator it;
    it =  gPublisherMap.find((uint32_t)cameraId);
    if (it == gPublisherMap.end()) 
    {
        CAM_ERR("%s publisher for camera_id %d was never created",  __func__, cameraId);
        return false;
    }
    CameraPublisher * ptrImplInstance = it->second;
    gPublisherMap.erase(it);
    ptrImplInstance->deIntialize();
    delete ptrImplInstance;
    CAM_INFO("%s deleted publisher, camera_id %d ",  __func__, cameraId);
    return true;
}

ICameraPublisher* ICameraPublisher::getInstance(uint32_t  cameraId)
{
    ICameraPublisher* ptr = NULL;
    std::map<uint32_t, CameraPublisher*>::iterator it;
    it =  gPublisherMap.find((uint32_t)cameraId);
    if (it != gPublisherMap.end()) 
    {
        ptr = static_cast<ICameraPublisher*>(it->second);
    }
    else
    {
         CAM_ERR("%s publisher for camera_id %d was not created",  __func__, cameraId);
    }
    return ptr;
}

bool ICameraPublisher::releaseAllFrames(uint32_t  cameraId, CAMERA_PUBLISHER_FRAME_TYPE track)
{
    bool ok = true;
    std::map<uint32_t, CameraPublisher*>::iterator it;
    it =  gPublisherMap.find((uint32_t)cameraId);
    if (it == gPublisherMap.end()) 
    {
        CAM_ERR("%s publisher for camera_id %d was never created",  __func__, cameraId);
        return false;
    }
    CameraPublisher* ptrImplInstance = it->second;
    ok = ptrImplInstance->releaseAllFrames(track);
    return ok;
}

void ICameraPublisher::informParameterChange(uint32_t cameraId)
{
    std::map<uint32_t, CameraPublisher*>::iterator it;
    it =  gPublisherMap.find((uint32_t)cameraId);
    if (it != gPublisherMap.end()) 
    {
        CameraPublisher* ptrImplInstance = it->second;
        ptrImplInstance->onParameterChange();
    }
}

} /* namespace camera */   
