// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef XONAR_MIC_DSP_H
#define XONAR_MIC_DSP_H
#include <math.h>
#include "MicDevice.h"

typedef struct { double b0,b1,b2,a1,a2,s1,s2; } MicSection;
typedef struct {
    MicSection highpass,lower,mid,presence,treble;
    float amp;
    unsigned warmup;
} MicDSP;

static inline MicSection micSection(double b0,double b1,double b2,double a0,double a1,double a2) {
    return (MicSection){b0/a0,b1/a0,b2/a0,a1/a0,a2/a0,0,0};
}
static inline MicSection micBell(double hz,double db,double q) {
    double w=2*M_PI*hz/U1_MIC_RATE,c=cos(w),alpha=sin(w)/(2*q),a=pow(10,db/40);
    return micSection(1+alpha*a,-2*c,1-alpha*a,1+alpha/a,-2*c,1-alpha/a);
}
static inline void micInit(MicDSP *p,float gainDB) {
    // Magnitude correction for the bundled microphone. Keep the curves broad
    // so that narrow room reflections do not become notches in speech.
    double w=2*M_PI*80/U1_MIC_RATE,c=cos(w),alpha=sin(w)/sqrt(2);
    p->highpass=micSection((1+c)/2,-1-c,(1+c)/2,1+alpha,-2*c,1-alpha);
    p->lower=micBell(375,-1.6,.94);
    p->mid=micBell(1870,-4.4,1.8);
    p->presence=micBell(3370,4.8,1.65);
    w=2*M_PI*3800/U1_MIC_RATE;c=cos(w);double a=pow(10,4.0/40);
    double v=sqrt(2*a)*sin(w),u=a+1,t=a-1;
    p->treble=micSection(a*(u+t*c+v),-2*a*(t+u*c),a*(u+t*c-v),
                         u-t*c+v,2*(t-u*c),u-t*c-v);
    p->amp=powf(10,gainDB/20);
    p->warmup=0;
}
static inline double micFilter(MicSection *p,double x) {
    double y=p->b0*x+p->s1;
    p->s1=p->b1*x-p->a1*y+p->s2;
    p->s2=p->b2*x-p->a2*y;
    return y;
}
static inline float micProcess(MicDSP *p,float l,float r) {
    if(!isfinite(l)||!isfinite(r))return 0;
    double x=0.5*(fmax(-1,fmin(1,l))+fmax(-1,fmin(1,r)));
    x=micFilter(&p->highpass,x);
    x=micFilter(&p->lower,x);
    x=micFilter(&p->mid,x);
    x=micFilter(&p->presence,x);
    x=micFilter(&p->treble,x)*p->amp;
    // Suppress DC settling on start. Below -3 dBFS the path stays linear.
    if(p->warmup<1440){p->warmup++;x*=fmax(0,((double)p->warmup-480)/960);}
    if(fabs(x)>.70)x=copysign(.70+.27*tanh((fabs(x)-.70)/.27),x);
    return (float)x;
}
#endif
