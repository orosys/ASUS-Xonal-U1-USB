// SPDX-License-Identifier: GPL-3.0-or-later
#define main xonar_cli_main
#include "../Sources/xonar.m"
#undef main
#include <assert.h>
int main(void){@autoreleasepool{
    XonarHeadphoneGain state={0};float gain=powf(10,-24.0f/20);
    atomic_init(&state.gain,gain);atomic_init(&state.callbacks,0);atomic_init(&state.inputPeak,0);atomic_init(&state.outputPeak,0);
    float samples[]={1,-1,.5,-.5,NAN,INFINITY};float out[6]={0};
    AudioBufferList input={.mNumberBuffers=1,.mBuffers={{.mNumberChannels=2,.mDataByteSize=sizeof(samples),.mData=samples}}};
    AudioBufferList output={.mNumberBuffers=1,.mBuffers={{.mNumberChannels=2,.mDataByteSize=sizeof(out),.mData=out}}};
    headphoneRender(0,NULL,&input,NULL,&output,NULL,&state);
    assert(fabsf(out[0]-gain)<.000001f && fabsf(out[1]+gain)<.000001f);
    assert(fabsf(out[2]-.5f*gain)<.000001f && out[4]==0 && out[5]==0);
    assert(fabsf(atomic_load(&state.outputPeak)/atomic_load(&state.inputPeak)-gain)<.000001f);
    // Empty input must clear old output; never read past unequal buffer sizes.
    input.mBuffers[0].mDataByteSize=0;
    headphoneRender(0,NULL,&input,NULL,&output,NULL,&state);
    for(unsigned i=0;i<6;i++)assert(out[i]==0);
    assert(atomic_load(&state.callbacks)==2);
    struct {UInt32 count;AudioBuffer buffers[2];} split={2,{{1,3*sizeof(float),samples},{1,3*sizeof(float),samples+3}}};
    headphoneRender(0,NULL,(AudioBufferList*)&split,NULL,&output,NULL,&state);
    assert(fabsf(out[0]-gain)<.000001f && fabsf(out[1]+.5f*gain)<.000001f);
    puts("PASS: -24 dB amplitude, stereo/noninterleaved routing, invalid samples, empty buffers");
    return 0;
}}
