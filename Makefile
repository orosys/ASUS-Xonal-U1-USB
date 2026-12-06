CC = xcrun clang
CFLAGS = -O2 -Wall -Wextra -Werror -fobjc-arc -std=gnu11 -mmacosx-version-min=14.0
FRAMEWORKS = -framework Foundation -framework AppKit -framework CoreAudio -framework AudioUnit -framework AudioToolbox -framework IOKit

.PHONY: all clean check check-routing check-toast check-headphone-gain
all: build/xonar
build/xonar: Sources/xonar.m Sources/dial.h Sources/VolumeSteps.h Sources/HeadphoneGain.h Sources/Info.plist Sources/VolumeToast.h
	mkdir -p build
	$(CC) $(CFLAGS) $< $(FRAMEWORKS) -Wl,-sectcreate,__TEXT,__info_plist,Sources/Info.plist -o $@
build/test-dial: tests/dial.c Sources/dial.h
	mkdir -p build
	$(CC) -std=c11 -Wall -Wextra -Werror tests/dial.c -o $@
build/test-volume-steps: tests/volume-steps.c Sources/VolumeSteps.h
	mkdir -p build
	$(CC) -std=c11 -Wall -Wextra -Werror $< -o $@
check: build/xonar build/test-dial build/test-volume-steps
	./build/test-dial
	./build/test-volume-steps
	./build/xonar --help
	./build/xonar status
	./build/xonar probe
clean:
	rm -f build/xonar
build/test-routing: tests/routing.m Sources/xonar.m Sources/dial.h Sources/VolumeSteps.h Sources/HeadphoneGain.h Sources/Info.plist Sources/VolumeToast.h
	mkdir -p build
	$(CC) $(CFLAGS) tests/routing.m $(FRAMEWORKS) -o $@
check-routing: build/test-routing
	python3 scripts/check-routing.py
build/test-toast: tests/toast.m Sources/xonar.m Sources/dial.h Sources/VolumeSteps.h Sources/HeadphoneGain.h Sources/Info.plist Sources/VolumeToast.h
	mkdir -p build
	$(CC) $(CFLAGS) tests/toast.m $(FRAMEWORKS) -o $@
check-toast: build/test-toast
	mkdir -p diagnostics
	./build/test-toast
build/jack-probe: tests/jack-probe.m Sources/xonar.m Sources/dial.h Sources/VolumeSteps.h Sources/HeadphoneGain.h Sources/Info.plist Sources/VolumeToast.h
	mkdir -p build
	$(CC) $(CFLAGS) tests/jack-probe.m $(FRAMEWORKS) -o $@
build/test-headphone-gain: tests/headphone-gain.m Sources/xonar.m Sources/HeadphoneGain.h Sources/VolumeSteps.h Sources/VolumeToast.h
	mkdir -p build
	$(CC) $(CFLAGS) $< $(FRAMEWORKS) -o $@
check-headphone-gain: build/test-headphone-gain
	./build/test-headphone-gain
