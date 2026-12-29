#pragma once
#include "Core.h"
namespace af {
enum class NodeOp : uint8_t { Voronoi,Simplex,Curl,Gabor,Erode,Scratch,Brush,Add,Mix,Multiply,Patch };
struct NodeGraph {
    static constexpr uint8_t capacity=32, none=255;
    std::array<NodeOp,capacity> op{};
    std::array<uint8_t,capacity> left{},right{};
    std::array<uint16_t,capacity> period{};
    std::array<float,capacity> scale{},bias{};
    std::array<uint32_t,capacity> consumers{};
    uint32_t dirty{};uint8_t size{};
    uint8_t add(NodeOp kind,int frequency,float gain=1,float offset=0,uint8_t a=none,uint8_t b=none);
    bool set(uint8_t node,float gain,float offset);
    void invalidate(uint8_t node);
    void clear(){dirty=0;}
    bool valid()const;
};
}
