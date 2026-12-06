// SPDX-License-Identifier: GPL-3.0-or-later
// Device-scoped Core Audio tap: U1 only, no recording or network/file output.
// Single-clock tap + output layout informed by CoreAudioTapKit (MIT); see notices.
#import <CoreAudio/CATapDescription.h>
#import <CoreAudio/AudioHardwareTapping.h>

typedef struct {
    AudioObjectID tap;
    AudioDeviceID aggregate, device;
    AudioDeviceIOProcID proc;
    _Atomic(float) gain;
    _Atomic(unsigned long) callbacks;
    _Atomic(float) inputPeak, outputPeak;
} XonarHeadphoneGain;
static XonarHeadphoneGain headphoneGain;
static BOOL headphoneGainFailed;
static _Atomic(AudioDeviceID) headphoneActiveDevice;
static _Atomic(float) headphoneAppliedDB;
static dispatch_queue_t headphoneQueue(void) {
    static dispatch_queue_t queue;static dispatch_once_t once;
    dispatch_once(&once,^{queue=dispatch_queue_create("local.xonar-u1.headphone",DISPATCH_QUEUE_SERIAL);});
    return queue;
}
static NSUserDefaults *headphonePreferences(void) {
    static NSUserDefaults *preferences;
    static dispatch_once_t once;
    dispatch_once(&once,^{preferences=[[NSUserDefaults alloc] initWithSuiteName:@"local.xonar-u1.settings"];});
    return preferences;
}
static float headphoneDecibels(void) {
    id value=[headphonePreferences() objectForKey:@"HeadphoneGainDB"];
    return value ? fmaxf(-60,fminf(0,[value floatValue])) : 0;
}
static UInt32 gainFrames(const AudioBufferList *list) {
    UInt32 frames=UINT32_MAX;
    for(UInt32 i=0;i<list->mNumberBuffers;++i) {
        const AudioBuffer *b=&list->mBuffers[i];
        if(!b->mData || !b->mNumberChannels)return 0;
        UInt32 count=b->mDataByteSize/(sizeof(float)*b->mNumberChannels);
        if(count<frames)frames=count;
    }
    return frames==UINT32_MAX ? 0 : frames;
}
static float *gainSample(const AudioBufferList *list,UInt32 frame,UInt32 channel) {
    for(UInt32 i=0;i<list->mNumberBuffers;++i) {
        const AudioBuffer *b=&list->mBuffers[i];
        if(channel<b->mNumberChannels)return (float *)b->mData+frame*b->mNumberChannels+channel;
        channel-=b->mNumberChannels;
    }
    return NULL;
}
static OSStatus headphoneRender(AudioDeviceID device,const AudioTimeStamp *now,
        const AudioBufferList *input,const AudioTimeStamp *inputTime,
        AudioBufferList *output,const AudioTimeStamp *outputTime,void *context) {
    (void)device;(void)now;(void)inputTime;(void)outputTime;
    XonarHeadphoneGain *state=context;
    for(UInt32 i=0;i<output->mNumberBuffers;++i)
        if(output->mBuffers[i].mData)memset(output->mBuffers[i].mData,0,output->mBuffers[i].mDataByteSize);
    UInt32 frames=gainFrames(input),outFrames=gainFrames(output);
    if(outFrames<frames)frames=outFrames;
    float gain=atomic_load_explicit(&state->gain,memory_order_relaxed),peakIn=0,peakOut=0;
    for(UInt32 f=0;f<frames;++f)for(UInt32 c=0;c<2;++c) {
        const float *source=gainSample(input,f,c);float *destination=gainSample(output,f,c);
        if(!source || !destination)continue;
        float sample=isfinite(*source) ? *source : 0;
        *destination=sample*gain;
        peakIn=fmaxf(peakIn,fabsf(sample));peakOut=fmaxf(peakOut,fabsf(*destination));
    }
    // Diagnostic counters only; audio data never leaves this callback.
    if(peakIn>atomic_load_explicit(&state->inputPeak,memory_order_relaxed))atomic_store_explicit(&state->inputPeak,peakIn,memory_order_relaxed);
    if(peakOut>atomic_load_explicit(&state->outputPeak,memory_order_relaxed))atomic_store_explicit(&state->outputPeak,peakOut,memory_order_relaxed);
    atomic_fetch_add_explicit(&state->callbacks,1,memory_order_relaxed);
    return noErr;
}
static void stopHeadphoneGain(void) {
    atomic_store(&headphoneActiveDevice,0);
    if(@available(macOS 14.2,*)) {
        if(headphoneGain.proc) {
            AudioDeviceStop(headphoneGain.aggregate,headphoneGain.proc);
            AudioDeviceDestroyIOProcID(headphoneGain.aggregate,headphoneGain.proc);
        }
        if(headphoneGain.aggregate)AudioHardwareDestroyAggregateDevice(headphoneGain.aggregate);
        if(headphoneGain.tap)AudioHardwareDestroyProcessTap(headphoneGain.tap);
    }
    headphoneGain.proc=NULL;headphoneGain.aggregate=0;headphoneGain.tap=0;headphoneGain.device=0;
}
static OSStatus startHeadphoneGain(AudioDeviceID device) {
    if(@available(macOS 14.2,*)) {
        if(headphoneGain.device==device && headphoneGain.proc)return noErr;
        stopHeadphoneGain();
        NSString *uid=stringProperty(device,kAudioDevicePropertyDeviceUID);
        // U1 output and input are distinct HAL devices. Reject duplex devices;
        // otherwise physical microphone buffers would precede the tap input.
        AudioObjectPropertyAddress a=addr(kAudioDevicePropertyStreamConfiguration,kAudioObjectPropertyScopeInput,0);
        UInt32 n=0;
        if(!AudioObjectGetPropertyDataSize(device,&a,0,NULL,&n) && n) {
            AudioBufferList *list=calloc(1,n);UInt32 inputChannels=0;
            if(!list)return memFullErr;
            if(!AudioObjectGetPropertyData(device,&a,0,NULL,&n,list))for(UInt32 i=0;i<list->mNumberBuffers;++i)inputChannels+=list->mBuffers[i].mNumberChannels;
            free(list);if(inputChannels)return kAudioHardwareUnsupportedOperationError;
        }
        pid_t pid=getpid();AudioObjectID ownProcess=0;n=sizeof(ownProcess);
        a=addr(kAudioHardwarePropertyTranslatePIDToProcessObject,kAudioObjectPropertyScopeGlobal,0);
        OSStatus status=AudioObjectGetPropertyData(kAudioObjectSystemObject,&a,sizeof(pid),&pid,&n,&ownProcess);
        if(status || !ownProcess)return status ? status : kAudioHardwareBadObjectError;
        CATapDescription *description=[[CATapDescription alloc] initExcludingProcesses:@[@(ownProcess)] andDeviceUID:uid withStream:0];
        description.name=@"Xonar U1 Headphone Attenuation";description.privateTap=YES;
        description.muteBehavior=CATapMutedWhenTapped;
        status=AudioHardwareCreateProcessTap(description,&headphoneGain.tap);
        if(status)goto fail;
        AudioStreamBasicDescription format;n=sizeof(format);
        a=addr(kAudioTapPropertyFormat,kAudioObjectPropertyScopeGlobal,0);
        status=AudioObjectGetPropertyData(headphoneGain.tap,&a,0,NULL,&n,&format);
        if(status)goto fail;
        if(format.mFormatID!=kAudioFormatLinearPCM || !(format.mFormatFlags & kAudioFormatFlagIsFloat) || format.mBitsPerChannel!=32 || format.mChannelsPerFrame!=2) {
            status=kAudioHardwareUnsupportedOperationError;goto fail;
        }
        {
            NSDictionary *config=@{
                @kAudioAggregateDeviceNameKey:@"Xonar U1 Headphone Processing",
                @kAudioAggregateDeviceUIDKey:[@"local.xonar-u1.headphone." stringByAppendingString:NSUUID.UUID.UUIDString],
                @kAudioAggregateDeviceIsPrivateKey:@YES,
                @kAudioAggregateDeviceIsStackedKey:@NO,
                @kAudioAggregateDeviceTapAutoStartKey:@YES,
                @kAudioAggregateDeviceMainSubDeviceKey:uid,
                @kAudioAggregateDeviceSubDeviceListKey:@[@{@kAudioSubDeviceUIDKey:uid}],
                @kAudioAggregateDeviceTapListKey:@[@{
                    @kAudioSubTapUIDKey:description.UUID.UUIDString,
                    @kAudioSubTapDriftCompensationKey:@YES,
                    @kAudioSubTapDriftCompensationQualityKey:@(kAudioAggregateDriftCompensationMaxQuality)}]
            };
            status=AudioHardwareCreateAggregateDevice((__bridge CFDictionaryRef)config,&headphoneGain.aggregate);
        }
        if(status)goto fail;
        // HAL device construction is asynchronous. Wait for it to become alive.
        for(unsigned i=0;i<30;++i) {
            UInt32 alive=0;n=sizeof(alive);a=addr(kAudioDevicePropertyDeviceIsAlive,kAudioObjectPropertyScopeGlobal,0);
            status=AudioObjectGetPropertyData(headphoneGain.aggregate,&a,0,NULL,&n,&alive);
            if(!status && alive)break;
            if(i==29){status=kAudioHardwareNotRunningError;goto fail;}
            usleep(10000);
        }
        // IOProc buffers follow virtual stream formats, not the USB's 16-bit
        // physical format. Refuse anything our float stereo renderer cannot use.
        {
            AudioStreamID stream=0;n=sizeof(stream);
            a=addr(kAudioDevicePropertyStreams,kAudioObjectPropertyScopeOutput,0);
            status=AudioObjectGetPropertyData(headphoneGain.aggregate,&a,0,NULL,&n,&stream);
            if(status || n!=sizeof(stream)){if(!status)status=kAudioHardwareUnsupportedOperationError;goto fail;}
            n=sizeof(format);a=addr(kAudioStreamPropertyVirtualFormat,kAudioObjectPropertyScopeGlobal,0);
            status=AudioObjectGetPropertyData(stream,&a,0,NULL,&n,&format);
            if(status)goto fail;
            if(format.mFormatID!=kAudioFormatLinearPCM || !(format.mFormatFlags & kAudioFormatFlagIsFloat) || format.mBitsPerChannel!=32 || format.mChannelsPerFrame!=2){status=kAudioHardwareUnsupportedOperationError;goto fail;}
        }
        atomic_store(&headphoneGain.gain,powf(10,headphoneDecibels()/20));
        atomic_store(&headphoneGain.callbacks,0);atomic_store(&headphoneGain.inputPeak,0);atomic_store(&headphoneGain.outputPeak,0);
        status=AudioDeviceCreateIOProcID(headphoneGain.aggregate,headphoneRender,&headphoneGain,&headphoneGain.proc);
        if(status)goto fail;
        status=AudioDeviceStart(headphoneGain.aggregate,headphoneGain.proc);
        if(status)goto fail;
        headphoneGain.device=device;
        atomic_store(&headphoneAppliedDB,headphoneDecibels());
        atomic_store(&headphoneActiveDevice,device);
        fprintf(stderr,"U1 headphone attenuation active (pid %d): %.0f dB\n",getpid(),headphoneDecibels());
        return noErr;
    fail:
        stopHeadphoneGain();return status;
    }
    return kAudioHardwareUnsupportedOperationError;
}

