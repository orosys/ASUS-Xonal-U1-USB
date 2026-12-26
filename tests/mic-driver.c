// SPDX-License-Identifier: GPL-3.0-or-later
#include "../Sources/MicDriver.c"
#include <assert.h>
#include <stdio.h>
int main(void){
    assert(XonarMicCreate(NULL,kAudioServerPlugInTypeUUID)==&api);
    assert(init(&api,NULL)==0);
    UInt32 n,v;AudioObjectPropertyAddress a={kAudioDevicePropertyStreams,kAudioObjectPropertyScopeOutput,0};
    assert(!getSize(&api,Mic,0,&a,0,NULL,&n)&&!n);
    assert(!getSize(&api,Feed,0,&a,0,NULL,&n)&&n==4);
    a.mSelector=kAudioDevicePropertyIsHidden;a.mScope=kAudioObjectPropertyScopeGlobal;
    assert(!get(&api,Feed,0,&a,0,NULL,4,&n,&v)&&v==1);
    assert(!get(&api,Mic,0,&a,0,NULL,4,&n,&v)&&v==0);
    assert(!start(&api,Mic,1));
    assert(!start(&api,Feed,2));
    AudioServerPlugInIOCycleInfo cycle={.mOutputTime.mSampleTime=RingSize-2,.mInputTime.mSampleTime=RingSize-2+Delay};
    float source[]={.5f,-.75f,2,NAN};
    float signal[4];
#define readMic() assert(!process(&api,Mic,MicStream,1,kAudioServerPlugInIOOperationReadInput,4,&cycle,signal,NULL))
    readMic();assert(!signal[0]);
    assert(!process(&api,Feed,FeedStream,2,kAudioServerPlugInIOOperationWriteMix,4,&cycle,source,NULL));
    readMic();assert(signal[0]==.5f && signal[1]==-.75f && signal[2]==1 && signal[3]==0);
    float db=-6;a.mSelector=kAudioLevelControlPropertyDecibelValue;
    assert(!set(&api,Volume,1,&a,0,NULL,4,&db));
    readMic();assert(fabsf(signal[0]-.25059f)<1.e-4);
    a.mSelector=kAudioBooleanControlPropertyValue;v=1;
    assert(!set(&api,Mute,1,&a,0,NULL,4,&v));readMic();assert(!signal[0]);
    v=0;assert(!set(&api,Mute,1,&a,0,NULL,4,&v));
    cycle.mInputTime.mSampleTime+=RingSize;
    readMic();assert(!signal[0]);
    assert(!stop(&api,Feed,2));
    cycle.mInputTime.mSampleTime-=RingSize;
    readMic();assert(!signal[0]);
    assert(!stop(&api,Mic,1));
    puts("PASS: input-only HAL, hidden feed, mono, volume, mute, stale/missing frames, wrap");
}
