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

/*************************************************************************
*
*Application Notes:  Refer readme.md
*
****************************************************************************/

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <syslog.h>
#include <inttypes.h>
#include <unistd.h>
#include <sys/types.h>
#include <pthread.h>
#include <sys/time.h>
#include <errno.h>
#include <sys/stat.h>
#include <algorithm>
#include <iostream>
#include <sstream>
#include <fstream>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <chrono>
#include "camera_subscriber.h"



#define QCAMERA_DUMP_LOCATION "/data/misc/camera/dumps/"

using namespace std;
using namespace camera;

enum CamFunction {
    CAM_FUNC_HIRES = 0,             //hi-res
    CAM_FUNC_LEFT_SENSOR = 3,       //left ov
    CAM_FUNC_TRACKING = 1,          //tracking ov
    CAM_FUNC_RIGHT_SENSOR = 4,      //right ov
    CAM_FUNC_STEREO = 2,            // _todo, stereo
    CAM_FUNC_TOF = 5,
    CAM_FUNC_MAX,
};

enum AppLoglevel {
    CAM_LOG_SILENT = 0,
    CAM_LOG_ERROR = 1,
    CAM_LOG_INFO = 2,
    CAM_LOG_DEBUG = 3,
    CAM_LOG_MAX,
};

#define MAX_BUF_SIZE 256
/**
*  Helper class to store all parameter settings
*/
class TestConfig
{
public:
    bool dumpFrames;
    bool dumpMetaData;
    bool infoMode;
    bool testVideo;
    int runTime;
    AppLoglevel logLevel;
    int statsLogMask;
    int userProvidedCameraId;

    TestConfig():
        dumpFrames(false),
        dumpMetaData(false),
        infoMode(false),
        testVideo(false),
        runTime(10), // seconds
        logLevel(CAM_LOG_DEBUG),
        statsLogMask(STATS_NO_LOG),
        userProvidedCameraId(0)
    {
    }
};

/**
 * CLASS  CameraTest
 *
 * - inherits ICameraListers which provides core functionality
 * - User must define onPreviewFrame (virtual) function. It is
 *    the callback function for every preview frame.
 * - If user is using VideoStream then the user must define
 *    onVideoFrame (virtual) function. It is the callback
 *    function for every video frame.
 * - If any error occurs,  onError() callback function is
 *    called. User must define onError if error handling is
 *    required.
 */
class CameraSubscriberTest : public ICameraSubsriberListener
{
public:

    CameraSubscriberTest();
    CameraSubscriberTest(const TestConfig& config);
    ~CameraSubscriberTest();
    bool run();

    bool initialize(int camId);

    /* listener methods */
    virtual void onError(camera::SUBSCRIBER_STATUS status);
    virtual void onPreviewFrame(ICameraSubscriberFrame* frame);
    virtual void onVideoFrame(ICameraSubscriberFrame* frame);

    void dumpMetaData(tFrameMetaData & metaData, bool isVideoFrame);
private:
    TestConfig config_;
    ICameraSubscriber *camera_;
    int camId_;

    uint64_t pTimeStampPrev_;
    float pFpsAvg_; 
    int32_t pFrameCount_;

    uint64_t  vTimeStampPrev_;
    float vFpsAvg_;
    int32_t vFrameCount_;

    bool stopNow_;
    std::mutex cv_mtx_;
    std::condition_variable cv_;


    uint64_t pReceivedTimeStampPrev_;
    uint64_t vReceivedTimeStampPrev_;

    std::ofstream vMetaDataLogStream_;
    std::ofstream pMetaDataLogStream_;
    
};

CameraSubscriberTest::CameraSubscriberTest() :
    camera_(NULL),camId_(-1),
    pTimeStampPrev_(0),
    pFpsAvg_(0),
    pFrameCount_(0),
    vTimeStampPrev_(0),
    vFpsAvg_(0),
    vFrameCount_(0),
    stopNow_(false),
    pReceivedTimeStampPrev_(0),
    vReceivedTimeStampPrev_(0)
{
 
}

CameraSubscriberTest::CameraSubscriberTest(const TestConfig& config) :
    config_(config),
    camera_(NULL),camId_(-1),
    pTimeStampPrev_(0),
    pFpsAvg_(0),
    pFrameCount_(0),
    vTimeStampPrev_(0),
    vFpsAvg_(0),
    vFrameCount_(0),
    stopNow_(false),
    pReceivedTimeStampPrev_(0),
    vReceivedTimeStampPrev_(0)
{
}

