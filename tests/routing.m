// SPDX-License-Identifier: GPL-3.0-or-later
// Opt-in integration test: temporarily changes output/volume/mute, then restores.
#import <CoreAudio/CoreAudio.h>
#include <stdbool.h>
static bool rejectDbWrites;
static OSStatus routingWrite(AudioObjectID object,const AudioObjectPropertyAddress *address,
                            UInt32 qualifierSize,const void *qualifier,UInt32 size,const void *data) {
    if(rejectDbWrites && address->mSelector==kAudioDevicePropertyVolumeDecibels)
        return kAudioHardwareUnspecifiedError;
    return AudioObjectSetPropertyData(object,address,qualifierSize,qualifier,size,data);
}
#define AudioObjectSetPropertyData routingWrite
#define main xonar_cli_main
#include "../Sources/xonar.m"
#undef main
#undef AudioObjectSetPropertyData
static void requireStatus(OSStatus status) {
    if (status) @throw [NSException exceptionWithName:@"RoutingTest" reason:[NSString stringWithFormat:@"Core Audio status %d", status] userInfo:nil];
}
int main(void) { @autoreleasepool {
    AudioObjectPropertyAddress output = addr(kAudioHardwarePropertyDefaultOutputDevice, kAudioObjectPropertyScopeGlobal, 0);
    AudioObjectPropertyAddress volume = addr(kAudioHardwareServiceDeviceProperty_VirtualMainVolume, kAudioObjectPropertyScopeOutput, 0);
    AudioObjectPropertyAddress mute = addr(kAudioDevicePropertyMute, kAudioObjectPropertyScopeOutput, 0);
    AudioDeviceID original = 0; UInt32 n = sizeof(original);
    requireStatus(AudioObjectGetPropertyData(kAudioObjectSystemObject, &output, 0, NULL, &n, &original));
    io_service_t usb = findUSB();
    AudioDeviceID xonar = findAudio(usb, kAudioObjectPropertyScopeOutput, NO);
    IOObjectRelease(usb);
    AudioObjectPropertyAddress devicesProperty = addr(kAudioHardwarePropertyDevices, kAudioObjectPropertyScopeGlobal, 0);
    requireStatus(AudioObjectGetPropertyDataSize(kAudioObjectSystemObject, &devicesProperty, 0, NULL, &n));
    AudioDeviceID *devices = malloc(n);
    requireStatus(AudioObjectGetPropertyData(kAudioObjectSystemObject, &devicesProperty, 0, NULL, &n, devices));
    AudioDeviceID alternate = 0;
    for (unsigned i=0; i<n/sizeof(*devices); ++i)
        if ([stringProperty(devices[i], kAudioObjectPropertyName) isEqual:@"Audioengine 2+"]) alternate = devices[i];
    free(devices);
    if (!xonar || !alternate) { fprintf(stderr, "Test needs Xonar and Audioengine 2+.\n"); return 1; }
    int result = 0;
    @try {
        AudioDeviceID targets[] = {xonar, alternate};
        for (unsigned i=0; i<2; ++i) {
            AudioDeviceID target = targets[i]; Float32 savedVolume = 0; UInt32 savedMute = 0;
            n = sizeof(savedVolume); requireStatus(AudioObjectGetPropertyData(target, &volume, 0, NULL, &n, &savedVolume));
            n = sizeof(savedMute); requireStatus(AudioObjectGetPropertyData(target, &mute, 0, NULL, &n, &savedMute));
            @try {
                requireStatus(AudioObjectSetPropertyData(kAudioObjectSystemObject, &output, 0, NULL, sizeof(target), &target));
                // HAL delivers default-device change notifications asynchronously.
                CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.15, false);
                rejectDbWrites=true;
                BOOL incorrectlyAccepted=adjustDecibels(target,-1);
                rejectDbWrites=false;
                if(incorrectlyAccepted)@throw [NSException exceptionWithName:@"RoutingTest" reason:@"Failed dB write was accepted; scalar fallback would be skipped" userInfo:nil];
                puts("PASS: rejected dB writes trigger scalar fallback");
                // All loud boundary checks run muted; never expose test maxima.
                UInt32 testMuted=1;
                requireStatus(AudioObjectSetPropertyData(target,&mute,0,NULL,sizeof(testMuted),&testMuted));
                Float32 maximum=1;
                requireStatus(AudioObjectSetPropertyData(target,&volume,0,NULL,sizeof(maximum),&maximum));
                CFRunLoopRunInMode(kCFRunLoopDefaultMode,0.15,false);
                for(int step=0;step<3;++step) {
                    Float32 before=0,after=0;n=sizeof(before);
                    requireStatus(AudioObjectGetPropertyData(target,&volume,0,NULL,&n,&before));
                    applyDial((XonarDialEvent){.direction=-1});
                    CFRunLoopRunInMode(kCFRunLoopDefaultMode,0.15,false);
                    n=sizeof(after);requireStatus(AudioObjectGetPropertyData(target,&volume,0,NULL,&n,&after));
                    if(after>=before)@throw [NSException exceptionWithName:@"RoutingTest" reason:@"Downward step stuck at maximum" userInfo:nil];
                    printf("Maximum regression: %.4f -> %.4f\n",before,after);
                }
                Float32 baseline = 0.25;
                requireStatus(AudioObjectSetPropertyData(target, &volume, 0, NULL, sizeof(baseline), &baseline));
                n=sizeof(baseline);
                CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.1, false);
                requireStatus(AudioObjectGetPropertyData(target, &volume, 0, NULL, &n, &baseline));

                CFAbsoluteTime start = CFAbsoluteTimeGetCurrent();
                applyDial((XonarDialEvent){.direction=1});
                double ms = (CFAbsoluteTimeGetCurrent()-start)*1000;
                CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.1, false);
                Float32 actual = 0; n=sizeof(actual);
                requireStatus(AudioObjectGetPropertyData(target, &volume, 0, NULL, &n, &actual));
                AudioDeviceID routed=0; n=sizeof(routed);
                requireStatus(AudioObjectGetPropertyData(kAudioObjectSystemObject,&output,0,NULL,&n,&routed));
                printf("Routing target=%u default=%u baseline=%.4f volume=%.4f\n",target,routed,baseline,actual);
                // A DAC may round an individual 4% step to its existing level.
                // Further phase transitions must accumulate and cross a step.
                for (int step=0; actual <= baseline && step<4; ++step) {
                    applyDial((XonarDialEvent){.direction=1});
                    CFRunLoopRunInMode(kCFRunLoopDefaultMode,0.1,false);
                    n=sizeof(actual); requireStatus(AudioObjectGetPropertyData(target,&volume,0,NULL,&n,&actual));
                }
                if (actual <= baseline) @throw [NSException exceptionWithName:@"RoutingTest" reason:@"Volume did not follow default output" userInfo:nil];
                Float32 middle=0.5f;
                requireStatus(AudioObjectSetPropertyData(target,&volume,0,NULL,sizeof(middle),&middle));
                CFRunLoopRunInMode(kCFRunLoopDefaultMode,0.2,false);
                for (int direction=1; direction>=-1; direction-=2) {
                    for (int step=0; step<3; ++step) {
                        Float32 before=0, after=0; n=sizeof(before);
                        requireStatus(AudioObjectGetPropertyData(target,&volume,0,NULL,&n,&before));
                        applyDial((XonarDialEvent){.direction=direction});
                        // Separated single transitions reproduce slow physical rotation.
                        CFRunLoopRunInMode(kCFRunLoopDefaultMode,0.3,false);
                        n=sizeof(after); requireStatus(AudioObjectGetPropertyData(target,&volume,0,NULL,&n,&after));
                        printf("Slow direction=%d: %.4f -> %.4f\n",direction,before,after);
                        if ((after-before)*direction < 0.001f) @throw [NSException exceptionWithName:@"RoutingTest" reason:@"Slow single dial transition failed to change volume" userInfo:nil];
                    }
                }
                Float32 zero=0;requireStatus(AudioObjectSetPropertyData(target,&volume,0,NULL,sizeof(zero),&zero));
                CFRunLoopRunInMode(kCFRunLoopDefaultMode,0.15,false);
                applyDial((XonarDialEvent){.clicked=true});
                UInt32 muted=0; n=sizeof(muted);
                requireStatus(AudioObjectGetPropertyData(target, &mute, 0, NULL, &n, &muted));
                if (muted) @throw [NSException exceptionWithName:@"RoutingTest" reason:@"Mute did not follow default output" userInfo:nil];
                printf("PASS %s: volume %.1f%%, mute toggled, volume event %.2f ms\n", [stringProperty(target,kAudioObjectPropertyName) UTF8String], actual*100, ms);
            } @finally {
                AudioObjectSetPropertyData(target, &volume, 0, NULL, sizeof(savedVolume), &savedVolume);
                CFRunLoopRunInMode(kCFRunLoopDefaultMode,0.15,false);
                AudioObjectSetPropertyData(target, &mute, 0, NULL, sizeof(savedMute), &savedMute);
            }
        }
    } @catch (NSException *error) { fprintf(stderr, "%s\n", error.reason.UTF8String); result=1; }
    @finally { AudioObjectSetPropertyData(kAudioObjectSystemObject, &output, 0, NULL, sizeof(original), &original); }
    return result;
} }
