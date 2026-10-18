// SPDX-License-Identifier: GPL-3.0-or-later
#include "../src/protocol.hpp"
#include <cassert>
#include <iostream>
int main() {
    auto normal=makeOutputReport(2,1,0x8c);
    assert(normal[0]==0 && normal[1]==2 && normal[2]==1 && normal[3]==0x8c);
    for(std::size_t i=4;i<normal.size();++i)assert(normal[i]==0);
    auto blueOff=makeOutputReport(0x13,2,0,100),redOn=makeOutputReport(0x11,2,101,100),muted=makeOutputReport(2,1,0x9e);
    assert(blueOff[1]==0x13 && blueOff[3]==0 && blueOff[4]==100);
    assert(redOn[1]==0x11 && redOn[3]>redOn[4]);
    assert((muted[3]&0x80) && (muted[3]&0x1e)==0x1e);
    XonarDial dial{-1,false};std::array<std::uint8_t,17> input{};
    assert(decodeWindowsReport(dial,input.data(),input.size()).direction==0);
    for(auto phase:{1,3,2,0}){input[7]=static_cast<std::uint8_t>(phase);assert(decodeWindowsReport(dial,input.data(),input.size()).direction==1);}
    for(auto phase:{2,3,1,0}){input[7]=static_cast<std::uint8_t>(phase);assert(decodeWindowsReport(dial,input.data(),input.size()).direction==-1);}
    input[7]=4;assert(decodeWindowsReport(dial,input.data(),input.size()).clicked);
    assert(!decodeWindowsReport(dial,input.data(),input.size()).clicked);
    input[7]=0;assert(!decodeWindowsReport(dial,input.data(),input.size()).clicked);
    input[0]=1;assert(decodeWindowsReport(dial,input.data(),input.size()).direction==0);
    input[0]=0;assert(!decodeWindowsReport(dial,input.data(),16).clicked);
    std::cout<<"Windows HID framing, both rotation directions, click/hold/release, LED packets and malformed input passed.\n";
}
