// SPDX-License-Identifier: GPL-3.0-or-later
// Explicit optional service, independent of the dial and playback paths.
#include "MicDSP.h"
#include <signal.h>
#include <AVFoundation/AVFoundation.h>
static AudioDeviceID micLookup(CFStringRef uid) {
    UInt32 device=0,n=sizeof(device);
    AudioObjectPropertyAddress a=addr(kAudioHardwarePropertyTranslateUIDToDevice,kAudioObjectPropertyScopeGlobal,0);
    return AudioObjectGetPropertyData(kAudioObjectSystemObject,&a,sizeof(uid),&uid,&n,&device) ? 0 : device;
}
static bool micRead(AudioDeviceID d,UInt32 sel,UInt32 scope,void *out,UInt32 size) {
    UInt32 n=size;AudioObjectPropertyAddress a=addr(sel,scope,0);
    return !AudioObjectGetPropertyData(d,&a,0,NULL,&n,out)&&n==size;
}
static bool micSelected(AudioDeviceID d) {
    UInt32 source=0;
    return d&&micRead(d,kAudioDevicePropertyDataSource,kAudioObjectPropertyScopeInput,&source,sizeof(source))&&source==1;
}
static bool micReady(AudioDeviceID d,UInt32 scope,UInt32 count) {
    AudioStreamID stream=0;AudioStreamBasicDescription fmt={0};
    return channels(d,scope)==count && micRead(d,kAudioDevicePropertyStreams,scope,&stream,sizeof(stream)) &&
        micRead(stream,kAudioStreamPropertyVirtualFormat,kAudioObjectPropertyScopeGlobal,&fmt,sizeof(fmt)) &&
        fmt.mFormatID==kAudioFormatLinearPCM && (fmt.mFormatFlags&kAudioFormatFlagIsFloat) &&
        fmt.mBitsPerChannel==32 && fmt.mChannelsPerFrame==count && fmt.mSampleRate==U1_MIC_RATE;
}
static bool micTransfer(IOUSBDeviceInterface **dev,UInt8 type,UInt8 request,UInt16 reg,UInt16 index,uint8_t *value) {
    IOUSBDevRequest req={.bmRequestType=type,.bRequest=request,.wValue=reg,.wIndex=index,.wLength=1,.pData=value};
    return !(*dev)->DeviceRequest(dev,&req)&&req.wLenDone==1;
}
// On the measured 1743, 0x28 bit 6 adds ~9 dB to both mic channels.
// Always preserve the low gain bits and the mute bit. Never touch EEPROM.
static int micBoost(io_service_t usb,AudioDeviceID input,int wanted) {
    if(number(usb,CFSTR("idProduct"))!=0x1743 || !micSelected(input))return -1;
    IOUSBDeviceInterface **dev=usbInterface(usb);
    if((*dev)->USBDeviceOpen(dev)){(*dev)->Release(dev);return -1;}
    int result=-1;uint8_t selector=0,prior=0,verify=0;
    if(!micTransfer(dev,0xa1,0x81,0,8<<8,&selector)||selector!=1||
       !micTransfer(dev,0xc3,0,0x28,0,&prior))goto done;
    if(wanted>=0 && !!(prior&0x40)!=wanted){
        uint8_t value=(prior&~0x40)|(wanted?0x40:0);
        if(!micTransfer(dev,0x43,8,0x28,0,&value))goto done;
        if(!micTransfer(dev,0xc3,0,0x28,0,&verify)||verify!=value){
            if(micTransfer(dev,0xc3,0,0x28,0,&verify)){
                uint8_t revert=(verify&~0x40)|(prior&0x40);
                if(revert!=verify)micTransfer(dev,0x43,8,0x28,0,&revert);
            }
            goto done;
        }
        prior=verify;
    }
    result=!!(prior&0x40);
done:
    (*dev)->USBDeviceClose(dev);(*dev)->Release(dev);return result;
}