bool CameraSubscriberTest::initialize(int camId)
{
    bool rc;
    rc = ICameraSubscriber::createInstance(camId, camera_);
   
    if (!rc) 
    {
        printf("could not open camera subscriber for cam_id %d, rc %d\n", camId, rc);
        return rc;
    }
    if (config_.dumpMetaData) 
    {
        char name[MAX_BUF_SIZE];
        snprintf(name, MAX_BUF_SIZE, QCAMERA_DUMP_LOCATION "P_CAM_%d_%d_META_DATA.txt", camId, getpid());
        pMetaDataLogStream_.open(name, ios_base::out | ios_base::trunc);
        printf("Preview frame meta data will be saved in %s\n",name);
        snprintf(name, MAX_BUF_SIZE, QCAMERA_DUMP_LOCATION "V_CAM_%d_%d_META_DATA.txt", camId, getpid());
        vMetaDataLogStream_.open(name, ios_base::out | ios_base::trunc);
        printf("Video frame meta data will be saved in %s\n",name);
    }
    if (rc)
    {
        camera_->addListener(this);
        camId_ = camId;
    }

    return rc;
}

CameraSubscriberTest::~CameraSubscriberTest()
{
    if (camId_ >= 0) {
        ICameraSubscriber::deleteInstance(camera_);
    }
    if (vMetaDataLogStream_.is_open()) 
    {
        vMetaDataLogStream_.close();
    }
    if (pMetaDataLogStream_.is_open()) 
    {
        pMetaDataLogStream_.close();
    }
}

static int dumpToFile(uint8_t* data, uint32_t size, char* name)
{
    FILE* fp;
    fp = fopen(name, "wb");
    if (!fp) {
        printf("fopen failed for %s\n", name);
        return -1;
    }
    fwrite(data, size, 1, fp);
    printf("saved filename %s\n", name);
    fclose(fp);
    return 0;
}

static inline uint32_t align_size(uint32_t size, uint32_t align)
{
    return ((size + align - 1) & ~(align-1));
}


/* 
    struct timespec waitTime;
    struct timeval now;
    gettimeofday(&now, NULL);
    waitTime.tv_sec = now.tv_sec + TAKEPICTURE_TIMEOUT_MS/MS_PER_SEC;
    waitTime.tv_nsec = now.tv_usec * NS_PER_US + (TAKEPICTURE_TIMEOUT_MS % MS_PER_SEC) * NS_PER_MS;
   
    while (isPicDone == false) {
        rc = pthread_cond_timedwait(&cvPicDone, &mutexPicDone, &waitTime);
        if (rc == ETIMEDOUT) {
            printf("error: takePicture timed out\n");
            break;
        }
    }
    pthread_mutex_unlock(&mutexPicDone);
*/
  

void CameraSubscriberTest::onError(camera::SUBSCRIBER_STATUS status)
{
    switch (status) 
    {
    case camera::SUBSCRIBER_MMAP_ERROR:
        {
            printf("MMAP call error !, aborting\n");
            std::unique_lock<std::mutex> lk(cv_mtx_);
            stopNow_ = true;
            cv_.notify_all();
        }
        break;
    case camera::PUBLISHER_OUT_OF_SERVICE:
        {
            printf("publisher may be dead, aborting\n");
            std::unique_lock<std::mutex> lk(cv_mtx_);
            stopNow_ = true;
            cv_.notify_all();
        }
        break;
    case camera::PUBLISHER_NO_VIDEO_STREAM:
         printf("Publisher video stream N/A\n");
        break;
    case camera::PUBLISHER_NO_PREVIEW_STREAM:
        printf("Publisher preview stream N/A\n");
        break;
    case camera::PUBLISHER_VIDEO_STREAM_TIMED_OUT:
        printf("Publisher video stream timed out\n");
        break;
    case camera::PUBLISHER_PREVIEW_STREAM_TIMED_OUT:
        printf("Publisher preview stream timed out\n");
        break;
    case camera::PUBLISHER_OTHER_ERRORS:
        printf("Publisher unspecified error, wait\n");
        break;
    default:
        break;
    }
}


/**
 *
 * FUNCTION: onPreviewFrame
 *
 *  - This is called every frame I
 *  - In the test app, we save files only after every 30 frames
 *  - In parameter frame (ICameraFrame) also has the timestamps
 *    field which is public
 *
 * @param frame
 *
 */
