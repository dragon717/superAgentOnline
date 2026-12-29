#pragma once
#include <cstdint>
#include <string_view>
namespace af {
// Project policy, shared by native code, readers, tools and the UE bridge.
enum class AssetKind : uint8_t { Unknown=0, Character=1, Monster=2 };
constexpr bool allowed(AssetKind kind){
    return kind==AssetKind::Character||kind==AssetKind::Monster;
}
constexpr AssetKind classify(std::string_view name){
    return name=="character"?AssetKind::Character:name=="monster"?AssetKind::Monster:AssetKind::Unknown;
}
constexpr const char* label(AssetKind kind){
    return kind==AssetKind::Character?"character":kind==AssetKind::Monster?"monster":"unknown";
}
constexpr bool canApply(AssetKind target,AssetKind recipe){return allowed(target)&&target==recipe;}
}
