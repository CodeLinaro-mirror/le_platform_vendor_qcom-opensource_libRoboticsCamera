 /* Copyright (c) 2018 The Linux Foundation. All rights reserved.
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

#include <binder/Parcel.h>
#include "IIonFdMapper.h"
#include <utils/String8.h>
#include <sys/types.h>
#include <unistd.h>

#include <iostream>

#include "camera_log.h"

#undef TAG
#define TAG "LIBCAM_SUB_IONFD_MAP"

#undef LOG_TAG
#define LOG_TAG "LIBCAM_SUB_IONFD_MAP"

using namespace android;

IMPLEMENT_META_INTERFACE(IonFdMapper, "IonFdMapper"); 

BpIonFdMapper::BpIonFdMapper(const sp<IBinder>& impl) : BpInterface<IIonFdMapper>(impl) 
{
    my_id_ = (int32_t) getpid();
    CAM_INFO("%s created, client id %d ", __func__, my_id_);
}

int32_t BpIonFdMapper::mapFd(int32_t frame_type, int32_t prev_seq_no, int32_t *error_code, camera::tFrameMetaData *meta_data ) 
{
  Parcel data, reply;
  data.writeInterfaceToken(IIonFdMapper::getInterfaceDescriptor());
  data.writeInt32(my_id_);
  data.writeInt32(frame_type);
  data.writeInt32(prev_seq_no);

  CAM_DBG("%s stub client %d track %d prev_seq_no %d", __func__, my_id_, frame_type, prev_seq_no);
  
  remote()->transact(MAPFD, data, &reply);
  *error_code = reply.readInt32();

  if (*error_code != IION_FD_MAPPER_CODE_OK) 
  {
      CAM_ERR("%s binder returns error %d for track %d prev_seq_no %d", __func__, *error_code, frame_type, prev_seq_no);
      return -1;
  }
  int fd1 = reply.readFileDescriptor();
  if (fd1 < 0) 
  {
      CAM_ERR("%s binder returns bad fd %d for track %d prev_seq_no %d", __func__, fd1, frame_type, prev_seq_no);
      *error_code = IION_FD_MAPPER_CODE_OTHER_PUBLISHER_ERROR;
      return -1;
  }

  int32_t fd = dup(fd1);
  CAM_DBG("%s stub client %d track %d prev_seq_no %d, reply.fd %d dup.fd %d ", __func__, my_id_, frame_type, prev_seq_no, fd1, fd);
  // now read metadata
  readMetaData(&reply, meta_data);
  return fd;
}

void BpIonFdMapper::readMetaData(Parcel *reply, camera::tFrameMetaData *meta_data)
{
    meta_data->seqNo     = reply->readInt32();
    meta_data->size      = reply->readUint32();
    meta_data->timeStamp = reply->readUint64();
    meta_data->previewFormat =  std::string(reply->readCString());

    meta_data->previewSize.height = reply->readInt32();
    meta_data->previewSize.width = reply->readInt32();

    meta_data->previewFpsRange.min= reply->readInt32();
    meta_data->previewFpsRange.max= reply->readInt32();
    meta_data->previewFpsRange.step= reply->readInt32();

 
    meta_data->videoSize.height = reply->readInt32();
    meta_data->videoSize.width = reply->readInt32();

    meta_data->videoFPS = (camera::VideoFPS)reply->readInt32();
    
    meta_data->focusMode =  std::string(reply->readCString());
    meta_data->theISO =  std::string(reply->readCString());
    meta_data->sharpnessMode =  std::string(reply->readCString());
    meta_data->toneMapMode =  std::string(reply->readCString());
    meta_data->whiteBalance =  std::string(reply->readCString());
    
    meta_data->sharpness= reply->readInt32();
    meta_data->brightness = reply->readInt32();
    meta_data->contrast = reply->readInt32();
    meta_data->targetExposureTime  = reply->readInt32();

    meta_data->actualFrameExposureTime  = reply->readUint64();
    meta_data->actualFrameGainValue  = reply->readInt32();

    meta_data->actualFrameRollingShutterSkew  = reply->readUint64();
    meta_data->actualFrameReadoutDuration  = reply->readUint64();
    meta_data->actualFrameReadoutTimestamp  = reply->readUint64();
    meta_data->publisherTimeStamp = reply->readUint64();
}

int32_t BpIonFdMapper::releaseFd(int32_t frame_type,int32_t seq_no) 
{
  Parcel data, reply;
  data.writeInterfaceToken(IIonFdMapper::getInterfaceDescriptor());
  data.writeInt32(my_id_);
  data.writeInt32(frame_type);
  data.writeInt32(seq_no);
  
  CAM_DBG("%s stub client %d track %d seq_no %d", __func__, my_id_, frame_type, seq_no);
  
  remote()->transact(RELEASEFD, data, &reply);
  return 0;
}

IonFdMapperBinderMonitor::IonFdMapperBinderMonitor(sp<IBinder> &binder, IIonFdMapperMonitorListener* listener):
        mBinder(binder), mListener(listener)
{
}

bool IonFdMapperBinderMonitor::linkToDeath()
{
    sp<IBinder::DeathRecipient> recipient = (IBinder::DeathRecipient*) this;
    mBinder->linkToDeath(recipient, NULL, 0);
    return true; 
}
