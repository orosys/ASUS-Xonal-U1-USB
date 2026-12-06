// SPDX-License-Identifier: GPL-3.0-or-later
#include "../Sources/VolumeSteps.h"
#include <assert.h>
#include <stdio.h>
int main(void) {
    XonarVolumeSteps s={0};float actual=0;
    // A 2 dB DAC rounds a -1 dB write back to 0: the next turn must escape 100%.
    assert(xonarVolumeNext(&s,actual,-60,0,-1)==-1);
    xonarVolumeCommit(&s,0);
    assert(xonarVolumeNext(&s,actual,-60,0,-1)==-2);
    actual=-2;xonarVolumeCommit(&s,actual);
    assert(xonarVolumeNext(&s,actual,-60,0,-1)==-3);
    xonarVolumeCommit(&s,-2);
    assert(xonarVolumeNext(&s,-2,-60,0,-1)==-4);
    // External system slider changes and reversal after a clamped burst.
    assert(xonarVolumeNext(&s,-20,-60,0,1)==-19);
    xonarVolumeCommit(&s,-19);
    assert(xonarVolumeNext(&s,-19,-60,0,100)==0);
    xonarVolumeCommit(&s,0);
    assert(xonarVolumeNext(&s,0,-60,0,-1)==-1);
    s.valid=false;assert(xonarVolumeNext(&s,-INFINITY,-60,0,1)==-59);
    s.valid=false;assert(xonarVolumeNext(&s,INFINITY,-60,0,-1)==-1);
    puts("PASS: quantized maximum, accumulated slow steps, external changes, bounds, infinities");
}
