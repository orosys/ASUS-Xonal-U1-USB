// SPDX-License-Identifier: GPL-3.0-or-later
// Fixed-format AudioServerPlugIn. No files, IPC sockets, hardware access or
// microphone capture here. User-space processing writes to the hidden endpoint.
#include <CoreAudio/AudioServerPlugIn.h>
#include <mach/mach_time.h>
#include <math.h>
#include <pthread.h>
#include <stdatomic.h>
#include <string.h>
#include "MicDevice.h"

enum { Plugin=kAudioObjectPlugInObject, Mic=2, Feed, MicStream, FeedStream, Volume, Mute };
enum { Period=512, RingSize=32768, Delay=1024 };
static AudioServerPlugInDriverInterface methods;
static AudioServerPlugInDriverInterface *api=&methods;
static AudioServerPlugInHostRef host;
static atomic_uint refs=1, readers, writers;
static atomic_bool micActive=true, feedActive=true, muted;
static _Atomic(float) level=1;
static pthread_mutex_t lock=PTHREAD_MUTEX_INITIALIZER;
static double ticksPerFrame;
static atomic_uint_fast64_t startTicks, epoch;
// A single atomic publishes both time and sample. Missed frames are silence,
// including on startup, discontinuities or when the writer is closed.
static _Atomic(uint64_t) ring[RingSize];
_Static_assert(ATOMIC_LLONG_LOCK_FREE==2,"requires lock-free 64-bit samples");

typedef AudioServerPlugInDriverRef Driver;
typedef const AudioObjectPropertyAddress *Address;
typedef const AudioServerPlugInIOCycleInfo *Cycle;
static ULONG acquire(void *self) { return self==&api ? atomic_fetch_add(&refs,1)+1 : 0; }
static ULONG release(void *self) {
    if(self!=&api)return 0;
    unsigned n=atomic_load(&refs);
    while(n && !atomic_compare_exchange_weak(&refs,&n,n-1)){}
    return n ? n-1 : 0;
}
static HRESULT query(void *self,REFIID iid,LPVOID *out) {
    if(!out || self!=&api)return E_NOINTERFACE;
    *out=NULL;
    CFUUIDRef id=CFUUIDCreateFromUUIDBytes(NULL,iid);
    if(!id)return E_NOINTERFACE;
    bool ok=CFEqual(id,IUnknownUUID) || CFEqual(id,kAudioServerPlugInDriverInterfaceUUID);
    CFRelease(id);
    if(!ok)return E_NOINTERFACE;
    acquire(self);*out=self;return S_OK;
}
void *XonarMicCreate(CFAllocatorRef allocator,CFUUIDRef type) {
    if(!type || !CFEqual(type,kAudioServerPlugInTypeUUID))return NULL;
    acquire(&api);return &api;
}
static OSStatus init(Driver self,AudioServerPlugInHostRef h) {
    mach_timebase_info_data_t tb;
    if(mach_timebase_info(&tb)!=KERN_SUCCESS || !tb.numer)return kAudioHardwareUnspecifiedError;
    ticksPerFrame=1e9*tb.denom/tb.numer/U1_MIC_RATE;
    host=h;startTicks=mach_absolute_time();return 0;
}
static OSStatus create(Driver d,CFDictionaryRef dict,const AudioServerPlugInClientInfo *c,UInt32 *o){return kAudioHardwareUnsupportedOperationError;}
static OSStatus destroy(Driver d,UInt32 o){return kAudioHardwareUnsupportedOperationError;}
static OSStatus client(Driver d,UInt32 o,const AudioServerPlugInClientInfo *info){return (o==Mic||o==Feed)?0:kAudioHardwareBadObjectError;}
static OSStatus config(Driver d,UInt32 o,UInt64 action,void *data){return kAudioHardwareUnsupportedOperationError;}

static const AudioStreamBasicDescription format={
    .mSampleRate=U1_MIC_RATE,.mFormatID=kAudioFormatLinearPCM,.mFormatFlags=kAudioFormatFlagsNativeFloatPacked,
    .mBytesPerPacket=4,.mFramesPerPacket=1,.mBytesPerFrame=4,.mChannelsPerFrame=1,.mBitsPerChannel=32
};
static const UInt32 classes[]={0,kAudioPlugInClassID,kAudioDeviceClassID,kAudioDeviceClassID,
    kAudioStreamClassID,kAudioStreamClassID,kAudioVolumeControlClassID,kAudioMuteControlClassID};
static const UInt32 owners[]={0,kAudioObjectUnknown,Plugin,Plugin,Mic,Feed,Mic,Mic};
static const UInt32 devices[]={Mic,Feed}, micObjects[]={MicStream,Volume,Mute}, feedObjects[]={FeedStream};
static float clamp01(float v){return fminf(1,fmaxf(0,v));}
static float gainDB(float scalar){return 60*(clamp01(scalar)-1);}
static float asScalar(float db){return clamp01(1+db/60);}

