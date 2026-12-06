// SPDX-License-Identifier: GPL-3.0-or-later
#import <AppKit/AppKit.h>

// Main-thread-only, non-activating HUD. Reading the actual volume is deferred
// from the USB input callback so showing feedback cannot slow the dial down.
@interface XonarVolumeToast : NSObject
@property NSPanel *panel;
@property NSImageView *icon;
@property NSTextField *title;
@property NSTextField *device;
@property NSProgressIndicator *level;
@property NSTimer *hideTimer;
@property NSTimer *refreshTimer;
@property AudioDeviceID target;
@property NSUInteger generation;
- (void)request:(AudioDeviceID)target;
- (void)showVolume:(Float32)volume muted:(BOOL)muted name:(NSString *)name;
@end

@implementation XonarVolumeToast
- (instancetype)init {
    if ((self = [super init])) {
        _panel = [[NSPanel alloc] initWithContentRect:NSMakeRect(0,0,320,100)
            styleMask:NSWindowStyleMaskBorderless | NSWindowStyleMaskNonactivatingPanel
            backing:NSBackingStoreBuffered defer:NO];
        _panel.level = NSStatusWindowLevel;
        _panel.collectionBehavior = NSWindowCollectionBehaviorCanJoinAllSpaces | NSWindowCollectionBehaviorFullScreenAuxiliary | NSWindowCollectionBehaviorIgnoresCycle;
        _panel.opaque = NO; _panel.backgroundColor = NSColor.clearColor;
        _panel.hasShadow = YES; _panel.ignoresMouseEvents = YES;
        _panel.hidesOnDeactivate = NO;
        NSVisualEffectView *background = [[NSVisualEffectView alloc] initWithFrame:NSMakeRect(0,0,320,100)];
        background.material = NSVisualEffectMaterialHUDWindow;
        background.blendingMode = NSVisualEffectBlendingModeBehindWindow;
        background.state = NSVisualEffectStateActive;
        background.wantsLayer = YES; background.layer.cornerRadius = 20; background.layer.masksToBounds = YES;
        _panel.contentView = background;
        _icon = [[NSImageView alloc] initWithFrame:NSMakeRect(20,35,36,36)];
        _icon.contentTintColor = NSColor.labelColor;
        [background addSubview:_icon];
        _title = [NSTextField labelWithString:@""];
        _title.frame = NSMakeRect(72,61,228,23);
        _title.font = [NSFont systemFontOfSize:17 weight:NSFontWeightSemibold];
        [background addSubview:_title];
        _device = [NSTextField labelWithString:@""];
        _device.frame = NSMakeRect(72,37,228,19);
        _device.font = [NSFont systemFontOfSize:12];
        _device.textColor = NSColor.secondaryLabelColor;
        _device.lineBreakMode = NSLineBreakByTruncatingTail;
        [background addSubview:_device];
        _level = [[NSProgressIndicator alloc] initWithFrame:NSMakeRect(72,19,228,8)];
        _level.style = NSProgressIndicatorStyleBar; _level.indeterminate = NO;
        _level.minValue = 0; _level.maxValue = 1;
        [background addSubview:_level];
    }
    return self;
}
- (void)request:(AudioDeviceID)target {
    self.target = target;
    // Throttle to at most 25 updates/sec while retaining the latest output.
    if (self.refreshTimer.valid) return;
    __weak XonarVolumeToast *weakSelf = self;
    self.refreshTimer = [NSTimer scheduledTimerWithTimeInterval:0.04 repeats:NO block:^(NSTimer *timer) {
        (void)timer; [weakSelf showCurrentState];
    }];
}
- (void)showCurrentState {
    AudioObjectPropertyAddress a = addr(kAudioHardwareServiceDeviceProperty_VirtualMainVolume,kAudioObjectPropertyScopeOutput,0);
    Float32 volume = 0; UInt32 n = sizeof(volume);
    OSStatus status = AudioObjectGetPropertyData(self.target,&a,0,NULL,&n,&volume);
    if (status) {
        a.mSelector=kAudioDevicePropertyVolumeScalar; a.mElement=1; n=sizeof(volume);
        status=AudioObjectGetPropertyData(self.target,&a,0,NULL,&n,&volume);
    }
    if (status || !isfinite(volume)) return;
    UInt32 muted=0; n=sizeof(muted);
    a=addr(kAudioDevicePropertyMute,kAudioObjectPropertyScopeOutput,0);
    AudioObjectGetPropertyData(self.target,&a,0,NULL,&n,&muted);
    NSString *name=stringProperty(self.target,kAudioObjectPropertyName);
    if(atomic_load(&headphoneActiveDevice)==self.target)
        name=[name stringByAppendingFormat:@" · 이어폰 %+.0f dB",atomic_load(&headphoneAppliedDB)];
    [self showVolume:volume muted:muted name:name];
}
- (void)showVolume:(Float32)volume muted:(BOOL)muted name:(NSString *)name {
    volume=fmaxf(0,fminf(1,volume));
    self.title.stringValue = muted ? @"음소거" : [NSString stringWithFormat:@"볼륨  %d%%",(int)lroundf(volume*100)];
    self.device.stringValue = name;
    self.level.doubleValue = muted ? 0 : volume;
    NSString *symbol=muted ? @"speaker.slash.fill" : volume==0 ? @"speaker.fill" : volume<0.5 ? @"speaker.wave.1.fill" : @"speaker.wave.3.fill";
    self.icon.image = [[NSImage imageWithSystemSymbolName:symbol accessibilityDescription:muted ? @"음소거" : @"볼륨"] imageWithSymbolConfiguration:[NSImageSymbolConfiguration configurationWithPointSize:28 weight:NSFontWeightMedium]];
    // Show on the display containing the pointer, including external displays.
    NSScreen *screen=NSScreen.mainScreen;
    for (NSScreen *candidate in NSScreen.screens) if (NSPointInRect(NSEvent.mouseLocation,candidate.frame)) { screen=candidate; break; }
    NSRect visible=screen.visibleFrame;
    [self.panel setFrameOrigin:NSMakePoint(round(NSMidX(visible)-160),NSMinY(visible)+44)];
    ++self.generation;
    [self.hideTimer invalidate];
    self.panel.alphaValue=1;
    [self.panel orderFrontRegardless];
    [self.panel displayIfNeeded];
    __weak XonarVolumeToast *weakSelf=self;
    NSUInteger generation=self.generation;
    self.hideTimer=[NSTimer scheduledTimerWithTimeInterval:2.2 repeats:NO block:^(NSTimer *timer) {
        (void)timer;
        XonarVolumeToast *strongSelf=weakSelf;
        if (strongSelf.generation==generation) [strongSelf.panel orderOut:nil];
    }];
}
@end
static XonarVolumeToast *volumeToast;
