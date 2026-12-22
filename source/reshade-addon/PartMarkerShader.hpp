#pragma once
#include "target_dither_bypass.hpp"
#include <array>
#include <regex>
#include <stdexcept>
#include <string>

namespace wuwa_part_marker {
inline std::string marker_shader(const std::string& original){
    const auto opaque=wuwa_tfr::PatchAllVerifiedFadePrimitiveInstancesPreFadeOperand(original);
    if(!opaque.success)throw std::runtime_error("Marker requires a verified fade shader");
    // Preserve every original output except RGB of SV_Target0; no layout or depth changes.
    const std::regex signature(R"(!\{i32 0, !"SV_Target", i8 9, i8 16, [^\r\n]*i32 0, i8 0, ![0-9]+\})");
    if(!std::regex_search(original,signature))throw std::runtime_error("Target zero signature unproven");
    auto patched=opaque.llvm_ir;
    const std::array<const char*,3> values{"4.000000e+00","0.000000e+00","4.000000e+00"};
    for(unsigned channel=0;channel<3;++channel){
        const std::regex store("(@dx\\.op\\.storeOutput\\.f32\\(i32 5, i32 0, i32 0, i8 "+std::to_string(channel)+", float )([^\\)\\r\\n]+)(\\))");
        if(std::distance(std::sregex_iterator(patched.begin(),patched.end(),store),std::sregex_iterator())!=1)
            throw std::runtime_error("Target zero channel is not uniquely stored");
        std::smatch match;std::regex_search(patched,match,store);
        patched.replace(static_cast<size_t>(match.position(2)),static_cast<size_t>(match.length(2)),values[channel]);
    }
    return patched;
}
}
