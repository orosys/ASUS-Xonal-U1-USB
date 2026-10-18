// SPDX-License-Identifier: GPL-3.0-or-later
// UI checks use synthetic display values and do not change actual audio settings.
#define main xonar_cli_main
#include "../Sources/xonar.m"
#undef main
#include <assert.h>
static void snapshot(XonarVolumeToast *toast, NSString *path) {
    NSView *view=toast.panel.contentView;
    NSBitmapImageRep *bitmap=[view bitmapImageRepForCachingDisplayInRect:view.bounds];
    [view cacheDisplayInRect:view.bounds toBitmapImageRep:bitmap];
    assert([[bitmap representationUsingType:NSBitmapImageFileTypePNG properties:@{}] writeToFile:path atomically:YES]);
}
int main(void) { @autoreleasepool {
    [NSApplication sharedApplication]; [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
    [NSApp finishLaunching];
    XonarVolumeToast *toast=[XonarVolumeToast new];
    [toast showVolume:0.51 muted:NO name:@"Audioengine 2+"];
    assert(toast.panel.visible && !toast.panel.keyWindow);
    assert([toast.title.stringValue isEqual:@"볼륨  51%"]);
    snapshot(toast,@"diagnostics/toast-volume.png");
    CFRunLoopRunInMode(kCFRunLoopDefaultMode,0.7,false);
    [toast showVolume:0.51 muted:YES name:@"Audioengine 2+"];
    assert([toast.title.stringValue isEqual:@"음소거"]);
    assert(toast.level.doubleValue==0);
    snapshot(toast,@"diagnostics/toast-muted.png");
    CFRunLoopRunInMode(kCFRunLoopDefaultMode,0.7,false);
    assert(toast.panel.visible); // first timer must not hide the newer update
    CFRunLoopRunInMode(kCFRunLoopDefaultMode,0.7,false);
    assert(toast.panel.visible); // remains visible beyond the previous 1.2-second timeout
    CFRunLoopRunInMode(kCFRunLoopDefaultMode,1.0,false);
    assert(!toast.panel.visible);
    puts("Toast: volume/mute content, non-activating window, update lifetime and auto-hide passed.");
    return 0;
} }