void CameraSubscriberTest::onPreviewFrame(ICameraSubscriberFrame *frame)
{
    if (stopNow_) 
    {
        return;
    }

    camera::tFrameMetaData metaData;
    frame->getMetaData(metaData);
    if (config_.dumpMetaData) 
    {
        dumpMetaData(metaData, false);
    }

    uint64_t diff = frame->timeStamp - pTimeStampPrev_;
    //pFpsAvg_ = ((pFpsAvg_ * pFrameCount_) + (1e9 / diff)) / (pFrameCount_ + 1);
    if (diff != 0) 
    {
        pFpsAvg_ = pFpsAvg_ + ((1e9 / diff) - pFpsAvg_) / (pFrameCount_ + 1);
    }
    pFrameCount_++;
    pTimeStampPrev_  = frame->timeStamp;

    if (pFrameCount_ > 0 && pFrameCount_ % 30 == 0) 
    {
        if (config_.dumpFrames) {
            char name[MAX_BUF_SIZE];
            snprintf(name, MAX_BUF_SIZE, QCAMERA_DUMP_LOCATION "P_CAM%d_PID%d_SEQ%04d_SIZE%dx%d.%s",
                     camId_,
                     getpid(), 
                     metaData.seqNo, 
                     metaData.previewSize.width, 
                     metaData.previewSize.height, 
                     metaData.previewFormat.c_str());
            dumpToFile(frame->data, frame->size, name);      
        }
        printf("subscribed preview frame count %d, last seqNo %d, fps %f\n", pFrameCount_, metaData.seqNo, pFpsAvg_);
    }

}


/**
 *
 * FUNCTION: onVideoFrame
 *
 *  - This is called every frame I
 *  - In the test app, we save files only after every 30 frames
 *  - In parameter frame (ICameraFrame) also has the timestamps
 *    field which is public
 *
 * @param frame
 *
 */
void CameraSubscriberTest::onVideoFrame(ICameraSubscriberFrame* frame)
{
    if (stopNow_) 
    {
        return;
    }
    camera::tFrameMetaData metaData;
    frame->getMetaData(metaData);
    if (config_.dumpMetaData) 
    {
        dumpMetaData(metaData, true);
    }

    uint64_t diff = frame->timeStamp - vTimeStampPrev_;
    //vFpsAvg_ = ((vFpsAvg_ * vFrameCount_) + (1e9 / diff)) / (vFrameCount_ + 1);
    if (diff != 0) {
        vFpsAvg_ = vFpsAvg_ + ((1e9 / diff) - vFpsAvg_) / (vFrameCount_ + 1);
    }
    vFrameCount_++;
    vTimeStampPrev_  = frame->timeStamp;

    if (vFrameCount_ > 0 && vFrameCount_ % 30 == 0) 
    {
        if (config_.dumpFrames) 
        {
            char name[MAX_BUF_SIZE];
            snprintf(name, MAX_BUF_SIZE, QCAMERA_DUMP_LOCATION "V_CAM%d_PID%d_SEQ%04d_SIZE%dx%d.%s", 
                     camId_,
                     getpid(), 
                     metaData.seqNo,
                     metaData.videoSize.width, metaData.videoSize.height,
                     metaData.previewFormat.c_str());
            dumpToFile(frame->data, frame->size, name); 
        }
        
         printf("subscribed video frame count %d, last seqNo %d, fps %f\n", vFrameCount_, metaData.seqNo, vFpsAvg_);     
    }
}

void CameraSubscriberTest::dumpMetaData(tFrameMetaData & metaData, bool isVideoFrame)
{
    std::ofstream *ssPtr = isVideoFrame ? (&vMetaDataLogStream_) : (&pMetaDataLogStream_);
    uint64_t *ts = isVideoFrame ? (&vReceivedTimeStampPrev_) : (&pReceivedTimeStampPrev_);
    int64_t interval = metaData.subscriberTimeStamp - *ts;
    int64_t latency = metaData.subscriberTimeStamp - metaData.publisherTimeStamp;
    *ts = metaData.subscriberTimeStamp;
    
    if (ssPtr->is_open()) 
    {
        std::stringstream ss;
        camera::dumpSubscribedFrameMetaData(metaData, ss);
        ss << "interval_us " << interval << endl;
        ss << "latency_us " << latency << endl;
        (*ssPtr) << ss.str() << endl;
        (*ssPtr) << endl;
    }
}



