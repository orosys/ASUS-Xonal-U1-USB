// SPDX-License-Identifier: GPL-3.0-or-later
// Explicit input commands only. The dial and background agent remain output-only.
static void inputStatus(AudioDeviceID device) {
    printf("Xonar input %u: %s\n",device,stringProperty(device,kAudioObjectPropertyName).UTF8String);
    AudioObjectPropertyAddress a=addr(kAudioHardwarePropertyDefaultInputDevice,kAudioObjectPropertyScopeGlobal,0);
    AudioDeviceID selected=0;UInt32 n=sizeof(selected);
    check(AudioObjectGetPropertyData(kAudioObjectSystemObject,&a,0,NULL,&n,&selected),"read default input");
    printf("  Default input: %s\n",selected==device ? "Xonar" : "another device");
    UInt32 source=0;n=sizeof(source);a=addr(kAudioDevicePropertyDataSource,kAudioObjectPropertyScopeInput,0);
    if(!AudioObjectGetPropertyData(device,&a,0,NULL,&n,&source)) {
        CFStringRef name=NULL;AudioValueTranslation translation={&source,sizeof(source),&name,sizeof(name)};
        a.mSelector=kAudioDevicePropertyDataSourceNameForIDCFString;n=sizeof(translation);
        OSStatus result=AudioObjectGetPropertyData(device,&a,0,NULL,&n,&translation);
        printf("  Input source %u: %s\n",source,(!result && name) ? [(__bridge NSString *)name UTF8String] : "unknown");
        if(name)CFRelease(name);
    }
    for(UInt32 element=0;element<=channels(device,kAudioObjectPropertyScopeInput);++element) {
        Float32 volume=0,db=0;n=sizeof(volume);a=addr(kAudioDevicePropertyVolumeScalar,kAudioObjectPropertyScopeInput,element);
        if(!AudioObjectGetPropertyData(device,&a,0,NULL,&n,&volume)) {
            printf("  Input element %u volume: %.1f%%",element,volume*100);
            a.mSelector=kAudioDevicePropertyVolumeDecibels;n=sizeof(db);
            if(!AudioObjectGetPropertyData(device,&a,0,NULL,&n,&db))printf(" (%+.3f dB)",db);
            puts("");
        }
        UInt32 muted=0;n=sizeof(muted);a=addr(kAudioDevicePropertyMute,kAudioObjectPropertyScopeInput,element);
        if(!AudioObjectGetPropertyData(device,&a,0,NULL,&n,&muted))printf("  Input element %u mute: %s\n",element,muted ? "yes" : "no");
    }
}
static void inputVolume(AudioDeviceID device,Float32 volume) {
    UInt32 count=channels(device,kAudioObjectPropertyScopeInput),changed=0;
    for(UInt32 element=0;element<=count;++element) {
        AudioObjectPropertyAddress a=addr(kAudioDevicePropertyVolumeScalar,kAudioObjectPropertyScopeInput,element);
        Boolean writable=false;
        if(!AudioObjectHasProperty(device,&a) || AudioObjectIsPropertySettable(device,&a,&writable) || !writable)continue;
        check(AudioObjectSetPropertyData(device,&a,0,NULL,sizeof(volume),&volume),"set input volume");
        Float32 actual=0;UInt32 n=sizeof(actual);
        check(AudioObjectGetPropertyData(device,&a,0,NULL,&n,&actual),"verify input volume");
        if(fabsf(actual-volume)>0.02f){fprintf(stderr,"Input volume readback mismatch.\n");exit(1);}
        ++changed;if(element==0)break;
    }
    if(!changed){fprintf(stderr,"No writable input volume controls.\n");exit(1);}
    inputStatus(device);
}
static void inputMute(AudioDeviceID device,BOOL mute) {
    AudioObjectPropertyAddress a=addr(kAudioDevicePropertyMute,kAudioObjectPropertyScopeInput,0);
    UInt32 value=mute,actual=!mute,n=sizeof(actual);
    check(AudioObjectSetPropertyData(device,&a,0,NULL,sizeof(value),&value),"set input mute");
    check(AudioObjectGetPropertyData(device,&a,0,NULL,&n,&actual),"verify input mute");
    if(actual!=value){fprintf(stderr,"Input mute readback mismatch.\n");exit(1);}
    inputStatus(device);
}
static void inputSource(AudioDeviceID device,UInt32 source) {
    AudioObjectPropertyAddress a=addr(kAudioDevicePropertyDataSources,kAudioObjectPropertyScopeInput,0);
    UInt32 n=0;check(AudioObjectGetPropertyDataSize(device,&a,0,NULL,&n),"input source list size");
    UInt32 *sources=malloc(n);if(!sources){fprintf(stderr,"Cannot allocate input source list.\n");exit(1);}
    check(AudioObjectGetPropertyData(device,&a,0,NULL,&n,sources),"input source list");
    BOOL found=NO;for(UInt32 i=0;i<n/sizeof(*sources);++i)if(sources[i]==source)found=YES;
    free(sources);if(!found){fprintf(stderr,"Requested input source is not available.\n");exit(1);}
    // USB UAC1 selector unit 8: microphone, line connector, S/PDIF terminal.
    a.mSelector=kAudioDevicePropertyDataSource;
    UInt32 current=0;UInt32 currentSize=sizeof(current);
    check(AudioObjectGetPropertyData(device,&a,0,NULL,&currentSize,&current),"read current input source");
    if(current==source){inputStatus(device);return;}
    check(AudioObjectSetPropertyData(device,&a,0,NULL,sizeof(source),&source),"set input source");
    UInt32 actual=0;n=sizeof(actual);
    check(AudioObjectGetPropertyData(device,&a,0,NULL,&n,&actual),"verify input source");
    if(actual!=source){fprintf(stderr,"Input source readback mismatch.\n");exit(1);}
    inputStatus(device);
}
// Level-only diagnostic. PCM stays in Core Audio buffers; never monitored or saved.
typedef struct { _Atomic(float) peaks[2]; atomic_uint callbacks; } XonarInputMeter;
static OSStatus inputMeterCallback(AudioDeviceID device,const AudioTimeStamp *now,
        const AudioBufferList *input,const AudioTimeStamp *inputTime,
        AudioBufferList *output,const AudioTimeStamp *outputTime,void *context) {
    (void)device;(void)now;(void)inputTime;(void)output;(void)outputTime;
    XonarInputMeter *state=context;UInt32 channelOffset=0;
    for(UInt32 b=0;b<input->mNumberBuffers;++b) {
        const AudioBuffer *buffer=&input->mBuffers[b];
        if(buffer->mData && buffer->mNumberChannels) {
            const float *samples=buffer->mData;
            UInt32 count=buffer->mDataByteSize/sizeof(float);
            for(UInt32 c=0;c<buffer->mNumberChannels && channelOffset+c<2;++c) {
                float peak=0;
                for(UInt32 i=c;i<count;i+=buffer->mNumberChannels)
                    if(isfinite(samples[i]))peak=fmaxf(peak,fabsf(samples[i]));
                _Atomic(float) *value=&state->peaks[channelOffset+c];
                float previous=atomic_load_explicit(value,memory_order_relaxed);
                while(previous<peak && !atomic_compare_exchange_weak_explicit(value,&previous,peak,memory_order_relaxed,memory_order_relaxed)){}
            }
        }
        channelOffset+=buffer->mNumberChannels;
    }
    atomic_fetch_add_explicit(&state->callbacks,1,memory_order_relaxed);
    return noErr;
}
static void inputMeter(AudioDeviceID device,unsigned seconds) {
    AudioObjectPropertyAddress a=addr(kAudioDevicePropertyStreams,kAudioObjectPropertyScopeInput,0);
    AudioStreamID stream=0;UInt32 n=sizeof(stream);
    check(AudioObjectGetPropertyData(device,&a,0,NULL,&n,&stream),"get input stream");
    if(n!=sizeof(stream)){fprintf(stderr,"Expected one U1 input stream.\n");exit(1);}
    AudioStreamBasicDescription format={0};n=sizeof(format);
    a=addr(kAudioStreamPropertyVirtualFormat,kAudioObjectPropertyScopeGlobal,0);
    check(AudioObjectGetPropertyData(stream,&a,0,NULL,&n,&format),"read input client format");
    if(format.mFormatID!=kAudioFormatLinearPCM || !(format.mFormatFlags & kAudioFormatFlagIsFloat) || format.mBitsPerChannel!=32 || (format.mChannelsPerFrame<1 || format.mChannelsPerFrame>2)){fprintf(stderr,"Input meter requires mono/stereo float32 virtual format.\n");exit(1);}
    XonarInputMeter state={0};atomic_init(&state.peaks[0],0);atomic_init(&state.peaks[1],0);atomic_init(&state.callbacks,0);
    AudioDeviceIOProcID proc=NULL;
    check(AudioDeviceCreateIOProcID(device,inputMeterCallback,&state,&proc),"create input meter");
    printf("Measuring input %u (%s) for %u seconds at %.0f Hz. No playback or recording file.\n",device,stringProperty(device,kAudioObjectPropertyName).UTF8String,seconds,format.mSampleRate);fflush(stdout);
    OSStatus result=AudioDeviceStart(device,proc);
    if(result){AudioDeviceDestroyIOProcID(device,proc);check(result,"start input meter (microphone permission may be required)");}
    float maximumPeak=0;
    for(unsigned i=0;i<seconds;++i) {
        CFRunLoopRunInMode(kCFRunLoopDefaultMode,1,false);
        float l=atomic_exchange(&state.peaks[0],0),r=atomic_exchange(&state.peaks[1],0);
        maximumPeak=fmaxf(maximumPeak,fmaxf(l,r));
        printf("%2us: L=%+.1f dBFS R=%+.1f dBFS peak=%.7f/%.7f callbacks=%u\n",i+1,l>0?20*log10f(l):-INFINITY,r>0?20*log10f(r):-INFINITY,l,r,atomic_load(&state.callbacks));fflush(stdout);
    }
    AudioDeviceStop(device,proc);AudioDeviceDestroyIOProcID(device,proc);
    if(!atomic_load(&state.callbacks))puts("No input callbacks; the input stream is not verified.");
    else if(maximumPeak<=2.0f/32768.0f)puts("Input stream received, but only near digital silence (<=2 LSB of 16-bit PCM). Voice input is NOT verified. Check permission, microphone and input hardware.");
    else puts("Nonzero PCM above the near-silence floor received. Confirm speech rather than noise using the system input meter.");
}
