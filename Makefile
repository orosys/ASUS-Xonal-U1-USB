CC = xcrun clang
CFLAGS = -O2 -Wall -Wextra -Werror -fobjc-arc -std=gnu11 -mmacosx-version-min=14.0
FRAMEWORKS = -framework Foundation -framework AppKit -framework CoreAudio -framework AudioUnit -framework AudioToolbox -framework IOKit

.PHONY: all clean check check-routing check-toast
all: build/xonar
build/xonar: Sources/xonar.m Sources/dial.h Sources/VolumeToast.h
	mkdir -p build
	$(CC) $(CFLAGS) $< $(FRAMEWORKS) -o $@
build/test-dial: tests/dial.c Sources/dial.h
	mkdir -p build
	$(CC) -std=c11 -Wall -Wextra -Werror tests/dial.c -o $@
check: build/xonar build/test-dial
	./build/test-dial
	./build/xonar --help
	./build/xonar status
	./build/xonar probe
clean:
	rm -f build/xonar
build/test-routing: tests/routing.m Sources/xonar.m Sources/dial.h Sources/VolumeToast.h
	mkdir -p build
	$(CC) $(CFLAGS) tests/routing.m $(FRAMEWORKS) -o $@
check-routing: build/test-routing
	python3 scripts/check-routing.py
build/test-toast: tests/toast.m Sources/xonar.m Sources/dial.h Sources/VolumeToast.h
	mkdir -p build
	$(CC) $(CFLAGS) tests/toast.m $(FRAMEWORKS) -o $@
check-toast: build/test-toast
	mkdir -p diagnostics
	./build/test-toast
build/jack-probe: tests/jack-probe.m Sources/xonar.m Sources/dial.h Sources/VolumeToast.h
	mkdir -p build
	$(CC) $(CFLAGS) tests/jack-probe.m $(FRAMEWORKS) -o $@
