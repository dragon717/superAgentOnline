#pragma once
#include <array>
#include "Form.h"

namespace ain::afedit {
struct ResidentCard {
    const char *id, *name, *pattern, *style;
    struct { const char *skin, *hair, *iris, *cloth, *edge, *lip, *shirt; } swatch;
    struct {
    double height{};
    double span{};
    double neck{};
    double hand{};
    double armZ{};
    double elbow{};
    double wrist{};
    double ankle{};
    double knee{};
    double thigh{};
    std::array<double, 2> ribs{};
    std::array<double, 2> waist{};
    std::array<double, 2> hip{};
    std::array<double, 2> calf{};
    double shoulders{};
    double pelvisHeight{};
    double kneeHeight{};
    std::array<double, 2> upperArm{};
    std::array<double, 2> forearm{};
    } fit;
    struct {
        std::array<std::array<double, 3>, 16> profile{};
        std::array<double, 2> mark{};
    double length{};
    double upper{};
    double breadth{};
    double depth{};
    double eyeSpacing{};
    double eyeWidth{};
    double eyeHeight{};
    double tilt{};
    double iris{};
    double bridge{};
    double tip{};
    double alar{};
    double mouthZ{};
    double mouth{};
    double ear{};
    double neck{};
    double jaw{};
    double cheek{};
    std::array<double, 8> mandible{};
    std::array<double, 3> brow{};
    double density{};
    double square{};
    double rim{};
    double chin{};
    double lipVolume{};
    double corner{};
    double tipLift{};
    double ridge{};
    bool scar{};
    } face;
    std::array<double, count> detail{};
};

constexpr auto residentCards() {
    std::array<ResidentCard, 8> cards{};
    unsigned i = 0;
#define AF_CARD(n,key,label,cut,hair) i=n; cards[i].id=key; cards[i].name=label; cards[i].pattern=cut; cards[i].style=hair;
#define AF_SWATCH(key,value) cards[i].swatch.key=value;
#define AF_FIT(key,...) cards[i].fit.key={__VA_ARGS__};
#define AF_FACE(key,...) cards[i].face.key={__VA_ARGS__};
#define AF_PROFILE(n,...) cards[i].face.profile[n]={__VA_ARGS__};
#define AF_DETAIL(key,value) cards[i].detail[int(Key::key)]=value;
#include "ResidentCards.inl"
#undef AF_CARD
#undef AF_SWATCH
#undef AF_FIT
#undef AF_FACE
#undef AF_PROFILE
#undef AF_DETAIL
    return cards;
}
inline constexpr auto residents = residentCards();
static_assert(residents[0].fit.height > 0 && residents[7].fit.height > 0);
}