static void syncHeadphoneGain(AudioDeviceID device) {
    static CFAbsoluteTime lastPoll;
    static _Atomic(bool) busy;
    static BOOL reportedActive;
    if(!device || CFAbsoluteTimeGetCurrent()-lastPoll<0.25)return;
    lastPoll=CFAbsoluteTimeGetCurrent();
    if(atomic_load(&headphoneActiveDevice) && !reportedActive && atomic_load(&headphoneGain.callbacks)>0) {
        reportedActive=YES;
        fprintf(stderr,"U1 processing verified: callbacks=%lu gain=%.6f inputPeak=%.6f outputPeak=%.6f\n",atomic_load(&headphoneGain.callbacks),atomic_load(&headphoneGain.gain),atomic_load(&headphoneGain.inputPeak),atomic_load(&headphoneGain.outputPeak));
    }
    if(!atomic_load(&headphoneActiveDevice))reportedActive=NO;
    if(atomic_exchange(&busy,true))return;
    // Core Audio permission requests must never block dial/mute or the HUD.
    dispatch_async(headphoneQueue(),^{
        float db=headphoneDecibels();
        if(db==0){headphoneGainFailed=NO;if(headphoneGain.proc)stopHeadphoneGain();}
        else if(headphoneGain.proc){atomic_store(&headphoneGain.gain,powf(10,db/20));atomic_store(&headphoneAppliedDB,db);}
        else if(!headphoneGainFailed) {
            OSStatus result=startHeadphoneGain(device);
            if(result){headphoneGainFailed=YES;fprintf(stderr,"U1 headphone attenuation unavailable: %d. Audio permission may be required.\n",result);}
        }
        atomic_store(&busy,false);
    });
}