bool CameraSubscriberTest::run()
{
    bool rc = false;
    

    int camId = config_.userProvidedCameraId ;
 
    rc = initialize(camId);
    if (!rc) {
        return rc;
    }

    /* initialize perf counters */
    vFrameCount_ = 0;
    pFrameCount_ = 0;
    vFpsAvg_ = 0.0f;
    pFpsAvg_ = 0.0f;


    /* starts the preview stream. At every preview frame onPreviewFrame( ) callback is invoked */
    printf("start preview\n");
    camera_->startPreview();
  
    if (config_.testVideo  == true ) {
        /* starts video stream. At every video frame onVideoFrame( )  callback is invoked */
        printf("start recording\n");
        camera_->startRecording();
    }

    printf("run for %d seconds\n", config_.runTime);
    if (!stopNow_) 
    {  
        std::unique_lock<std::mutex> lk(cv_mtx_);
        cv_.wait_for(lk,std::chrono::seconds(config_ .runTime));
    }


    /* After the sleep interval stop preview stream, stop video stream and end application */
    if (config_.testVideo  == true) {
        printf("stop recording\n");
        camera_->stopRecording();
    }

    printf("stop preview\n");
    camera_->stopPreview();

    printf("Average preview FPS = %.2f\n", pFpsAvg_);
    if( config_.testVideo  == true )
        printf("Average video FPS = %.2f\n", vFpsAvg_);
    rc = !stopNow_;
    return rc;
}

const char usageStr[] =
    "Camera Subscriber API test application \n"
    "\n"
    "usage: camera-subscriber-test [options]\n"
    "\n"
    "  -t <duration>   capture duration in seconds [10]\n"
    "  -d              dump frames\n"
    "  -i              info mode\n"
    "                    - print all live camera frame publishser\n"
    "                    - do not actually subscrube\n"
    "  -p <id>       camera id\n"
    "  -m            dump frame meta data\n"
    "  -v           subscribe to both video and preview frames\n"
;

static inline void printUsageExit(int code)
{
    printf("%s", usageStr);
    exit(code);
}
/**
 *  FUNCTION: parseCommandline
 *
 *  parses commandline options and populates the config
 *  data structure
 *
 *  */
static TestConfig parseCommandline(int argc, char* argv[])
{
    TestConfig cfg;
 
    int c;

    while ((c = getopt(argc, argv, "vhdmit:p:V:S:")) != -1) 
    {
        switch (c) 
        {
            case 't':
                cfg.runTime = atoi(optarg);
                break;
         
            case 'v':
                cfg.testVideo = true;
                break;  
       
            case 'd':
                cfg.dumpFrames = true;
                if(access(QCAMERA_DUMP_LOCATION, 0)==0)
                    printf("%s already created!\n",QCAMERA_DUMP_LOCATION);
                else
                {
                    int status = mkdir(QCAMERA_DUMP_LOCATION, 0666);
                    if(status==0)
                        printf("create %s!\n",QCAMERA_DUMP_LOCATION);
                    else
                    {
                        printf("create storage path failed, Setting to default path\n");
                        cfg.dumpFrames = false;
                    }
                }
                break;
            case 'm':
                cfg.dumpMetaData = true;
                break;
            case 'i':
                cfg.infoMode = true;
                break;
            case 'V':
                cfg.logLevel = (AppLoglevel)atoi(optarg);
                break;
            case 'S':
                cfg.statsLogMask = (int)strtol(optarg, NULL, 0);
                break;
            case  'p':
                cfg.userProvidedCameraId =  atoi(optarg); 
                break;
            case 'h':
            case '?':
            default:
                printUsageExit(0);
        }
    }
    return cfg;
}



int main(int argc, char* argv[])
{
    bool ok = false;
    TestConfig config = parseCommandline(argc, argv);

    /* setup syslog level */
    if (config.logLevel == CAM_LOG_SILENT) {
        setlogmask(LOG_UPTO(LOG_EMERG));
    } else if (config.logLevel == CAM_LOG_DEBUG) {
        setlogmask(LOG_UPTO(LOG_DEBUG));
    } else if (config.logLevel == CAM_LOG_INFO) {
        setlogmask(LOG_UPTO(LOG_INFO));
    } else if (config.logLevel == CAM_LOG_ERROR) {
        setlogmask(LOG_UPTO(LOG_ERR));
    }
    openlog(NULL, LOG_NDELAY, LOG_DAEMON);

    
    if (config.infoMode) 
    {
        std::vector<uint32_t> camIds;
        ok = ICameraSubscriber::getPublisherCameraIds(camIds);
        if (ok) 
        {
            printf("%d Available publisher camera Ids:\n", camIds.size());
            for (size_t i = 0; i < camIds.size(); i++)
            {
                printf(" %d ", camIds[i]);
            }
            printf("\n");
        }
        else
        {
            printf("0 Available publisher camera Ids:\n");
        }
    }
    else
    {
        CameraSubscriberTest test(config);
        ok = test.run();
    }

    return ok ? EXIT_SUCCESS : EXIT_FAILURE;
}