typedef struct {
    AudioDeviceID aggregate;
    AudioDeviceIOProcID proc;
    MicDSP dsp;
    atomic_uint callbacks;
} MicBridge;
static OSStatus micRender(AudioDeviceID d,const AudioTimeStamp *now,const AudioBufferList *in,
    const AudioTimeStamp *it,AudioBufferList *out,const AudioTimeStamp *ot,void *ptr) {
    (void)d;(void)now;(void)it;(void)ot;
    MicBridge *b=ptr;
    for(UInt32 j=0;j<out->mNumberBuffers;j++)if(out->mBuffers[j].mData)
        memset(out->mBuffers[j].mData,0,out->mBuffers[j].mDataByteSize);
    UInt32 n=gainFrames(in),available=gainFrames(out);
    if(available<n)n=available;
    for(UInt32 f=0;f<n;f++){
        float *l=gainSample(in,f,0),*r=gainSample(in,f,1),*dest=gainSample(out,f,0);
        if(l&&r&&dest)*dest=micProcess(&b->dsp,*l,*r);
    }
    if(n)atomic_fetch_add_explicit(&b->callbacks,1,memory_order_relaxed);
    return noErr;
}
static void micStop(MicBridge *b) {
    if(b->proc){
        AudioDeviceStop(b->aggregate,b->proc);
        AudioDeviceDestroyIOProcID(b->aggregate,b->proc);b->proc=NULL;
    }
    if(b->aggregate){AudioHardwareDestroyAggregateDevice(b->aggregate);b->aggregate=0;}
}
static OSStatus micStart(MicBridge *b,AudioDeviceID input,AudioDeviceID feed,float db) {
    NSString *uid=stringProperty(input,kAudioDevicePropertyDeviceUID);
    if(!uid.length||!micSelected(input)||!micReady(input,kAudioObjectPropertyScopeInput,2)||
       channels(input,kAudioObjectPropertyScopeOutput)||channels(feed,kAudioObjectPropertyScopeInput)||
       !micReady(feed,kAudioObjectPropertyScopeOutput,1)||
       ![stringProperty(feed,kAudioDevicePropertyDeviceUID) isEqual:@U1_FEED_UID])return kAudioHardwareIllegalOperationError;
    NSDictionary *desc=@{
        @kAudioAggregateDeviceNameKey:@"U1 Mic Processing",
        @kAudioAggregateDeviceUIDKey:[@"local.xonar-u1.mic." stringByAppendingString:NSUUID.UUID.UUIDString],
        @kAudioAggregateDeviceIsPrivateKey:@YES,@kAudioAggregateDeviceIsStackedKey:@NO,
        @kAudioAggregateDeviceMainSubDeviceKey:@U1_FEED_UID,
        @kAudioAggregateDeviceSubDeviceListKey:@[
            @{@kAudioSubDeviceUIDKey:@U1_FEED_UID},
            @{@kAudioSubDeviceUIDKey:uid,@kAudioSubDeviceDriftCompensationKey:@YES,
              @kAudioSubDeviceDriftCompensationQualityKey:@(kAudioAggregateDriftCompensationMaxQuality)}]};
    OSStatus result=AudioHardwareCreateAggregateDevice((__bridge CFDictionaryRef)desc,&b->aggregate);
    if(result)return result;
    for(unsigned i=0;i<50;i++){
        if(micReady(b->aggregate,kAudioObjectPropertyScopeInput,2)&&micReady(b->aggregate,kAudioObjectPropertyScopeOutput,1))break;
        if(i==49){micStop(b);return kAudioHardwareBadDeviceError;}
        usleep(10000);
    }
    micInit(&b->dsp,db);atomic_store(&b->callbacks,0);
    result=AudioDeviceCreateIOProcID(b->aggregate,micRender,b,&b->proc);
    if(!result)result=AudioDeviceStart(b->aggregate,b->proc);
    if(result)micStop(b);
    return result;
}
static bool micAuthorized(bool request){
    AVAuthorizationStatus status=[AVCaptureDevice authorizationStatusForMediaType:AVMediaTypeAudio];
    if(status==AVAuthorizationStatusNotDetermined&&request){
        dispatch_semaphore_t wait=dispatch_semaphore_create(0);
        [AVCaptureDevice requestAccessForMediaType:AVMediaTypeAudio completionHandler:^(BOOL granted){
            (void)granted;dispatch_semaphore_signal(wait);
        }];
        for(int i=0;i<600;i++){
            if(!dispatch_semaphore_wait(wait,DISPATCH_TIME_NOW))break;
            CFRunLoopRunInMode(kCFRunLoopDefaultMode,.1,false);
        }
        status=[AVCaptureDevice authorizationStatusForMediaType:AVMediaTypeAudio];
    }
    if(status!=AVAuthorizationStatusAuthorized)fprintf(stderr,"Allow microphone access for Xonar U1 Controls (status %ld).\n",(long)status);
    return status==AVAuthorizationStatusAuthorized;
}
static volatile sig_atomic_t micExit;
static void micQuit(int sig){(void)sig;micExit=1;}
static bool micInUse(AudioDeviceID mic) {
    UInt32 running=0,muted=0;Float32 gain=0;
    return micRead(mic,kAudioDevicePropertyDeviceIsRunningSomewhere,kAudioObjectPropertyScopeGlobal,&running,sizeof(running))&&running&&
        micRead(mic,kAudioDevicePropertyMute,kAudioObjectPropertyScopeInput,&muted,sizeof(muted))&&!muted&&
        micRead(mic,kAudioDevicePropertyVolumeScalar,kAudioObjectPropertyScopeInput,&gain,sizeof(gain))&&gain>0;
}
static int micService(io_service_t usb,AudioDeviceID input,AudioDeviceID mic,AudioDeviceID feed) {
    if(!mic||!feed||!input||!micAuthorized(true))return 1;
    NSString *lockPath=[NSHomeDirectory() stringByAppendingPathComponent:@"Library/Caches/local.xonar-u1.mic.lock"];
    int lock=open(lockPath.fileSystemRepresentation,O_CREAT|O_RDWR|O_NOFOLLOW,0600);
    if(lock<0||flock(lock,LOCK_EX|LOCK_NB)){fprintf(stderr,"Mic bridge is already running or lock unavailable.\n");return 1;}
    signal(SIGINT,micQuit);signal(SIGTERM,micQuit);
    MicBridge b={0};atomic_init(&b.callbacks,0);
    unsigned last=0,ticks=0;
    NSString *uid=stringProperty(input,kAudioDevicePropertyDeviceUID);
    if(!uid.length){close(lock);return 1;}
    fprintf(stderr,"U1 Mic ready. Waiting for a reader.\n");
    while(!micExit){@autoreleasepool{
        if((++ticks%10)==1 && (micLookup((__bridge CFStringRef)uid)!=input||
            micLookup(CFSTR(U1_MIC_UID))!=mic||micLookup(CFSTR(U1_FEED_UID))!=feed))break;
        if(micInUse(mic)&&micSelected(input)){
            if(!b.proc){
                int boost=micBoost(usb,input,1);
                float db=boost==1?7.6f:16.6f;
                OSStatus result=micStart(&b,input,feed,db);
                fprintf(stderr,"U1 Mic start status=%d boost=%d gain=%.1f dB\n",(int)result,boost,db);
                if(result)break;
                last=0;
            }else if(ticks%20==0){
                unsigned cur=atomic_load(&b.callbacks);
                if(cur==last){fprintf(stderr,"U1 input stalled.\n");break;}
                last=cur;
            }
        }else if(b.proc){
            micStop(&b);fprintf(stderr,"U1 Mic idle.\n");
        }
        CFRunLoopRunInMode(kCFRunLoopDefaultMode,.10,false);
    }}
    micStop(&b);close(lock);return micExit?0:1;
}
static int micCommand(NSString *cmd,int argc,const char **argv) {
    AudioDeviceID mic=micLookup(CFSTR(U1_MIC_UID)),feed=micLookup(CFSTR(U1_FEED_UID));
    if([cmd isEqual:@"mic-status"]&&argc==2){
        if(!mic||!feed||!micReady(mic,kAudioObjectPropertyScopeInput,1)||
           !micReady(feed,kAudioObjectPropertyScopeOutput,1)){
            fprintf(stderr,"Xonar U1 Mic is not available. Check the HAL installation and 48 kHz format.\n");
            return 1;
        }
        UInt32 idn=0;
        micRead(kAudioObjectSystemObject,kAudioHardwarePropertyDefaultInputDevice,kAudioObjectPropertyScopeGlobal,&idn,sizeof(idn));
        printf("Xonar U1 Mic: %u, 48000 Hz mono, default=%s, reader=%s\n",mic,idn==mic?"yes":"no",micInUse(mic)?"active":"idle");
        return 0;
    }
    if([cmd isEqual:@"mic-authorize"]&&argc==2)return micAuthorized(true)?0:1;
    if([cmd isEqual:@"use-mic"]&&argc==2){
        if(!mic||!feed||!micReady(mic,kAudioObjectPropertyScopeInput,1))return 1;
        io_service_t u=findUSB();
        AudioDeviceID source=findAudio(u,kAudioObjectPropertyScopeInput,NO);IOObjectRelease(u);
        if(!micSelected(source)||!micReady(source,kAudioObjectPropertyScopeInput,2)){
            fprintf(stderr,"Select U1 Microphone at 48 kHz first.\n");return 1;
        }
        AudioObjectPropertyAddress a=addr(kAudioHardwarePropertyDefaultInputDevice,kAudioObjectPropertyScopeGlobal,0);
        check(AudioObjectSetPropertyData(kAudioObjectSystemObject,&a,0,NULL,sizeof(mic),&mic),"select Xonar U1 Mic");
        AudioDeviceID idn=0;UInt32 n=sizeof(idn);
        check(AudioObjectGetPropertyData(kAudioObjectSystemObject,&a,0,NULL,&n,&idn),"verify Xonar U1 Mic");
        if(idn!=mic)return 1;
        printf("Default input: Xonar U1 Mic (%u).\n",mic);return 0;
    }
    io_service_t usb=findUSB();
    AudioDeviceID input=findAudio(usb,kAudioObjectPropertyScopeInput,NO);
    int rc=2;
    if([cmd isEqual:@"mic-service"]&&argc==2)rc=micService(usb,input,mic,feed);
    else if([cmd isEqual:@"mic-boost"]&&(argc==2||(argc==3&&(!strcmp(argv[2],"on")||!strcmp(argv[2],"off"))))){
        int v=micBoost(usb,input,argc==2?-1:!strcmp(argv[2],"on"));
        if(v<0)fprintf(stderr,"Mic boost requires a 0b05:1743 with Microphone selected and USB access.\n");
        else printf("U1 mic hardware boost: %s\n",v?"on":"off");
        rc=v<0?1:0;
    }
    IOObjectRelease(usb);return rc;
}
