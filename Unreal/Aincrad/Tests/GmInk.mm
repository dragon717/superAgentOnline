// Draw the actual Apple UI atlas with each of the supported languages.
// Run in a separate process per language. Never changes system preferences.
#import <Foundation/Foundation.h>
#import <ImageIO/ImageIO.h>
#include "Play/HudInk.h"
#include <cassert>
using namespace ain;
using namespace ain::play;
int main(int argc,char** argv){
    @autoreleasepool {
        assert(argc>=3);
        const std::string dir=argv[1],code=argv[2];
        ain::display::InkMap atlas;atlas.prepare(1950,900,SAO_SPATIAL_UI);
        std::printf("locale=%s traditional=%d en=%d\n",code.c_str(),atlas.traditional,atlas.english);
        assert(atlas.english==(code=="en")&&atlas.traditional==(code=="zh-Hant"));
        int count=0;
        for(int page=-1;page<30;page++)@autoreleasepool{
            Session s;Interface ui;s.mode=Entry::Field;s.page=Page::Hidden;s.gmOpen=true;
            ui.gmTab=page<10?environmentTab:page<12?Interface::faceTab:page==12?surfaceTab:giantTab;
            if(page==14)ui.gmTab=lightingTab;
            if(page>=15){ui.gmTab=Interface::sculptTab;ui.area=page==15?0:4;ui.formPage=page==17?2:0;}
            if(page>=18){
                constexpr int subjects[]={1,3,8,24,46,54,74,82,99,100,19,94};
                ui.gmTab=Interface::lessonTab;ui.lessonDesk.choose(subjects[page-18]);
                if(page>=28)ui.lessonDesk.press(182);else ui.lessonDesk.paused=true;
            }
            if(page==10)ui.residents.group=6;
            else if(page==11)ui.residents.group=7;
            ui.environmentPage=page<10?page:-1;
            ui.nearBell=ui.loadedGiants=ui.atCreek=true;
            ui.residents.choose(3);ui.residents.current().hairstyle(portrait::Airy);
            ui.draw(s);s.elapsed+=1.;ui.draw(s);
            atlas.typeset(ui,s,true);
            CGImageRef full=CGBitmapContextCreateImage(atlas.c);assert(full);
            CGImageRef image=CGImageCreateWithImageInRect(full,CGRectMake(0,134,600,686));assert(image);
            auto path=dir+"/"+code+"-"+std::to_string(page)+".png";
            NSURL* url=[NSURL fileURLWithPath:[NSString stringWithUTF8String:path.c_str()]];
            CGImageDestinationRef dest=CGImageDestinationCreateWithURL((__bridge CFURLRef)url,CFSTR("public.png"),1,nullptr);
            CGImageDestinationAddImage(dest,image,nullptr);assert(CGImageDestinationFinalize(dest));
            CFRelease(dest);CGImageRelease(image);CGImageRelease(full);count++;
        }
        std::printf("PASS atlas spatial=%d pages=%d\n",SAO_SPATIAL_UI,count);
    }
}
