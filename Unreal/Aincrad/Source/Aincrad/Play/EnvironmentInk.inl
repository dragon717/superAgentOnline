// Atlas artwork shared by direct contact, the controller ray and desktop.
bool environmentFace(const ain::play::Pane& b,const ain::play::Interface& ui){
    using namespace ain::play;
    const int id=b.id;
    if(id==148){text(mapText(@"环境",@"環境",@"Env"),0,0,18,true,true);return true;}
    if(id==159 || id==160){
        const bool low=id==159;
        const bool active=ui.atCreek && ui.onLowBank==low;
        mapBox(-b.w*.5+3,-24,b.w-6,48,15,active?0x21816c:0x4e7776,active?.55:.24);
        text(low?mapText(@"低滩 · 仰视",@"低灘 · 仰視",@"Low bank"):
                 mapText(@"高岸 · 全景",@"高岸 · 全景",@"High bank"),0,0,18,true,true);
        return true;
    }
    if(ui.gmTab!=environmentTab || ArmWindows::layer(id)!=ArmWindows::GM)return false;
    if(id==164 || id==165){text(id==164?@"‹":@"›",0,-2,34,true,true);return true;}
    if(id==167){
        mapBox(-b.w*.5+3,-22,b.w-6,44,14,0x77b9d7,.18);
        text(mapText(@"轻量预设",@"輕量預設",@"Performance preset"),0,0,17,true,true);
        return true;
    }
    if(id==166){
        if(ui.environmentOpen()){
            text(mapText(@"视场角跟随头显 · 双眼原生投影",@"視場角跟隨頭顯 · 雙眼原生投影",@"Headset projection · native stereo"),0,0,17,true,true);
        }else if(ui.travelFailed){
            text(mapText(@"未找到安全落点，位置保持不变",@"未找到安全落點，位置保持不變",@"No clear footing. Position unchanged."),0,0,17);
        }else{
            NSString* status=ui.timing.shown.interval>0?[NSString stringWithFormat:@"%@  ·  %d ms",
                mapText(@"实时帧间隔",@"即時幀間隔",@"Frame interval"),ui.timing.shown.interval]:
                mapText(@"全局实时生效",@"全域即時生效",@"Live across the world");
            text(status,0,0,16,true,false,.80);
        }
        return true;
    }
    if(id==161 || id==162){
        mapBox(-b.w*.5+3,-24,b.w-6,48,15,id==161?0xc4893a:0xa9cbd2,id==161?.34:.12);
        text(id==161?mapText(@"应用水线光影",@"套用水線光影",@"Creek look"):
            mapText(@"原光影预设",@"原光影預設",@"Original preset"),0,0,18,true,true);
        return true;
    }
    if((id>=149 && id<=158) || id==163){
        NSString* titles[]={
            mapText(@"全局调色",@"全域調色",@"Color"),
            mapText(@"曝光与映射",@"曝光與映射",@"Exposure & film"),
            mapText(@"太阳与天空",@"太陽與天空",@"Sun & sky"),
            mapText(@"间接光与阴影",@"間接光與陰影",@"Light & shade"),
            mapText(@"雾与丁达尔光",@"霧與丁達爾光",@"Fog & shafts"),
            mapText(@"树冠调色",@"樹冠調色",@"Canopy color"),
            mapText(@"双面叶片",@"雙面葉片",@"Leaf surface"),
            mapText(@"环境风场",@"環境風場",@"Wind"),
            mapText(@"植被响应",@"植被響應",@"Plant motion"),
            mapText(@"取景与性能",@"取景與效能",@"View & budget")};
        const int item=id==163?ui.environmentPage:id-149;
        if(item<0 || item>=environmentPages)return false;
        if(id==163){
            text(mapText(@"‹  目录",@"‹  目錄",@"‹  All"),-157,0,16,false,true,.82);
            text(titles[item],18,0,19,true,true);
            text([NSString stringWithFormat:@"%d / %d",item+1,environmentPages],149,0,14,true,false,.76);
        }else{
            mapBox(-b.w*.5+3,-23,b.w-6,46,13,0x82abb3,.115);
            const int tint=item<2?0xffdb87:item<5?0x9dd7ff:item<7?0x9ae1b1:0xa7dcde;
            mapDot(-b.w*.5+23,0,3.5,tint);
            text(titles[item],-b.w*.5+39,0,english?17:18,false,true);
            text(@"›",b.w*.5-20,-1,24,true,false,.63);
        }
        return true;
    }
    if(!ui.environmentOpen())return false;
    if(id==126){
        text(mapText(@"全局 · 即时生效",@"全域 · 即時生效",@"Global · Live"),0,0,16,true,false,.78);return true;
    }
    if(id==102){text(mapText(@"恢复本页默认值",@"恢復本頁預設值",@"Reset this page"),0,0,17,true,true);return true;}
    if(id>=106 && id<=115){
        stroke(-10,0,10,0,2.7);if(id%2)stroke(0,-10,0,10,2.7);return true;
    }
    if(!worldRail(id))return false;
    const auto& spec=environmentRow(ui.environmentPage,id-121);
    NSString* titleText=[NSString stringWithUTF8String:english?spec.en:traditional?spec.tw:spec.cn];
    const double x=ui.settings.*(spec.range.member);
    NSString* readout=@"";
    switch(spec.unit){
        case EnvUnit::Percent:readout=[NSString stringWithFormat:@"%.0f%%",100.*x];break;
        case EnvUnit::Angle:readout=[NSString stringWithFormat:@"%.0f°",x];break;
        case EnvUnit::DecimalAngle:readout=[NSString stringWithFormat:@"%.1f°",x];break;
        case EnvUnit::Kelvin:readout=[NSString stringWithFormat:@"%.0f K",x];break;
        case EnvUnit::Ev:readout=[NSString stringWithFormat:@"%+.2f EV",x];break;
        case EnvUnit::Cm:readout=[NSString stringWithFormat:@"%.0f cm",x];break;
        case EnvUnit::Metre:readout=[NSString stringWithFormat:@"%.0f m",x];break;
        case EnvUnit::Mps:readout=[NSString stringWithFormat:@"%.1f m/s",x];break;
        case EnvUnit::Second:readout=[NSString stringWithFormat:@"%.1f s",x];break;
        case EnvUnit::Fps:readout=[NSString stringWithFormat:@"%.0f Hz",x];break;
        case EnvUnit::Fraction:readout=[NSString stringWithFormat:@"%.2f",x];break;
    }
    text(titleText,-b.rail.half,-11,english?16:18,false,true);
    text(readout,b.rail.half-30,-11,16,true,true);
    railFace(b.rail);return true;
}
