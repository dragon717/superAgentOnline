// Rectangular RGBA patch inside the curved native GM atlas. A redraw of a
// different cell cannot advance the experiment or mutate gameplay state.
std::unique_ptr<ain::lesson::Canvas> labImage;
double kernelMs=0;
bool lessonFace(const ain::play::Pane& b,const ain::play::Interface& ui){
    using ain::play::Interface;
    const int id=b.id;
    if(id==169){text(mapText(@"实验",@"實驗",@"Lab"),0,0,18,true,true);return true;}
    if(ui.gmTab!=Interface::lessonTab||ain::play::ArmWindows::layer(id)!=ain::play::ArmWindows::GM)return false;
    const auto& desk=ui.lessonDesk;
    const auto& spec=desk.item();
    auto word=[&](const ain::lesson::Words& w){
        return [NSString stringWithUTF8String:english?w.en:traditional?w.tw:w.cn];
    };
    auto active=[&](bool selected){
        if(selected)mapBox(-b.w*.5+2,-b.h*.5+3,b.w-4,b.h-6,15,0x71e7bd,.26);
    };
    auto number=[&](int level){
        return [NSString stringWithFormat:@"%g %s",double(level)/spec.divisor,spec.unit];
    };
    if(id==180 || id==181){text(id==180?@"‹":@"›",0,-1,32,true,true);return true;}
    if(id==182){
        if(desk.directory>=0)text(mapText(@"全部 100 项    ·    返回演示",@"全部 100 項    ·    返回演示",@"100 experiments    ·    Resume"),0,0,17,true,true);
        else{
            auto title=[NSString stringWithFormat:@"%03d    %@    ▾",spec.id,word(spec.title)];
            text(title,0,-1,english&&title.length>29?15:18,true,true);
        }
        return true;
    }
    if(desk.directory>=0){
        int page=desk.directory;
        if(id>=187&&id<=191){
            active(id-187==page/2);
            text(word(ain::lesson::sections[id-187]),0,0,english?15:17,true,true);return true;
        }
        if(id>=192&&id<=201){
            const auto& row=ain::lesson::topics[page*10+id-192];
            active(row.id==desk.topic);
            text([NSString stringWithFormat:@"%03d",row.id],-97,0,14,true,false,.68);
            NSString* name=word(row.title);
            text(name,-72,0,english?std::min(15.,331./std::max(1.,double(name.length))):16,false,true);return true;
        }
        if(id==202||id==203){
            active(page%2==id-202);
            int top=(page/2*2+id-202)*10;
            text([NSString stringWithFormat:@"%03d – %03d",top+1,top+10],0,0,17,true,true);return true;
        }
        return false;
    }
    if(id==179){
        if(!labImage)labImage=std::make_unique<ain::lesson::Canvas>();
        auto& image=*labImage;
        const bool heavy=spec.id==3||spec.id==27||spec.id==32||spec.id==33||spec.id==46||spec.id==55||spec.id==78;
        const int pixels=heavy?224:ain::lesson::animated(spec.id)?320:448;
        const int tick=ain::lesson::animated(spec.id)?desk.frame:ain::lesson::startFrame(spec.id);
        if(image.id!=spec.id||image.w!=pixels||image.raw!=desk.selected()||image.tick!=tick){
            auto start=std::chrono::steady_clock::now();
            if(!image.render(spec.id,desk.selected(),tick,pixels)){
                text(mapText(@"当前参数无效",@"目前參數無效",@"Invalid input"),0,0,16);return true;
            }
            kernelMs=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
        }
        auto provider=CGDataProviderCreateWithData(nullptr,image.rgba,image.size*4,nullptr);
        auto colors=CGColorSpaceCreateDeviceRGB();
        auto bitmap=CGImageCreate(image.w,image.h,8,32,image.w*4,colors,
            static_cast<uint32_t>(kCGImageAlphaPremultipliedLast)|static_cast<uint32_t>(kCGBitmapByteOrder32Big),
            provider,nullptr,true,kCGRenderingIntentDefault);
        if(bitmap){
            CGContextSaveGState(c);CGContextScaleCTM(c,1,-1);
            auto gate=CGRectMake(-b.w*.5,-b.h*.5,b.w,b.h);
            auto path=CGPathCreateWithRoundedRect(gate,12,12,nullptr);
            CGContextAddPath(c,path);CGContextClip(c);CGPathRelease(path);
            CGContextDrawImage(c,gate,bitmap);CGImageRelease(bitmap);
            CGContextRestoreGState(c);
        }
        CGColorSpaceRelease(colors);CGDataProviderRelease(provider);
        if(spec.id==100){
            auto meta=[NSString stringWithFormat:@"%@ %.2f ms",mapText(@"实测内核",@"實測核心",@"Kernel"),kernelMs];
            mapBox(-232,-113,150,27,9,0x061624,.81);text(meta,-158,-100,14,true,true);
        }
        return true;
    }
    if(id==204){
        NSString* note=word(spec.hint);
        const auto tag=spec.method==5?mapText(@"时序模拟",@"時序模擬",@"Timing model"):
            spec.method==4?mapText(@"四帧重建",@"四幀重建",@"4-frame reconstruction"):
            spec.method==3?mapText(@"近似算法",@"近似演算法",@"Approximation"):
            spec.method?mapText(@"CPU 参考",@"CPU 參考",@"CPU model"):@"CPU";
        text(note,0,-9,english?std::min(14.,920./std::max(1.,double(note.length))):14,true,true);
        auto value=[NSString stringWithFormat:@"%@  ·  %@  %@  ·  %03d / 100",tag,
            desk.reference?mapText(@"参考",@"參考",@"Reference"):mapText(@"当前",@"目前",@"Current"),number(desk.selected()),spec.id];
        text(value,0,10,13,true,false,.83);return true;
    }
    if(id==121){
        text(word(spec.dial),-b.rail.half,-11,16,false,true);
        text(number(desk.level),b.rail.half-37,-11,16,true,true);
        railFace(b.rail);return true;
    }
    if(id==106||id==107){
        stroke(-10,0,10,0,2.7);if(id==107)stroke(0,-10,0,10,2.7);return true;
    }
    if(id>=183&&id<=186){
        auto title=id==183?(desk.paused?mapText(@"播放",@"播放",@"Play"):mapText(@"暂停",@"暫停",@"Pause")):
            id==184?mapText(@"复位",@"復位",@"Reset"):
            id==185?(desk.reference?mapText(@"看当前",@"看目前",@"Current"):mapText(@"看参考",@"看參考",@"Reference")):
            mapText(@"下一帧",@"下一幀",@"Step");
        active(id==185&&desk.reference);text(title,0,0,16,true,true);return true;
    }
    return false;
}
