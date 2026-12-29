// Measure this Mac's display-linked callbacks with a bounded CPU workload.
// Does not create a window, change the refresh policy, or read screen data.
#import <AppKit/AppKit.h>
#import <QuartzCore/CADisplayLink.h>
#include <chrono>
#include <cstdio>
#include <memory>
#include "Play/RenderLab/Canvas.h"

@interface AFDisplaySample : NSObject {
@public
    std::unique_ptr<ain::lesson::Canvas> canvas;
    NSMutableArray* values;
    double lastDisplay,lastCallback;
    int tick;
}
- (void)capture:(CADisplayLink*)display;
@end
@implementation AFDisplaySample
- (void)capture:(CADisplayLink*)display {
    const auto now=std::chrono::steady_clock::now();
    const double wall=std::chrono::duration<double>(now.time_since_epoch()).count();
    double delta=1000*(display.timestamp-lastDisplay),actual=1000*(wall-lastCallback);
    lastDisplay=display.timestamp;lastCallback=wall;
    ++tick;
    if(tick<=10||delta<=0)return;
    const int mode=(int(values.count)/60)%3;
    const int id0=mode==0?1:mode==1?76:25;
    const auto& spec=ain::lesson::topics[id0-1];
    if(!canvas->render(id0,spec.initial,tick%360,256))return;
    double elapsed=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-now).count();
    [values addObject:@{@"id":@(id0),@"displayInterval":@(delta),@"wallInterval":@(actual),@"cpuMs":@(elapsed),
                       @"target":@(1000*(display.targetTimestamp-display.timestamp))}];
}
@end
int main(int argc,char** argv){
    @autoreleasepool{
        if(argc!=2)return 2;
        [NSApplication sharedApplication];
        [NSApp setActivationPolicy:NSApplicationActivationPolicyProhibited];
        NSScreen* screen=NSScreen.mainScreen;
        if(!screen){std::fprintf(stderr,"No active display\n");return 3;}
        AFDisplaySample* sample=[AFDisplaySample new];
        sample->values=[NSMutableArray array];sample->canvas=std::make_unique<ain::lesson::Canvas>();
        auto link=[screen displayLinkWithTarget:sample selector:@selector(capture:)];
        [link addToRunLoop:NSRunLoop.mainRunLoop forMode:NSRunLoopCommonModes];
        auto timeout=[NSDate dateWithTimeIntervalSinceNow:12.];
        while(sample->values.count<180&&timeout.timeIntervalSinceNow>0){
            @autoreleasepool{[NSRunLoop.mainRunLoop runMode:NSDefaultRunLoopMode beforeDate:[NSDate dateWithTimeIntervalSinceNow:.02]];}
        }
        [link invalidate];
        if(sample->values.count<180){std::fprintf(stderr,"Insufficient display samples\n");return 4;}
        NSDictionary* stats=@{@"samples":sample->values,@"screenMaximumFPS":@(screen.maximumFramesPerSecond),
                             @"method":@"CADisplayLink after 10 warm-up callbacks, 256 x 128 CPU render, no presentation"};
        NSError* error=nil;
        auto doc=[NSJSONSerialization dataWithJSONObject:stats options:NSJSONWritingPrettyPrinted error:&error];
        if(!doc||![doc writeToFile:[NSString stringWithUTF8String:argv[1]] atomically:YES])return 5;
        std::printf("PASS %lu display callback intervals and CPU frame samples\n",(unsigned long)sample->values.count);
    }
}