// Size queries, discovery and reads all use one description of each property.
static OSStatus property(UInt32 obj,Address a,UInt32 qsize,const void *q,UInt32 capacity,UInt32 *size,void *out) {
    if(!a||!size||obj<Plugin||obj>Mute)return kAudioHardwareBadObjectError;
    UInt32 sel=a->mSelector,scope=a->mScope;
    bool input=obj==Mic || obj==MicStream;
    bool match=scope==kAudioObjectPropertyScopeGlobal ||
        scope==(input?kAudioObjectPropertyScopeInput:kAudioObjectPropertyScopeOutput);
    UInt32 word=0; Float32 f=0; Float64 rate=U1_MIC_RATE;
    AudioValueRange range={rate,rate};
    CFStringRef str=NULL;
    const void *data=&word;UInt32 length=sizeof(word);
    AudioStreamRangedDescription supported={format,range};
    switch(sel){
    case kAudioObjectPropertyBaseClass:
        word=obj==Volume?kAudioLevelControlClassID:obj==Mute?kAudioBooleanControlClassID:kAudioObjectClassID;break;
    case kAudioObjectPropertyClass:word=classes[obj];break;
    case kAudioObjectPropertyOwner:word=owners[obj];break;
    case kAudioObjectPropertyName:
        str=obj==Feed?CFSTR("U1 Mic Feed"):obj==Volume?CFSTR("Input Level"):
            obj==Mute?CFSTR("Input Mute"):CFSTR("Xonar U1 Mic");break;
    case kAudioObjectPropertyManufacturer:str=CFSTR("U1 Controls");break;
    case kAudioObjectPropertyOwnedObjects:
        if(obj==Plugin){data=devices;length=sizeof(devices);}
        else if(obj==Mic&&match){data=micObjects;length=sizeof(micObjects);}
        else if(obj==Feed&&match){data=feedObjects;length=sizeof(feedObjects);}
        else length=0;
        break;
    default:
        if(obj==Plugin){
            switch(sel){
            case kAudioPlugInPropertyBundleID:str=CFSTR("local.xonar-u1.mic.driver");break;
            case kAudioPlugInPropertyResourceBundle:str=CFSTR("");break;
            case kAudioPlugInPropertyDeviceList:data=devices;length=sizeof(devices);break;
            case kAudioPlugInPropertyTranslateUIDToDevice:
                if(out){
                    if(!q || qsize!=sizeof(CFStringRef))return kAudioHardwareBadPropertySizeError;
                    CFStringRef uid=*(const CFStringRef *)q;
                    if(uid)word=CFEqual(uid,CFSTR(U1_MIC_UID))?Mic:CFEqual(uid,CFSTR(U1_FEED_UID))?Feed:0;
                }
                break;
            default:return kAudioHardwareUnknownPropertyError;
            }
        }else if(obj==Mic||obj==Feed){
            switch(sel){
            case kAudioDevicePropertyDeviceUID:str=input?CFSTR(U1_MIC_UID):CFSTR(U1_FEED_UID);break;
            case kAudioDevicePropertyModelUID:str=CFSTR("local.xonar-u1.mic");break;
            case kAudioDevicePropertyTransportType:word=kAudioDeviceTransportTypeVirtual;break;
            case kAudioDevicePropertyRelatedDevices:word=obj;break;
            case kAudioDevicePropertyDeviceIsAlive:word=1;break;
            case kAudioDevicePropertyDeviceIsRunning:word=input?readers!=0:writers!=0;break;
            case kAudioDevicePropertyDeviceCanBeDefaultDevice:word=input&&scope==kAudioObjectPropertyScopeInput;break;
            case kAudioDevicePropertyDeviceCanBeDefaultSystemDevice:
            case kAudioDevicePropertyClockDomain:
            case kAudioDevicePropertySafetyOffset:break;
            case kAudioDevicePropertyLatency:word=input?Delay:0;break;
            case kAudioDevicePropertyZeroTimeStampPeriod:word=Period;break;
            case kAudioDevicePropertyIsHidden:word=!input;break;
            case kAudioDevicePropertyStreams:word=input?MicStream:FeedStream;if(!match)length=0;break;
            case kAudioObjectPropertyControlList:data=micObjects+1;length=(input&&match)?2*sizeof(UInt32):0;break;
            case kAudioDevicePropertyNominalSampleRate:data=&rate;length=sizeof(rate);break;
            case kAudioDevicePropertyAvailableNominalSampleRates:data=&range;length=sizeof(range);break;
            default:return kAudioHardwareUnknownPropertyError;
            }
        }else if(obj==MicStream||obj==FeedStream){
            switch(sel){
            case kAudioStreamPropertyIsActive:word=input?micActive:feedActive;break;
            case kAudioStreamPropertyDirection:word=input;break;
            case kAudioStreamPropertyTerminalType:word=input?kAudioStreamTerminalTypeMicrophone:kAudioStreamTerminalTypeLine;break;
            case kAudioStreamPropertyStartingChannel:word=1;break;
            case kAudioStreamPropertyLatency:break;
            case kAudioStreamPropertyPhysicalFormat:
            case kAudioStreamPropertyVirtualFormat:data=&format;length=sizeof(format);break;
            case kAudioStreamPropertyAvailablePhysicalFormats:
            case kAudioStreamPropertyAvailableVirtualFormats:data=&supported;length=sizeof(supported);break;
            default:return kAudioHardwareUnknownPropertyError;
            }
        }else if(sel==kAudioControlPropertyScope)word=kAudioObjectPropertyScopeInput;
        else if(sel==kAudioControlPropertyElement)word=kAudioObjectPropertyElementMain;
        else if(obj==Mute&&sel==kAudioBooleanControlPropertyValue)word=muted;
        else if(obj==Volume){
            data=&f;length=sizeof(f);
            switch(sel){
            case kAudioLevelControlPropertyScalarValue:f=level;break;
            case kAudioLevelControlPropertyDecibelValue:f=gainDB(level);break;
            case kAudioLevelControlPropertyDecibelRange:range=(AudioValueRange){-60,0};data=&range;length=sizeof(range);break;
            case kAudioLevelControlPropertyConvertScalarToDecibels:
            case kAudioLevelControlPropertyConvertDecibelsToScalar:
                if(out&&capacity>=sizeof(f)){
                    memcpy(&f,out,sizeof(f));
                    f=sel==kAudioLevelControlPropertyConvertScalarToDecibels?gainDB(f):asScalar(f);
                }
                break;
            default:return kAudioHardwareUnknownPropertyError;
            }
        }else return kAudioHardwareUnknownPropertyError;
    }
    if(str){data=&str;length=sizeof(str);}
    *size=length;
    if(out && length){
        if(capacity<length)return kAudioHardwareBadPropertySizeError;
        if(str)CFRetain(str);
        memcpy(out,data,length);
    }
    return 0;
}
static Boolean has(Driver d,UInt32 o,pid_t pid,Address a) {
    UInt32 n;return property(o,a,0,NULL,0,&n,NULL)==0;
}
static OSStatus getSize(Driver d,UInt32 o,pid_t pid,Address a,UInt32 nq,const void *q,UInt32 *size) {
    return property(o,a,nq,q,0,size,NULL);
}
static OSStatus get(Driver d,UInt32 o,pid_t pid,Address a,UInt32 nq,const void *q,UInt32 cap,UInt32 *size,void *data) {
    if(cap&&!data)return kAudioHardwareBadPropertySizeError;
    return property(o,a,nq,q,cap,size,data);
}
static OSStatus writable(Driver d,UInt32 o,pid_t pid,Address a,Boolean *b) {
    if(!b||!has(d,o,pid,a))return kAudioHardwareUnknownPropertyError;
    UInt32 s=a->mSelector;
    *b=((o==MicStream||o==FeedStream)&&s==kAudioStreamPropertyIsActive)
        ||(o==Mute&&s==kAudioBooleanControlPropertyValue)
        ||(o==Volume&&(s==kAudioLevelControlPropertyScalarValue||s==kAudioLevelControlPropertyDecibelValue));
    return 0;
}
static OSStatus set(Driver d,UInt32 o,pid_t pid,Address a,UInt32 nq,const void *q,UInt32 n,const void *data) {
    Boolean can=false;
    if(writable(d,o,pid,a,&can)||!can)return kAudioHardwareUnsupportedOperationError;
    if(!data||n!=4)return kAudioHardwareBadPropertySizeError;
    AudioObjectPropertyAddress changes[2]={*a,{0,kAudioObjectPropertyScopeGlobal,0}};
    if(o==Volume){
        float v;memcpy(&v,data,4);
        if(!isfinite(v))return kAudioHardwareIllegalOperationError;
        bool scalar=a->mSelector==kAudioLevelControlPropertyScalarValue;
        v=scalar?clamp01(v):asScalar(v);
        if(atomic_exchange(&level,v)==v)return 0;
        changes[1].mSelector=scalar?kAudioLevelControlPropertyDecibelValue:kAudioLevelControlPropertyScalarValue;
    }else{
        atomic_bool *target=o==Mute?&muted:o==MicStream?&micActive:&feedActive;
        UInt32 value;memcpy(&value,data,4);
        if(atomic_exchange(target,value!=0)==(value!=0))return 0;
    }
    return host?host->PropertiesChanged(host,o,o==Volume?2:1,changes):0;
}
static OSStatus start(Driver d,UInt32 o,UInt32 clientID) {
    if(o!=Mic&&o!=Feed)return kAudioHardwareBadObjectError;
    pthread_mutex_lock(&lock);
    if(!readers&&!writers){
        for(unsigned i=0;i<RingSize;i++)atomic_store_explicit(&ring[i],0,memory_order_relaxed);
        startTicks=mach_absolute_time();epoch++;
    }
    if(o==Mic)readers++;else writers++;
    pthread_mutex_unlock(&lock);
    return 0;
}
static OSStatus stop(Driver d,UInt32 o,UInt32 clientID) {
    if(o!=Mic&&o!=Feed)return kAudioHardwareBadObjectError;
    pthread_mutex_lock(&lock);
    atomic_uint *n=o==Mic?&readers:&writers;
    if(*n)(*n)--;
    pthread_mutex_unlock(&lock);
    return 0;
}
static OSStatus timestamp(Driver d,UInt32 o,UInt32 clientID,Float64 *sample,UInt64 *ticks,UInt64 *seed) {
    uint64_t base=startTicks,now=mach_absolute_time();
    double frames=floor((now-base)/(Period*ticksPerFrame))*Period;
    *sample=frames;*ticks=base+(UInt64)(frames*ticksPerFrame);*seed=epoch;return 0;
}
static OSStatus will(Driver d,UInt32 o,UInt32 clientID,UInt32 op,Boolean *yes,Boolean *inPlace) {
    *yes=(o==Mic&&op==kAudioServerPlugInIOOperationReadInput)||(o==Feed&&op==kAudioServerPlugInIOOperationWriteMix);
    *inPlace=true;return 0;
}
static OSStatus boundary(Driver d,UInt32 o,UInt32 clientID,UInt32 op,UInt32 count,Cycle t){return 0;}
static OSStatus process(Driver d,UInt32 o,UInt32 stream,UInt32 clientID,UInt32 op,UInt32 count,Cycle t,void *buffer,void *aux) {
    if(!buffer||!t||count>RingSize)return kAudioHardwareIllegalOperationError;
    float *samples=buffer;
    bool read=o==Mic&&stream==MicStream&&op==kAudioServerPlugInIOOperationReadInput;
    if(!read&&!(o==Feed&&stream==FeedStream&&op==kAudioServerPlugInIOOperationWriteMix))return kAudioHardwareUnsupportedOperationError;
    double frame=read?t->mInputTime.mSampleTime-Delay:t->mOutputTime.mSampleTime;
    float scalar=atomic_load_explicit(&level,memory_order_relaxed);
    if(!isfinite(frame)||frame<0||frame>0x1p53||!feedActive||!micActive||!readers||!writers||muted||scalar<=0){
        if(read)memset(samples,0,count*sizeof(float));
        return 0;
    }
    float gain=read?powf(10,gainDB(scalar)/20):1;
    for(UInt32 i=0;i<count;i++){
        uint32_t tick=(uint32_t)(uint64_t)(frame+.5)+i;
        _Atomic(uint64_t) *cell=&ring[tick%RingSize];
        if(read){
            uint64_t entry=atomic_load_explicit(cell,memory_order_relaxed);
            uint32_t bits=entry;float x;memcpy(&x,&bits,4);
            samples[i]=(entry>>32)==tick?x*gain:0;
        }else{
            float x=isfinite(samples[i])?fmaxf(-1,fminf(1,samples[i])):0;
            uint32_t bits;memcpy(&bits,&x,4);
            atomic_store_explicit(cell,((uint64_t)tick<<32)|bits,memory_order_relaxed);
        }
    }
    return 0;
}
static AudioServerPlugInDriverInterface methods={
    .QueryInterface=query,.AddRef=acquire,.Release=release,.Initialize=init,
    .CreateDevice=create,.DestroyDevice=destroy,.AddDeviceClient=client,.RemoveDeviceClient=client,
    .PerformDeviceConfigurationChange=config,.AbortDeviceConfigurationChange=config,
    .HasProperty=has,.IsPropertySettable=writable,.GetPropertyDataSize=getSize,.GetPropertyData=get,
    .SetPropertyData=set,.StartIO=start,.StopIO=stop,.GetZeroTimeStamp=timestamp,.WillDoIOOperation=will,
    .BeginIOOperation=boundary,.DoIOOperation=process,.EndIOOperation=boundary
};
