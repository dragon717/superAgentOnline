#pragma once
#include "../../../../Plugins/AetherForge/CoreLib/include/af/Coat.h"

namespace ain::afedit {
inline constexpr af::garment::Coat travelCoats[2]={
    {.145,.102,.104,.426,.448,.102,.311,.010,.282,.269,.006,.176,0.,.038},
    {.131,.098,.114,.269,.361,.099,.039,.0115,.197,.262,.005,.133,.73,0.}
};
inline constexpr af::garment::LimbFit travelLimbs[2]={
    {.061,.0512,.0285,.084,.055,.038,.866},
    {.054,.0458,.026,.078,.052,.037,.881}
};
static_assert(travelCoats[0].valid() && travelCoats[1].valid());
static_assert(travelLimbs[0].valid() && travelLimbs[1].valid());
} // namespace ain::afedit
