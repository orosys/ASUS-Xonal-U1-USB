// SPDX-License-Identifier: GPL-3.0-or-later
// Xonar HID protocol/decoder adapted from asus-xonar-u1-utils (xonard).
// Copyright 2012-2013 Alessandro Pignotti; edited 2015 Giuseppe Cuccu.
// macOS Core Audio/IOHID port and changes: 2026-10-18.
// This program is distributed WITHOUT ANY WARRANTY. See LICENSE.
#import <Foundation/Foundation.h>
#import <CoreAudio/CoreAudio.h>
#import <AudioUnit/AudioUnit.h>
#import <AudioToolbox/AudioHardwareService.h>
#import <IOKit/IOCFPlugIn.h>
#import <IOKit/usb/IOUSBLib.h>
#import <IOKit/hid/IOHIDManager.h>
#include <stdatomic.h>
#include <math.h>
#include <sys/file.h>
#include <fcntl.h>
#include <unistd.h>
#include "dial.h"
#include "VolumeSteps.h"

static void check(OSStatus s, const char *operation) {
    if (s) { fprintf(stderr, "%s: error %d (0x%08x)\n", operation, (int)s, (unsigned)s); exit(1); }
}
static AudioObjectPropertyAddress addr(UInt32 selector, UInt32 scope, UInt32 element) {
    return (AudioObjectPropertyAddress){selector, scope, element};
}
static NSString *stringProperty(AudioObjectID d, UInt32 selector) {
    CFStringRef value = NULL; UInt32 n = sizeof(value);
    AudioObjectPropertyAddress a = addr(selector, kAudioObjectPropertyScopeGlobal, 0);
    if (AudioObjectGetPropertyData(d, &a, 0, NULL, &n, &value)) return @"";
    return CFBridgingRelease(value);
}
#include "HeadphoneGain.h"
#include "VolumeToast.h"
static UInt32 channels(AudioDeviceID d, UInt32 scope) {
    AudioObjectPropertyAddress a = addr(kAudioDevicePropertyStreamConfiguration, scope, 0);
    UInt32 n = 0, total = 0;
    if (AudioObjectGetPropertyDataSize(d, &a, 0, NULL, &n)) return 0;
    AudioBufferList *list = calloc(1, n);
    if (list && !AudioObjectGetPropertyData(d, &a, 0, NULL, &n, list))
        for (UInt32 i = 0; i < list->mNumberBuffers; ++i) total += list->mBuffers[i].mNumberChannels;
    free(list); return total;
}
static uint32_t number(io_service_t s, CFStringRef key) {
    CFTypeRef p = IORegistryEntryCreateCFProperty(s, key, kCFAllocatorDefault, 0);
    int32_t value = 0;
    if (p) { if (CFGetTypeID(p) == CFNumberGetTypeID()) CFNumberGetValue(p, kCFNumberSInt32Type, &value); CFRelease(p); }
    return (uint32_t)value;
}
static void controls(AudioDeviceID d) {
    for (UInt32 element = 0; element <= 2; ++element) {
        UInt32 n = sizeof(Float32); Float32 volume = 0;
        AudioObjectPropertyAddress a = addr(kAudioDevicePropertyVolumeScalar, kAudioObjectPropertyScopeOutput, element);
        if (AudioObjectHasProperty(d, &a) && !AudioObjectGetPropertyData(d, &a, 0, NULL, &n, &volume))
            printf("  Output element %u volume: %.1f%%\n", element, volume * 100);
        UInt32 mute = 0; n = sizeof(mute); a.mSelector = kAudioDevicePropertyMute;
        if (AudioObjectHasProperty(d, &a) && !AudioObjectGetPropertyData(d, &a, 0, NULL, &n, &mute))
            printf("  Output element %u mute: %s\n", element, mute ? "yes" : "no");
    }
}
static void setVolume(AudioDeviceID d, Float32 volume) {
    AudioObjectPropertyAddress a = addr(kAudioHardwareServiceDeviceProperty_VirtualMainVolume, kAudioObjectPropertyScopeOutput, 0);
    Boolean writable = false;
    if (AudioObjectHasProperty(d, &a) && !AudioObjectIsPropertySettable(d, &a, &writable) && writable) {
        check(AudioObjectSetPropertyData(d, &a, 0, NULL, sizeof(volume), &volume), "set main volume");
        Float32 actual = -1; UInt32 n = sizeof(actual);
        check(AudioObjectGetPropertyData(d, &a, 0, NULL, &n, &actual), "verify main volume");
        if (fabsf(actual - volume) > 0.02) { fprintf(stderr, "Main volume readback mismatch.\n"); exit(1); }
    } else {
        unsigned changed = 0;
        for (UInt32 element = 0; element <= 2; ++element) {
            a = addr(kAudioDevicePropertyVolumeScalar, kAudioObjectPropertyScopeOutput, element);
            writable = false;
            if (!AudioObjectHasProperty(d, &a) || AudioObjectIsPropertySettable(d, &a, &writable) || !writable) continue;
            check(AudioObjectSetPropertyData(d, &a, 0, NULL, sizeof(volume), &volume), "set channel volume");
            Float32 actual = -1; UInt32 n = sizeof(actual);
            check(AudioObjectGetPropertyData(d, &a, 0, NULL, &n, &actual), "verify channel volume");
            if (fabsf(actual - volume) > 0.02) { fprintf(stderr, "Channel volume readback mismatch.\n"); exit(1); }
            ++changed;
            if (element == 0) break;
        }
        if (!changed) { fprintf(stderr, "No writable output volume controls.\n"); exit(1); }
    }
    printf("Xonar volume set to %.0f%%.\n", volume * 100); controls(d);
}
static void setMute(AudioDeviceID d, BOOL enabled) {
    AudioObjectPropertyAddress a = addr(kAudioDevicePropertyMute, kAudioObjectPropertyScopeOutput, 0);
    UInt32 value = enabled, actual = !enabled, n = sizeof(actual);
    check(AudioObjectSetPropertyData(d, &a, 0, NULL, sizeof(value), &value), "set mute");
    check(AudioObjectGetPropertyData(d, &a, 0, NULL, &n, &actual), "verify mute");
    if (value != actual) { fprintf(stderr, "Mute readback mismatch.\n"); exit(1); }
    printf("Xonar mute: %s\n", enabled ? "on" : "off");
}
#include "InputControls.h"
static io_service_t findUSB(void) {
    io_iterator_t iter = 0; io_service_t s, found = 0;
    check(IOServiceGetMatchingServices(kIOMainPortDefault, IOServiceMatching("IOUSBHostDevice"), &iter), "enumerate USB");
    while ((s = IOIteratorNext(iter))) {
        uint32_t v = number(s, CFSTR("idVendor")), p = number(s, CFSTR("idProduct"));
        if (v == 0x0b05 && (p == 0x1739 || p == 0x1743)) {
            if (found) { IOObjectRelease(s); IOObjectRelease(found); IOObjectRelease(iter); fprintf(stderr, "Multiple Xonar U1 devices: connect only one.\n"); exit(1); }
            found = s;
        } else IOObjectRelease(s);
    }
    IOObjectRelease(iter);
    if (!found) { fprintf(stderr, "Xonar U1 USB device (0b05:1739/1743) not found.\n"); exit(1); }
    return found;
}
static IOUSBDeviceInterface **usbInterface(io_service_t s) {
    IOCFPlugInInterface **plugin = NULL; SInt32 score = 0;
    check(IOCreatePlugInInterfaceForService(s, kIOUSBDeviceUserClientTypeID, kIOCFPlugInInterfaceID, &plugin, &score), "USB plugin");
    IOUSBDeviceInterface **device = NULL;
    HRESULT h = (*plugin)->QueryInterface(plugin, CFUUIDGetUUIDBytes(kIOUSBDeviceInterfaceID), (LPVOID *)&device);
    (*plugin)->Release(plugin);
    if (h || !device) { fprintf(stderr, "USB interface unavailable: %d\n", (int)h); exit(1); }
    return device;
}
// Link Core Audio devices to this USB location through the Apple USB UID.
// Never select by the generic product name, shared by unrelated C-Media devices.
static AudioDeviceID findAudio(io_service_t usb, UInt32 scope, BOOL verbose) {
    uint32_t location = number(usb, CFSTR("locationID"));
    NSString *locationText = [NSString stringWithFormat:@"%x", location];
    AudioObjectPropertyAddress a = addr(kAudioHardwarePropertyDevices, kAudioObjectPropertyScopeGlobal, 0);
    UInt32 n = 0; check(AudioObjectGetPropertyDataSize(kAudioObjectSystemObject, &a, 0, NULL, &n), "audio device count");
    AudioDeviceID *devices = malloc(n);
    check(AudioObjectGetPropertyData(kAudioObjectSystemObject, &a, 0, NULL, &n, devices), "audio devices");
    AudioDeviceID found = 0;
    for (UInt32 i = 0; i < n / sizeof(*devices); ++i) {
        NSString *uid = stringProperty(devices[i], kAudioDevicePropertyDeviceUID);
        if (verbose) printf("Audio %u: %s | %s | in=%u out=%u\n", devices[i], [stringProperty(devices[i], kAudioObjectPropertyName) UTF8String], uid.UTF8String, channels(devices[i], kAudioObjectPropertyScopeInput), channels(devices[i], kAudioObjectPropertyScopeOutput));
        NSArray<NSString *> *parts = [uid componentsSeparatedByString:@":"];
        BOOL match = parts.count == 5 && [parts[0] isEqual:@"AppleUSBAudioEngine"] &&
            [[parts[3] lowercaseString] isEqual:locationText];
        if (match && channels(devices[i], scope)) {
            if (verbose) controls(devices[i]);
            if (found) { fprintf(stderr, "Ambiguous Core Audio match.\n"); exit(1); }
            found = devices[i];
        }
    }
    free(devices); return found;
}
#include "MicBridge.h"
static void describe(io_service_t s) {
    printf("USB Xonar U1: %04x:%04x location=0x%08x\n", number(s, CFSTR("idVendor")), number(s, CFSTR("idProduct")), number(s, CFSTR("locationID")));
    (void)findAudio(s, kAudioObjectPropertyScopeOutput, YES);
    IOUSBDeviceInterface **dev = usbInterface(s);
    IOUSBConfigurationDescriptorPtr conf = NULL;
    IOReturn result = (*dev)->GetConfigurationDescriptorPtr(dev, 0, &conf);
    if (!result && conf) {
        unsigned length = CFSwapInt16LittleToHost(conf->wTotalLength);
        const uint8_t *p = (const uint8_t *)conf;
        printf("USB configuration (%u bytes):\n", length);
        for (unsigned offset = 0; offset + 2 <= length;) {
            unsigned count = p[offset]; if (count < 2 || offset + count > length) break;
            printf("  %04x:", offset); for (unsigned j = 0; j < count; ++j) printf(" %02x", p[offset+j]); puts(""); offset += count;
        }
    } else fprintf(stderr, "Descriptor read: 0x%08x\n", result);
    (*dev)->Release(dev);
}
typedef struct { XonarDial dial; BOOL control; unsigned reports; int pendingSteps; BOOL pendingClick; AudioDeviceID audio; IOHIDDeviceRef hid; int ledMuted; CFAbsoluteTime ledPoll; } DialState;
static IOReturn ledReport(IOHIDDeviceRef device,uint8_t command,uint8_t length,uint8_t value,uint8_t period) {
    uint8_t report[16]={command,length,value,period};
    return IOHIDDeviceSetReport(device,kIOHIDReportTypeOutput,0,report,sizeof(report));
}
static void syncLED(DialState *state) {
    if(!state->control || !state->hid || CFAbsoluteTimeGetCurrent()-state->ledPoll<0.25)return;
    state->ledPoll=CFAbsoluteTimeGetCurrent();
    AudioDeviceID target=0;UInt32 n=sizeof(target);
    AudioObjectPropertyAddress a=addr(kAudioHardwarePropertyDefaultOutputDevice,kAudioObjectPropertyScopeGlobal,0);
    if(AudioObjectGetPropertyData(kAudioObjectSystemObject,&a,0,NULL,&n,&target))return;
    UInt32 muted=0;n=sizeof(muted);a=addr(kAudioDevicePropertyMute,kAudioObjectPropertyScopeOutput,0);
    if(AudioObjectGetPropertyData(target,&a,0,NULL,&n,&muted))return;
    if(state->ledMuted==(int)!!muted)return;
    IOReturn result=0;
    if(muted) {
        // xonard LED protocol: blue duty 0 in blink mode turns blue off;
        // red duty greater than its period gives a steady red indication.
        result=ledReport(state->hid,0x13,2,0,100);
        if(!result)result=ledReport(state->hid,0x11,2,101,100);
        if(!result)result=ledReport(state->hid,2,1,0x9e,0);
    } else result=ledReport(state->hid,2,1,0x8c,0);
    if(!result)state->ledMuted=!!muted;
    else fprintf(stderr,"Xonar LED configuration: 0x%08x\n",result);
}
static BOOL adjustDecibels(AudioDeviceID device, int steps) {
    static struct { AudioDeviceID device; UInt32 element; XonarVolumeSteps steps; } cache[16];
    static unsigned nextCache;
    // Scalar ranges are nonlinear and can have very coarse hardware steps.
    // A 4% increase can round DOWN to the existing value on Audioengine 2+.
    // Native 1 dB increments avoid that directional dead zone and preserve balance.
    UInt32 elements[2] = {0, 0}, count = 1;
    AudioObjectPropertyAddress a = addr(kAudioDevicePropertyVolumeDecibels, kAudioObjectPropertyScopeOutput, 0);
    Boolean writable = false;
    if (!AudioObjectHasProperty(device,&a) || AudioObjectIsPropertySettable(device,&a,&writable) || !writable) {
        a.mSelector=kAudioDevicePropertyPreferredChannelsForStereo;
        UInt32 n=sizeof(elements);
        if (AudioObjectGetPropertyData(device,&a,0,NULL,&n,elements)) {
            UInt32 channelCount=channels(device,kAudioObjectPropertyScopeOutput);
            if (!channelCount) return NO;
            elements[0]=1; elements[1]=channelCount>1 ? 2 : 1;
        }
        count=elements[0] == elements[1] ? 1 : 2;
    }
    Float32 values[2]; AudioValueRange ranges[2];
    for (UInt32 i=0; i<count; ++i) {
        a=addr(kAudioDevicePropertyVolumeDecibels,kAudioObjectPropertyScopeOutput,elements[i]);
        writable=false; UInt32 n=sizeof(values[i]);
        if (!AudioObjectHasProperty(device,&a) || AudioObjectIsPropertySettable(device,&a,&writable) || !writable ||
            AudioObjectGetPropertyData(device,&a,0,NULL,&n,&values[i])) return NO;
        a.mSelector=kAudioDevicePropertyVolumeRangeDecibels; n=sizeof(ranges[i]);
        if (AudioObjectGetPropertyData(device,&a,0,NULL,&n,&ranges[i]) || !isfinite(ranges[i].mMinimum) || !isfinite(ranges[i].mMaximum) || ranges[i].mMinimum>ranges[i].mMaximum) return NO;
    }
    BOOL succeeded=YES;
    for (UInt32 i=0; i<count; ++i) {
        unsigned slot=0;
        for (; slot<16; ++slot) if(cache[slot].device==device && cache[slot].element==elements[i])break;
        if(slot==16){slot=nextCache++%16;memset(&cache[slot],0,sizeof(cache[slot]));cache[slot].device=device;cache[slot].element=elements[i];}
        float requested=xonarVolumeNext(&cache[slot].steps,values[i],(float)ranges[i].mMinimum,(float)ranges[i].mMaximum,(float)steps);
        values[i]=requested;
        a=addr(kAudioDevicePropertyVolumeDecibels,kAudioObjectPropertyScopeOutput,elements[i]);
        OSStatus status=AudioObjectSetPropertyData(device,&a,0,NULL,sizeof(values[i]),&values[i]);
        if (status) {
            fprintf(stderr,"Dial dB write on output %u element %u: %d\n",device,elements[i],status);
            cache[slot].steps.valid=false;succeeded=NO;
        } else {
            Float32 actual=0;UInt32 n=sizeof(actual);
            if(!AudioObjectGetPropertyData(device,&a,0,NULL,&n,&actual))xonarVolumeCommit(&cache[slot].steps,actual);
        }
    }
    return succeeded;
}
// The dial controls the current default output, including after a live switch.
// Read back hardware dB writes so quantized steps can accumulate correctly.
// Never touch input/microphone controls.
static void applyDial(XonarDialEvent event) {
    static AudioDeviceID volumeTarget = 0;
    static Float32 desiredVolume = 0, observedVolume = -1;
    if (!event.direction && !event.clicked) return;
    AudioDeviceID target = 0; UInt32 n = sizeof(target);
    AudioObjectPropertyAddress a = addr(kAudioHardwarePropertyDefaultOutputDevice, kAudioObjectPropertyScopeGlobal, 0);
    OSStatus status = AudioObjectGetPropertyData(kAudioObjectSystemObject, &a, 0, NULL, &n, &target);
    if (status || !target) return;
    if (event.direction && !adjustDecibels(target,event.direction)) {
        a = addr(kAudioHardwareServiceDeviceProperty_VirtualMainVolume, kAudioObjectPropertyScopeOutput, 0);
        Float32 volume = 0; n = sizeof(volume); Boolean writable = false;
        if (AudioObjectHasProperty(target, &a) && !AudioObjectIsPropertySettable(target, &a, &writable) && writable &&
            !AudioObjectGetPropertyData(target, &a, 0, NULL, &n, &volume)) {
            // Some USB DACs quantize volume so one small scalar step rounds
            // back to the same hardware value. Retain that fractional movement.
            if (volumeTarget != target || fabsf(volume-observedVolume) > 0.005f) desiredVolume = volume;
            volumeTarget = target; observedVolume = volume;
            desiredVolume = fmaxf(0, fminf(1, desiredVolume + event.direction * 0.04f));
            volume = desiredVolume;
            status = AudioObjectSetPropertyData(target, &a, 0, NULL, sizeof(volume), &volume);
        } else {
            // Devices without a virtual main may expose only per-channel controls.
            for (UInt32 element = 0; element <= channels(target, kAudioObjectPropertyScopeOutput); ++element) {
                a = addr(kAudioDevicePropertyVolumeScalar, kAudioObjectPropertyScopeOutput, element);
                writable = false; n = sizeof(volume);
                if (!AudioObjectHasProperty(target, &a) || AudioObjectIsPropertySettable(target, &a, &writable) || !writable ||
                    AudioObjectGetPropertyData(target, &a, 0, NULL, &n, &volume)) continue;
                volume = fmaxf(0, fminf(1, volume + event.direction * 0.04f));
                status = AudioObjectSetPropertyData(target, &a, 0, NULL, sizeof(volume), &volume);
                if (element == 0) break;
            }
        }
    }
    if (event.clicked) {
        UInt32 muted = 0; n = sizeof(muted);
        a = addr(kAudioDevicePropertyMute, kAudioObjectPropertyScopeOutput, 0);
        if (!AudioObjectGetPropertyData(target, &a, 0, NULL, &n, &muted)) {
            muted = !muted;
            status = AudioObjectSetPropertyData(target, &a, 0, NULL, sizeof(muted), &muted);
        }
    }
    if (status) fprintf(stderr, "Dial control on output %u: %d\n", target, status);
    else [volumeToast request:target];
}
static void hidReport(void *context, IOReturn result, void *sender, IOHIDReportType type, uint32_t reportID, uint8_t *report, CFIndex length) {
    (void)sender; (void)type;
    DialState *state = context;
    if (!state->control) {
        printf("HID result=0x%08x id=%u length=%ld:", result, reportID, length);
        for (CFIndex i = 0; i < length; ++i) printf(" %02x", report[i]);
        puts(""); fflush(stdout);
    }
    if (result || reportID != 0 || length != 16) return;
    ++state->reports;
    XonarDialEvent event = xonarDecode(&state->dial, report, (size_t)length);
    if (!state->control) return;
    state->pendingSteps += event.direction;
    state->pendingClick ^= event.clicked;
}
static void flushDial(CFRunLoopTimerRef timer, void *context) {
    (void)timer;
    DialState *state = context;
    XonarDialEvent event = {.direction=state->pendingSteps, .clicked=state->pendingClick};
    state->pendingSteps = 0; state->pendingClick = NO;
    applyDial(event);
    syncLED(state);
    // Device identity comes from the USB location, never from a generic name.
    syncHeadphoneGain(state->audio);
}
static void hidRemoved(void *context, IOReturn result, void *sender, IOHIDDeviceRef device) {
    (void)context; (void)result; (void)sender; (void)device;
    puts("Xonar disconnected; exiting for reconnect restart."); fflush(stdout);
    if (NSApp) [NSApp terminate:nil];
    CFRunLoopStop(CFRunLoopGetCurrent());
}
static void monitorHID(io_service_t usb, BOOL control) {
    if (control) {
        [NSApplication sharedApplication];
        [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
        volumeToast=[XonarVolumeToast new];
    }
    // One controller per user; never double-apply a dial step.
    NSString *lockPath = [NSHomeDirectory() stringByAppendingPathComponent:@"Library/Caches/local.xonar-u1.controls.lock"];
    int lock = open(lockPath.fileSystemRepresentation, O_CREAT | O_RDWR | O_NOFOLLOW, 0600);
    if (lock < 0 || flock(lock, LOCK_EX | LOCK_NB)) { fprintf(stderr, "Another Xonar HID monitor/controller is running, or lock unavailable.\n"); exit(1); }
    if(control)fprintf(stderr,"Xonar controls pid %d: U1 extra gain configured %.0f dB\n",getpid(),headphoneDecibels());
    DialState state = {.dial={.position=-1}, .control=control, .audio=control ? findAudio(usb,kAudioObjectPropertyScopeOutput,NO) : 0, .ledMuted=-1};
    IOHIDManagerRef manager = IOHIDManagerCreate(kCFAllocatorDefault, 0);
    NSDictionary *match = @{@kIOHIDVendorIDKey: @(number(usb, CFSTR("idVendor"))), @kIOHIDProductIDKey: @(number(usb, CFSTR("idProduct"))), @kIOHIDLocationIDKey: @(number(usb, CFSTR("locationID")))};
    IOHIDManagerSetDeviceMatching(manager, (__bridge CFDictionaryRef)match);
    IOHIDManagerRegisterInputReportCallback(manager, hidReport, &state);
    IOHIDManagerRegisterDeviceRemovalCallback(manager, hidRemoved, NULL);
    IOHIDManagerScheduleWithRunLoop(manager, CFRunLoopGetCurrent(), kCFRunLoopDefaultMode);
    CFRunLoopTimerContext timerContext = {.info=&state};
    CFRunLoopTimerRef timer = CFRunLoopTimerCreate(kCFAllocatorDefault, CFAbsoluteTimeGetCurrent()+0.01, 0.01, 0, 0, flushDial, &timerContext);
    CFRunLoopAddTimer(CFRunLoopGetCurrent(), timer, kCFRunLoopDefaultMode);
    IOReturn result = IOHIDManagerOpen(manager, kIOHIDOptionsTypeNone);
    printf("HID open: 0x%08x\n", result); fflush(stdout);
    check(result, "open Xonar HID");
    CFSetRef devices = IOHIDManagerCopyDevices(manager);
    CFIndex count = devices ? CFSetGetCount(devices) : 0;
    printf("HID devices: %ld.\n", count); fflush(stdout);
    if (count != 1) { fprintf(stderr, "Expected exactly one Xonar HID device.\n"); exit(1); }
    IOHIDDeviceRef device; CFSetGetValues(devices, (const void **)&device);
    // Linux hidraw includes an extra leading report-ID byte; IOHIDSetReport
    // takes the ID separately. Actual payload is exactly 16 bytes.
    uint8_t configuration[16] = {0x02, 0x01, 0x8c};
    check(IOHIDDeviceSetReport(device, kIOHIDReportTypeOutput, 0, configuration, sizeof(configuration)), "enable Xonar dial interrupts");
    state.hid=device;
    syncLED(&state);
    puts(control ? "Xonar dial active: current default output +/-1 dB (scalar fallback), click toggles mute." : "Dial interrupts enabled; rotate/click now (60-second monitor)."); fflush(stdout);
    if (devices) CFRelease(devices);
    if (control) [NSApp run];
    else CFRunLoopRunInMode(kCFRunLoopDefaultMode, 60, false);
    printf("Received %u Xonar reports.\n", state.reports);
    dispatch_async(headphoneQueue(),^{stopHeadphoneGain();});
    IOHIDManagerClose(manager, 0);
    CFRunLoopTimerInvalidate(timer); CFRelease(timer);
    IOHIDManagerUnscheduleFromRunLoop(manager, CFRunLoopGetCurrent(), kCFRunLoopDefaultMode);
    CFRelease(manager);
    close(lock);
}
static void digital(io_service_t s, BOOL enabled) {
    IOUSBDeviceInterface **dev = usbInterface(s);
    IOReturn result = (*dev)->USBDeviceOpen(dev);
    if (result) { (*dev)->Release(dev); check(result, "USB open (no force/seize attempted)"); }
    // Documented by the Linux ALSA Xonar U1 quirk: vendor/other OUT,
    // request 8, value 50, index 0; baseline 0x05, S/PDIF bit 0x02.
    uint8_t status = enabled ? 0x07 : 0x05;
    IOUSBDevRequest request = { .bmRequestType = 0x43, .bRequest = 8, .wValue = 50, .wIndex = 0, .wLength = 1, .pData = &status };
    result = (*dev)->DeviceRequest(dev, &request);
    (*dev)->USBDeviceClose(dev); (*dev)->Release(dev);
    check(result, "Xonar digital output request");
    printf("S/PDIF %s: USB command accepted; physical output not measured.\n", enabled ? "enabled" : "disabled");
}
typedef struct { double phase; double rate; BOOL audible; atomic_uint callbacks; atomic_uint frames; } RenderState;
static OSStatus render(void *context, AudioUnitRenderActionFlags *flags, const AudioTimeStamp *time, UInt32 bus, UInt32 frames, AudioBufferList *data) {
    (void)flags; (void)time; (void)bus;
    RenderState *s = context;
    for (UInt32 f = 0; f < frames; ++f) {
        float sample = s->audible ? (float)(0.015 * sin(s->phase)) : 0;
        s->phase += 2 * M_PI * 440 / s->rate; if (s->phase > 2 * M_PI) s->phase -= 2 * M_PI;
        for (UInt32 b = 0; b < data->mNumberBuffers; ++b) {
            AudioBuffer *buffer = &data->mBuffers[b];
            if (buffer->mData) for (UInt32 c = 0; c < buffer->mNumberChannels; ++c)
                ((float *)buffer->mData)[f * buffer->mNumberChannels + c] = sample;
        }
    }
    atomic_fetch_add_explicit(&s->callbacks, 1, memory_order_relaxed);
    atomic_fetch_add_explicit(&s->frames, frames, memory_order_relaxed);
    return noErr;
}
static void probe(AudioDeviceID device, BOOL audible) {
    AudioComponentDescription desc = { kAudioUnitType_Output, kAudioUnitSubType_HALOutput, kAudioUnitManufacturer_Apple, 0, 0 };
    AudioComponent component = AudioComponentFindNext(NULL, &desc);
    if (!component) { fprintf(stderr, "HAL output component missing.\n"); exit(1); }
    AudioUnit unit = NULL; check(AudioComponentInstanceNew(component, &unit), "create HAL output");
    check(AudioUnitSetProperty(unit, kAudioOutputUnitProperty_CurrentDevice, kAudioUnitScope_Global, 0, &device, sizeof(device)), "bind Xonar output");
    Float64 rate = 0; UInt32 n = sizeof(rate);
    AudioObjectPropertyAddress a = addr(kAudioDevicePropertyNominalSampleRate, kAudioObjectPropertyScopeGlobal, 0);
    check(AudioObjectGetPropertyData(device, &a, 0, NULL, &n, &rate), "read sample rate");
    AudioStreamBasicDescription format = { .mSampleRate=rate, .mFormatID=kAudioFormatLinearPCM, .mFormatFlags=kAudioFormatFlagsNativeFloatPacked, .mBytesPerPacket=8, .mFramesPerPacket=1, .mBytesPerFrame=8, .mChannelsPerFrame=2, .mBitsPerChannel=32 };
    check(AudioUnitSetProperty(unit, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Input, 0, &format, sizeof(format)), "set stereo float client format");
    RenderState state = { .rate=rate, .audible=audible };
    atomic_init(&state.callbacks, 0); atomic_init(&state.frames, 0);
    AURenderCallbackStruct cb = {render, &state};
    check(AudioUnitSetProperty(unit, kAudioUnitProperty_SetRenderCallback, kAudioUnitScope_Input, 0, &cb, sizeof(cb)), "set callback");
    check(AudioUnitInitialize(unit), "initialize output");
    check(AudioOutputUnitStart(unit), "start Xonar stream");
    [NSThread sleepForTimeInterval:2.0];
    check(AudioOutputUnitStop(unit), "stop stream");
    check(AudioUnitUninitialize(unit), "uninitialize output"); check(AudioComponentInstanceDispose(unit), "dispose output");
    unsigned count = atomic_load(&state.callbacks), frames = atomic_load(&state.frames);
    printf("%s stream: %.0f Hz, %u callbacks, %u frames.\n", audible ? "440 Hz (-36.5 dBFS)" : "Silent", rate, count, frames);
    if (!count || !frames) { fprintf(stderr, "No render callbacks: playback is not verified.\n"); exit(1); }
    puts("Core Audio rendering verified. Audible/analog output still requires a listening or loopback test.");
}
static void usage(void) {
    puts("Xonar U1 macOS companion (uses Apple's USB audio driver)\n"
         "  xonar status             USB descriptors and Core Audio devices\n"
         "  xonar probe              2-second silent render test on Xonar only\n"
         "  xonar tone               2-second quiet 440 Hz listening test\n"
         "  xonar use-output         Make Xonar the default playback device\n"
         "  xonar use-input          Make Xonar the default recording device\n"
         "  xonar mic-boost [on|off]   Inspect/set extra hardware mic gain (1743)\n"
         "  xonar mic-status          Check the optional virtual input\n"
         "  xonar use-mic            Select installed Xonar U1 Mic as input\n"
         "  xonar mic-authorize      Ask for microphone access for the optional bridge\n"
         "  xonar mic-service        Run the on-demand microphone bridge\n"
         "  xonar input-status       Read microphone/line input controls\n"
         "  xonar input-meter [1..60] Measure input peaks (default 10s, no file)\n"
         "  xonar input-volume 0..100  Set input gain without changing playback\n"
         "  xonar input-mute on|off  Set input mute only\n"
         "  xonar input-source mic|line|spdif  Select the U1 input source\n"
         "  xonar volume 0..100      Set and verify output volume\n"
         "  xonar mute on|off        Set and verify output mute\n"
         "  xonar hid-monitor        Log dial/button HID reports for 60 seconds\n"
         "  xonar controls           Enable dial volume and click mute until stopped\n"
         "  xonar headphone-gain -60..0  U1 extra attenuation (0 disables; try -24 dB)\n"
         "  xonar toast-preview      Show current output status without changing audio\n"
         "  xonar digital on|off     Experimental Xonar S/PDIF switch");
}
int main(int argc, const char **argv) { @autoreleasepool {
    if (argc == 2 && (!strcmp(argv[1], "--help") || !strcmp(argv[1], "help"))) { usage(); return 0; }
    if (argc < 2) { usage(); return 2; }
    NSString *command = @(argv[1]);
    if ([command isEqual:@"toast-preview"] && (argc==2 || argc==3)) {
        AudioDeviceID target=0; UInt32 n=sizeof(target);
        AudioObjectPropertyAddress a=addr(kAudioHardwarePropertyDefaultOutputDevice,kAudioObjectPropertyScopeGlobal,0);
        check(AudioObjectGetPropertyData(kAudioObjectSystemObject,&a,0,NULL,&n,&target),"preview output");
        [NSApplication sharedApplication]; [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
        volumeToast=[XonarVolumeToast new]; [volumeToast request:target];
        [NSTimer scheduledTimerWithTimeInterval:0.1 repeats:NO block:^(NSTimer *timer) {
            (void)timer; printf("Toast window: %ld visible=%d\n",(long)volumeToast.panel.windowNumber,volumeToast.panel.visible); fflush(stdout);
            if (argc==3) {
                NSView *view=volumeToast.panel.contentView;
                NSBitmapImageRep *bitmap=[view bitmapImageRepForCachingDisplayInRect:view.bounds];
                [view cacheDisplayInRect:view.bounds toBitmapImageRep:bitmap];
                [[bitmap representationUsingType:NSBitmapImageFileTypePNG properties:@{}] writeToFile:@(argv[2]) atomically:YES];
            }
        }];
        [NSTimer scheduledTimerWithTimeInterval:3 repeats:NO block:^(NSTimer *timer) { (void)timer; [NSApp terminate:nil]; }];
        [NSApp run]; return 0;
    }
    if([command isEqual:@"headphone-gain"] && argc==3) {
        char *end=NULL;double db=strtod(argv[2],&end);
        if(end==argv[2] || *end || !isfinite(db) || db>0 || db< -60){fprintf(stderr,"Headphone gain must be -60..0 dB.\n");return 2;}
        [headphonePreferences() setFloat:(float)db forKey:@"HeadphoneGainDB"];
        [headphonePreferences() synchronize];
        printf("U1 extra gain: %.1f dB. 0 disables processing.\n",db);return 0;
    }
    if([@[@"mic-boost",@"mic-status",@"mic-service",@"mic-authorize",@"use-mic"] containsObject:command])
        return micCommand(command,argc,argv);
    NSSet *inputCommands=[NSSet setWithArray:@[@"input-status",@"input-meter",@"input-volume",@"input-mute",@"input-source"]];
    if([inputCommands containsObject:command]) {
        BOOL meter=[command isEqual:@"input-meter"];
        BOOL statusOnly=[command isEqual:@"input-status"] || meter;
        if(meter ? (argc!=2 && argc!=3) : argc!=(statusOnly ? 2 : 3)){usage();return 2;}
        unsigned meterSeconds=10;
        if(meter && argc==3) {
            char *end=NULL;long value=strtol(argv[2],&end,10);
            if(end==argv[2] || *end || value<1 || value>60){fprintf(stderr,"Input meter duration must be 1..60 seconds.\n");return 2;}
            meterSeconds=(unsigned)value;
        }
        double level=0;UInt32 source=0;
        if([command isEqual:@"input-volume"]) {
            char *end=NULL;level=strtod(argv[2],&end);
            if(end==argv[2] || *end || !isfinite(level) || level<0 || level>100){fprintf(stderr,"Input volume must be 0..100.\n");return 2;}
        } else if([command isEqual:@"input-mute"]) {
            if(strcmp(argv[2],"on") && strcmp(argv[2],"off")){usage();return 2;}
        } else if(!statusOnly) {
            source=!strcmp(argv[2],"mic") ? 1 : !strcmp(argv[2],"line") ? 2 : !strcmp(argv[2],"spdif") ? 3 : 0;
            if(!source){usage();return 2;}
        }
        io_service_t usb=findUSB();AudioDeviceID device=findAudio(usb,kAudioObjectPropertyScopeInput,NO);IOObjectRelease(usb);
        if(!device){fprintf(stderr,"No matching U1 input device.\n");return 1;}
        if([command isEqual:@"input-meter"])inputMeter(device,meterSeconds);
        else if(statusOnly)inputStatus(device);
        else if([command isEqual:@"input-volume"])inputVolume(device,(Float32)(level/100));
        else if([command isEqual:@"input-mute"])inputMute(device,!strcmp(argv[2],"on"));
        else inputSource(device,source);
        return 0;
    }
    BOOL isDigital = [command isEqual:@"digital"];
    BOOL isMute = [command isEqual:@"mute"], isVolume = [command isEqual:@"volume"];
    NSSet *commands = [NSSet setWithArray:@[@"status", @"probe", @"tone", @"use-output", @"use-input", @"digital", @"volume", @"mute", @"hid-monitor", @"controls"]];
    if (![commands containsObject:command] || ((isDigital || isMute) ? (argc != 3 || (strcmp(argv[2], "on") && strcmp(argv[2], "off"))) : argc != (isVolume ? 3 : 2))) { usage(); return 2; }
    double volume = 0;
    if (isVolume) {
        char *end = NULL; volume = strtod(argv[2], &end);
        if (end == argv[2] || *end || !isfinite(volume) || volume < 0 || volume > 100) { fprintf(stderr, "Volume must be a number from 0 to 100.\n"); return 2; }
    }
    io_service_t usb = findUSB();
    if ([command isEqual:@"status"]) describe(usb);
    else if ([command isEqual:@"hid-monitor"] || [command isEqual:@"controls"]) monitorHID(usb, [command isEqual:@"controls"]);
    else if (isDigital) digital(usb, !strcmp(argv[2], "on"));
    else {
        BOOL input = [command isEqual:@"use-input"];
        AudioDeviceID device = findAudio(usb, input ? kAudioObjectPropertyScopeInput : kAudioObjectPropertyScopeOutput, NO);
        if (!device) { fprintf(stderr, "No matching Xonar Core Audio device. Run xonar status.\n"); IOObjectRelease(usb); return 1; }
        if (isVolume) setVolume(device, (Float32)(volume / 100.0));
        else if (isMute) setMute(device, !strcmp(argv[2], "on"));
        else if ([command isEqual:@"probe"] || [command isEqual:@"tone"]) probe(device, [command isEqual:@"tone"]);
        else {
            AudioObjectPropertyAddress a = addr(input ? kAudioHardwarePropertyDefaultInputDevice : kAudioHardwarePropertyDefaultOutputDevice, kAudioObjectPropertyScopeGlobal, 0);
            check(AudioObjectSetPropertyData(kAudioObjectSystemObject, &a, 0, NULL, sizeof(device), &device), "set default device");
            AudioDeviceID actual = 0; UInt32 n = sizeof(actual);
            check(AudioObjectGetPropertyData(kAudioObjectSystemObject, &a, 0, NULL, &n, &actual), "verify default device");
            if (actual != device) { fprintf(stderr, "Default device verification failed.\n"); return 1; }
            printf("Default %s: Xonar U1 (%u).\n", input ? "input" : "output", device);
        }
    }
    IOObjectRelease(usb); return 0;
} }
