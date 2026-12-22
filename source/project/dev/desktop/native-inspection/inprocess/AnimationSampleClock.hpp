#pragma once
#include <Windows.h>
#include <cmath>
#include <cstdint>
#include <optional>

namespace wuwa_animation_clock {
struct Reading {int64_t counter{},frequency{};};
inline Reading read(){
    static const int64_t frequency=[](){LARGE_INTEGER f{};return QueryPerformanceFrequency(&f)?f.QuadPart:int64_t{};}();
    LARGE_INTEGER value{};return QueryPerformanceCounter(&value)?Reading{value.QuadPart,frequency}:Reading{};
}
inline std::optional<double> elapsed_ms(Reading previous,Reading current){
    if(previous.frequency<=0||current.frequency!=previous.frequency||previous.counter<0||current.counter<previous.counter)return {};
    const double delta=(static_cast<double>(current.counter)-static_cast<double>(previous.counter))*1000.0/current.frequency;
    if(!std::isfinite(delta)||delta<0)return {};return delta;
}
}
