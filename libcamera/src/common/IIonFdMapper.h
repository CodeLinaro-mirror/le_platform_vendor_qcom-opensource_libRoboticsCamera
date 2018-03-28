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

#pragma once
#include <binder/IInterface.h>
#include <binder/IBinder.h>
#include "camera_pub_sub_impl_common.h"
#include "camera_subscriber_meta_data.h"
#include <vector>
#include <cstdint>

using namespace android;
const int32_t IION_FD_MAPPER_CODE_OK = 0;
const int32_t IION_FD_MAPPER_CODE_FRAME_TYPE_NOT_PUBLISHED = 1;
const int32_t IION_FD_MAPPER_CODE_FRAME_TRACK_TIMED_OUT = 2;
const int32_t IION_FD_MAPPER_CODE_OTHER_PUBLISHER_ERROR = 3;



class IIonFdMapper : public IInterface {
public:
  enum {
    MAPFD = IBinder::FIRST_CALL_TRANSACTION,
    RELEASEFD
  };
  // Takes a file descriptor and maps into caller's process
  virtual int32_t     mapFd(int32_t frame_type, int32_t prev_seq_no, int32_t *error_code, camera::tFrameMetaData *meta_data ) = 0;
  // Takes a file descriptor and "releases" the corresponding ION buffer
  virtual int32_t     releaseFd(int32_t frame_type,int32_t seq_no)      = 0;
  
 

  DECLARE_META_INTERFACE(IonFdMapper);
};


class BnIonFdMapper : public BnInterface<IIonFdMapper> {
public:
  virtual status_t onTransact(uint32_t code, const Parcel& data, Parcel* reply, uint32_t flags = 0) = 0;
  
};



class BpIonFdMapper : public BpInterface<IIonFdMapper> {
public:
  BpIonFdMapper(const sp<IBinder>& impl);  
  virtual int32_t mapFd(int32_t frame_type,  int32_t prev_seq_no, int32_t *error_code, camera::tFrameMetaData *meta_data);
  virtual int32_t releaseFd(int32_t frame_type,int32_t seq_no);

private:
  int32_t my_id_;
  void readMetaData(Parcel *reply, camera::tFrameMetaData *meta_data);
};

class IIonFdMapperMonitorListener 
{
public:
    virtual void binderDead() = 0;
};

class IonFdMapperBinderMonitor: public IBinder::DeathRecipient
{
public:
    IonFdMapperBinderMonitor(sp<IBinder> &binder, IIonFdMapperMonitorListener* listener);
    void binderDied(const wp<IBinder>& who)
    {
        mListener->binderDead();
    }
    bool linkToDeath();
private:
    sp<IBinder> mBinder;
    IIonFdMapperMonitorListener *mListener;
};
