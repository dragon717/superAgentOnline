import Foundation
import AppKit
import WebKit

// Exercise the actual viewer's paired WebGL buffers, including the wind
// deformation, at fixed frame indices. No screenshots or model changes.
// The measurement covers visible exposure only, not internal collisions.
let app = NSApplication.shared
app.setActivationPolicy(.accessory)
let args=CommandLine.arguments
let wind=args.count==4 ? (Double(args[3]) ?? .nan) : 1.85
guard (3...4).contains(args.count),(0...8).contains(wind),let url=URL(string:args[1]),url.host=="127.0.0.1",
      url.scheme=="http",["hip","shoulder"].contains(args[2]) else {
    print("FitViewport http://127.0.0.1:46186/ hip|shoulder [wind-m/s]");exit(64)
}
let config=WKWebViewConfiguration()
config.websiteDataStore = .nonPersistent()
let inject="""
window.errors=[];
addEventListener('error',e=>errors.push(String(e.message)));
addEventListener('unhandledrejection',e=>errors.push(String(e.reason)));
"""
config.userContentController.addUserScript(WKUserScript(source:inject,injectionTime:.atDocumentStart,forMainFrameOnly:true))
let frame=NSRect(x:0,y:0,width:1512,height:920)
let web=WKWebView(frame:frame,configuration:config)
let win=NSWindow(contentRect:frame,styleMask:.borderless,backing:.buffered,defer:false)
win.contentView=web;win.setFrameOrigin(NSPoint(x:-6600,y:60));win.orderBack(nil)
let examine="""
const id=k=>document.getElementById(k);
const wait=ms=>new Promise(r=>setTimeout(r,ms));
let i=0;
while(!window.characterReady && i++<200&&!errors.length)await wait(100);
if(!characterReady||errors.length||!id('inspectFit').checked||!id('seeSkirt').checked||
   id('scrub').hidden||id('status').textContent)throw Error('Inspection failed to start '+errors.join(' '));
const canvas=id('picture'),ctx=canvas.getContext('2d'),slider=id('windFrame');
let result={frames:0,skin:0,hose:0,enclosed:0,skinFrame:-1,hoseFrame:-1,enclosedFrame:-1,travel:false};
// The purple diagnostic is clipped at hip height minus 135 mm. In the
// horizontal rear camera, a marked column can run out of the diagnostic
// right at that line if the hem lifts. Preserve those counts separately
// from isolated patches. Hidden intersections still require the mesh test.
const q=new URLSearchParams(location.search),height=Number(q.get('height-mm'))*.001;
const center=Math.max(.837,.5*height+.027)+Number(q.get('pan'));
const span=Math.max(1.863,height+.178,Number(q.get('span-mm'))*.001035)/Number(q.get('zoom'));
const boundary=907*(.5+(center-height*Number(q.get('hip-ratio'))+.135)/span);
const rear=Number(q.get('yaw'))===180 && Number(q.get('elevation'))===0;
const width=canvas.width/2;
const isHose=(a,k)=>a[k]>=167&&a[k+1]<51&&a[k+2]>132&&a[k+2]<211;
let neutral=null;
for(let n=0;n<=120;n++){
  slider.value=String(n);slider.dispatchEvent(new Event('input'));
  if(!id('windClock').textContent.includes(' '+n+' / 120'))throw Error('Unexpected playback position');
  let pixels=ctx.getImageData(0,82,canvas.width/2,907).data;
  if(!n)neutral=pixels;
  let skin=0,hose=0,enclosed=0;
  for(let k=0;k<pixels.length;k+=4){
    if(!result.travel&&n>0&&pixels[k]!==neutral[k])result.travel=true;
    if(pixels[k+1]>137||pixels[k]<167)continue;
    if(isHose(pixels,k)){
      hose++;
      let pixel=k/4;
      if(!rear){enclosed++;continue}
      let y=Math.floor(pixel/width);
      while(y<boundary-1.5&&isHose(pixels,4*(pixel+width))){pixel+=width;y++}
      if(y<boundary-1.5)enclosed++;
    }
    if(pixels[k]>=245&&pixels[k+1]>=56&&pixels[k+2]<21)skin++;
  }
  if(skin>result.skin){result.skin=skin;result.skinFrame=n}
  if(hose>result.hose){result.hose=hose;result.hoseFrame=n}
  if(enclosed>result.enclosed){result.enclosed=enclosed;result.enclosedFrame=n}
  result.frames++;
  if(n%10===0)await wait(1)
}
if(errors.length)throw Error(errors.join(' '));
return JSON.stringify(result)
"""
struct Row:Decodable {
    var frames,skin,hose,enclosed,skinFrame,hoseFrame,enclosedFrame:Int
    var travel:Bool
}
class Probe:NSObject,WKNavigationDelegate{
    var sample=0
    var failed=false
    let subjects:[(String,String,Double)]=[
        ("reference","1623,1622,.529,1,1,1",0.021),
        ("compact","1490,1490,.55,1.13,1.32,1.33",-0.026),
        ("broad","1850,1900,.48,1.16,1.35,1.45",-0.06),
        ("study","1700,1715,.515,1.03,1.16,1.12",-0.001)]
    func run(){
        if sample>=subjects.count { exit(failed ? 1 : 0) }
        let (_,sizes,pan)=subjects[sample]
        let keys=["height-mm","span-mm","hip-ratio","frame","chest","soft"]
        let shape=zip(keys,sizes.split(separator:",")).map{"\($0)=\($1)"}.joined(separator:"&")
        let pose=args[2]=="hip" ? "yaw=180&zoom=3.35&elevation=0&pan=\(pan)" : "yaw=90&zoom=3.5&elevation=.026&pan=.35"
        let path="/?clothFrame=0&wind=\(wind)&inspect=1&underCape=1&hair=0&\(shape)&\(pose)"
        web.load(URLRequest(url:URL(string:path,relativeTo:URL(string:args[1]))!.absoluteURL))
    }
    func webView(_ view:WKWebView,didFinish navigation:WKNavigation!){
        view.callAsyncJavaScript(examine,arguments:[:],in:nil,in:.page){ response in
            switch response {
            case .success(let value):
                guard let s=value as? String,let row=try? JSONDecoder().decode(Row.self,from:Data(s.utf8)) else{exit(3)}
                print(self.subjects[self.sample].0,args[2],wind,s);fflush(stdout)
                if row.enclosed>0 || row.skin>0 || row.frames != 121 || (args[2]=="hip" && !row.travel){self.failed=true}
                self.sample+=1;self.run()
            case .failure(let error):print(error);exit(2)
            }
        }
    }
    func webView(_ view:WKWebView,didFail navigation:WKNavigation!,withError error:Error){print(error);exit(3)}
}
let probe=Probe()
web.navigationDelegate=probe
probe.run()
DispatchQueue.main.asyncAfter(deadline:.now()+360){print("timeout");exit(4)}
app.run()
