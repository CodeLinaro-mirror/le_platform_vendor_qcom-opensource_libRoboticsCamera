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
#include <utils/String16.h>
#include <utils/Unicode.h>
#include <cutils/properties.h>

#include "camera_subscriber_impl.h"
#include "camera_log.h"
#include <stdint.h>
#include <cstring>
#include <map>

#undef TAG
#define TAG "LIBCAM_SUB"

#undef LOG_TAG
#define LOG_TAG "LIBCAM_SUB"

// Sleep for specified seconds to allow settling after parameter change

using namespace std;
using namespace android;

namespace camera
{


std::map<uint32_t, CameraSubscriber *> gSubscriberMap;

bool ICameraSubscriber::createInstance(uint32_t  cameraId, ICameraSubscriber * & ptrNewInstance)
{
    SystemProperties properties;
    getSystemProperties(properties);

    if (!properties.enablePublisher)
    {
        CAM_PRINT("%s system property libcam.enable.publish is 0, no publisher for cameraId %d",  __func__, cameraId);
        return false;
    }
 
    std::map<uint32_t, CameraSubscriber*>::iterator it;
    it =  gSubscriberMap.find((uint32_t)cameraId);
    if (it != gSubscriberMap.end()) 
    {
        CAM_ERR("%s publisher already created",  __func__);
        return false;
    }

    CameraSubscriber * ptrNewImplInstance = new CameraSubscriber(cameraId);
    bool ok = ptrNewImplInstance->initialize();
    if (ok) 
    {
        gSubscriberMap[cameraId] = ptrNewImplInstance; 
        ptrNewInstance = static_cast<ICameraSubscriber *>(ptrNewImplInstance);
        CAM_INFO("%s created subscriber, camera_id %d ",  __func__, cameraId);
    }
    else
    {
        delete ptrNewImplInstance;
    }
    return ok;
}

void ICameraSubscriber::deleteInstance(ICameraSubscriber* & ptrSubscriber)
{

    std::map<uint32_t, CameraSubscriber*>::iterator it;
    for (it = gSubscriberMap.begin(); it !=  gSubscriberMap.end(); it++) 
    {
        CameraSubscriber * ptrImplInstance = it->second;
        if ( static_cast<ICameraSubscriber*>(ptrImplInstance) == ptrSubscriber) 
        {
            gSubscriberMap.erase(it);
            ptrImplInstance->deIntialize();
            CAM_INFO("%s deleted subscriber, camera_id %d ",  __func__, ptrImplInstance->getCameraId());
            delete ptrImplInstance;        
            return;
        }
    }
}

bool ICameraSubscriber::getPublisherCameraIds(std::vector<uint32_t> & cameraIds)
{
    cameraIds.clear();
    sp<android::IServiceManager> sm = defaultServiceManager();
    if (sm == 0) 
    {
        CAM_ERR("%s Binder service manager is not available", __func__);
        return false;
    }
    Vector<String16>   svcList = sm->listServices();
    

    for (size_t i = 0; i < svcList.size(); i++) {
        String16 name16 = svcList[i];
        String8  name8(name16);
        const char* cStr = name8.string();
        
        CAM_INFO("%s binder service manager lists service %s",  __func__,cStr);
        if (strncmp(cStr, gFdMapperHeader, strlen(gFdMapperHeader)) == 0 ) 
        {
            sp<IBinder> binder = sm->checkService( name16);
            if (binder != 0) {
                if ( binder->isBinderAlive())
                {
                    uint32_t cameraId = (uint32_t)strtoul(cStr + strlen(gFdMapperHeader), NULL, 0);
                    cameraIds.push_back(cameraId);
                    CAM_INFO("%s add cameraId %d",  __func__, cameraId);
                }
                else
                {
                    CAM_ERR("%s binder service manager returns a dead binder %s ",  __func__, cStr);
                }
            }
            else
            {
                CAM_INFO("%s binder service manager lists %s but the binder is not alive",  __func__, cStr);
            }
        }

    }
    return (cameraIds.size() > 0);
}

} /* namespace camera */   
