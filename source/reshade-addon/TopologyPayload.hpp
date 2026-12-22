#pragma once
#include <Windows.h>
#include <compressapi.h>
#include <cstdint>
#include <cstring>
#include <span>
#include <stdexcept>
#include <vector>

namespace wuwa_topology {
inline std::vector<unsigned char> unpack_payload(std::span<const unsigned char> packed){
    if(packed.size()<16||std::memcmp(packed.data(),"WWTCMP01",8))throw std::runtime_error("Topology payload version");
    uint32_t size{},algorithm{};std::memcpy(&size,packed.data()+8,4);std::memcpy(&algorithm,packed.data()+12,4);
    if(!size||size>512*1024*1024||algorithm!=COMPRESS_ALGORITHM_XPRESS_HUFF)throw std::runtime_error("Topology payload dimensions");
    DECOMPRESSOR_HANDLE handle{};
    if(!CreateDecompressor(algorithm,nullptr,&handle))throw std::runtime_error("Topology decompressor creation");
    struct Close{DECOMPRESSOR_HANDLE value;~Close(){CloseDecompressor(value);}} close{handle};
    std::vector<unsigned char> bytes(size);SIZE_T written{};
    if(!Decompress(handle,packed.data()+16,packed.size()-16,bytes.data(),bytes.size(),&written)||written!=size)
        throw std::runtime_error("Topology payload decompression");
    return bytes;
}
}
