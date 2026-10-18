// SPDX-License-Identifier: GPL-3.0-or-later
// xonard protocol, Copyright 2012-2013 Alessandro Pignotti. Windows port 2026.
#pragma once
#include <array>
#include <cstdint>
#include "../../Sources/dial.h"
inline std::array<std::uint8_t,17> makeOutputReport(std::uint8_t command,std::uint8_t length,std::uint8_t value,std::uint8_t period=0) {
    std::array<std::uint8_t,17> report{};
    report[1]=command;report[2]=length;report[3]=value;report[4]=period;
    return report;
}
inline XonarDialEvent decodeWindowsReport(XonarDial& state,const std::uint8_t* report,std::size_t length) {
    if(length!=17 || report[0]!=0)return {0,false};
    return xonarDecode(&state,report+1,16);
}
