// SPDX-License-Identifier: GPL-3.0-or-later
#include "../Sources/dial.h"
#include <assert.h>
#include <stdio.h>
static XonarDialEvent sample(XonarDial *dial, uint8_t value) {
    uint8_t report[16] = {0}; report[6] = value;
    return xonarDecode(dial, report, sizeof(report));
}
int main(void) {
    XonarDial dial = {.position=-1};
    assert(sample(&dial, 0).direction == 0);
    const uint8_t clockwise[] = {1, 3, 2, 0};
    for (unsigned i=0; i<sizeof(clockwise); ++i) assert(sample(&dial, clockwise[i]).direction == 1);
    const uint8_t counterclockwise[] = {2, 3, 1, 0};
    for (unsigned i=0; i<sizeof(counterclockwise); ++i) assert(sample(&dial, counterclockwise[i]).direction == -1);
    assert(sample(&dial, 0).direction == 0); // identical state cannot repeat volume
    assert(sample(&dial, 3).direction == 0); // skipped/invalid phase cannot invent direction
    assert(sample(&dial, 7).clicked);
    assert(!sample(&dial, 7).clicked); // held button cannot toggle repeatedly
    assert(!sample(&dial, 3).clicked); // release cannot toggle
    assert(sample(&dial, 7).clicked);
    uint8_t shortReport[7] = {0};
    int position = dial.position;
    assert(!xonarDecode(&dial, shortReport, sizeof(shortReport)).clicked);
    assert(dial.position == position);
    puts("Dial decoding: both directions, duplicates, skipped phases, click/hold/release, short reports passed.");
}
