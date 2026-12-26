// SPDX-License-Identifier: GPL-3.0-or-later
#define main xonar_cli_main
#include "../Sources/xonar.m"
#undef main
#include <assert.h>

static double response(float hz) {
    MicDSP mic={0};micInit(&mic,7.6f);
    double sum=0;
    for(int j=0;j<2*U1_MIC_RATE;j++){
        float x=.01f*sinf(j*(2*M_PI*hz/U1_MIC_RATE));
        float y=micProcess(&mic,x+.02f,x-.045f);
        if(j>=U1_MIC_RATE)sum+=y*y;
    }
    return 20*log10(sqrt(2*sum/U1_MIC_RATE)/.01);
}
int main(void){
    assert(response(10)<-25);
    assert(fabs(response(440)-6.0)<.45);
    assert(response(1870)<5.3);
    assert(response(3370)>12 && response(3370)<14);
    assert(response(5900)>10.8 && response(5900)<12.5);
    MicBridge b={0};micInit(&b.dsp,7.6f);atomic_init(&b.callbacks,0);
    float stereo[]={.25,.25,NAN,1,INFINITY,1,1,1};float mono[5];
    AudioBufferList input={.mNumberBuffers=1,.mBuffers={{2,sizeof(stereo),stereo}}};
    AudioBufferList output={.mNumberBuffers=1,.mBuffers={{1,sizeof(mono),mono}}};
    for(int i=0;i<48000;i++)assert(fabs(micProcess(&b.dsp,.02f,-.045f))<.03);
    assert(fabs(micProcess(&b.dsp,.02f,-.045f))<1.e-6);
    micRender(0,NULL,&input,NULL,&output,NULL,&b);
    assert(mono[0]>.3 && !mono[1] && !mono[2] && mono[3]<=.971 && !mono[4]);
    float left[]={.5f,.75f},right[]={-.5f,-.75f};
    struct {UInt32 count;AudioBuffer buffers[2];} split={2,{{1,sizeof(left),left},{1,sizeof(right),right}}};
    micInit(&b.dsp,16.6f);b.dsp.warmup=1440;
    micRender(0,NULL,(AudioBufferList *)&split,NULL,&output,NULL,&b);
    for(int i=0;i<5;i++)assert(!mono[i]);
    for(int j=0;j<U1_MIC_RATE;j++){
        float x=j%2?1:-1;
        assert(fabs(micProcess(&b.dsp,x,x))<.971);
    }
    puts("PASS: DC removal, response, gain, limiting, stereo to mono, invalid samples, unequal buffers");
}
