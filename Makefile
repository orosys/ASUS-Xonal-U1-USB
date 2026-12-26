CC = xcrun clang
CFLAGS = -O2 -Wall -Wextra -Werror -fobjc-arc -std=gnu11 -mmacosx-version-min=14.0
FRAMEWORKS = -framework Foundation -framework AppKit -framework CoreAudio -framework AudioUnit -framework AudioToolbox -framework IOKit -framework AVFoundation

APP_SOURCES = Sources/xonar.m Sources/InputControls.h Sources/MicBridge.h Sources/MicDSP.h Sources/MicDevice.h Sources/dial.h Sources/VolumeSteps.h Sources/HeadphoneGain.h Sources/Info.plist Sources/VolumeToast.h

.PHONY: all clean check check-routing check-toast check-headphone-gain
all: build/xonar
build/xonar: $(APP_SOURCES)
	mkdir -p build
	$(CC) $(CFLAGS) $< $(FRAMEWORKS) -Wl,-sectcreate,__TEXT,__info_plist,Sources/Info.plist -o $@
build/test-dial: tests/dial.c Sources/dial.h
	mkdir -p build
	$(CC) -std=c11 -Wall -Wextra -Werror tests/dial.c -o $@
build/test-volume-steps: tests/volume-steps.c Sources/VolumeSteps.h
	mkdir -p build
	$(CC) -std=c11 -Wall -Wextra -Werror $< -o $@
check: check-mic build/xonar build/test-dial build/test-volume-steps
	./build/test-dial
	./build/test-volume-steps
	./build/xonar --help
	./build/xonar status
	./build/xonar probe
clean:
	rm -f build/xonar build/xonar-universal build/test-dial build/test-volume-steps build/test-mic-driver build/test-mic-dsp build/test-headphone-gain build/test-routing build/test-toast build/jack-probe
	rm -rf build/XonarU1Mic.driver
build/test-routing: tests/routing.m $(APP_SOURCES)
	mkdir -p build
	$(CC) $(CFLAGS) tests/routing.m $(FRAMEWORKS) -o $@
check-routing: build/test-routing
	python3 scripts/check-routing.py
build/test-toast: tests/toast.m $(APP_SOURCES)
	mkdir -p build
	$(CC) $(CFLAGS) tests/toast.m $(FRAMEWORKS) -o $@
check-toast: build/test-toast
	mkdir -p diagnostics
	./build/test-toast
build/jack-probe: tests/jack-probe.m $(APP_SOURCES)
	mkdir -p build
	$(CC) $(CFLAGS) tests/jack-probe.m $(FRAMEWORKS) -o $@
build/test-headphone-gain: tests/headphone-gain.m $(APP_SOURCES)
	mkdir -p build
	$(CC) $(CFLAGS) $< $(FRAMEWORKS) -o $@
check-headphone-gain: build/test-headphone-gain
	./build/test-headphone-gain

MIC_BUNDLE = build/XonarU1Mic.driver
MIC_FLAGS = -std=c11 -O2 -Wall -Wextra -Werror -Wno-unused-parameter -mmacosx-version-min=14.0 -framework CoreAudio -framework CoreFoundation
.PHONY: mic-driver
mic-driver: $(MIC_BUNDLE)/Contents/MacOS/XonarU1Mic
$(MIC_BUNDLE)/Contents/MacOS/XonarU1Mic: Sources/MicDriver.c Sources/MicDriver.plist Sources/MicDevice.h
	mkdir -p $(MIC_BUNDLE)/Contents/MacOS
	cp Sources/MicDriver.plist $(MIC_BUNDLE)/Contents/Info.plist
	$(CC) $(MIC_FLAGS) -arch arm64 -arch x86_64 -bundle $< -o $@
	codesign --force --sign - $(MIC_BUNDLE)
build/test-mic-driver: tests/mic-driver.c Sources/MicDriver.c Sources/MicDevice.h
	mkdir -p build
	$(CC) $(MIC_FLAGS) $< -o $@

build/test-mic-dsp: tests/mic-dsp.m $(APP_SOURCES)
	mkdir -p build
	$(CC) $(CFLAGS) $< $(FRAMEWORKS) -o $@
.PHONY: check-mic mac-package
check-mic: build/test-mic-driver build/test-mic-dsp
	./build/test-mic-driver
	./build/test-mic-dsp
build/xonar-universal: $(APP_SOURCES)
	mkdir -p build
	$(CC) $(CFLAGS) -arch arm64 -arch x86_64 $< $(FRAMEWORKS) -Wl,-sectcreate,__TEXT,__info_plist,Sources/Info.plist -o $@
	codesign --force --sign - --identifier local.xonar-u1.controls $@
mac-package: build/xonar-universal mic-driver check-mic
	python3 scripts/package-releases.py --platform mac
