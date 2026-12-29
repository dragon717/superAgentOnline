// macOS / WebKit. Verify the running Editor's GPU feedback before release
// against the independently regenerated studio colors after release.
// Example: swiftc -O Tests/BrowFollow.swift -o /tmp/BrowFollow
//          /tmp/BrowFollow 46186 K03 A04 [--full]
import Foundation
import WebKit
import AppKit

let args = CommandLine.arguments
let allowed = ["A01","A02","A03","A04","K01","K02","K03","K04"]
let ids=Array(args.dropFirst(2)).filter{$0 != "--full"}
guard args.count>1,let port=Int(args[1]),(1...65535).contains(port),ids.allSatisfy(allowed.contains),
      let url=URL(string:"http://127.0.0.1:\(port)/residents/?id=K03&part=brow&hair=off") else {exit(64)}
let app=NSApplication.shared
app.setActivationPolicy(.accessory)
let cfg=WKWebViewConfiguration()
cfg.websiteDataStore = .nonPersistent()
let size=NSRect(x:0,y:0,width:1128,height:818)
let web=WKWebView(frame:size,configuration:cfg)
let window=NSWindow(contentRect:size,styleMask:.borderless,backing:.buffered,defer:false)
window.contentView=web
window.setFrameOrigin(NSPoint(x:-6200,y:50))
window.orderBack(nil)

final class Check: NSObject, WKNavigationDelegate {
    func webView(_ web:WKWebView,didFinish navigation:WKNavigation!){
        guard web.url?.host == "127.0.0.1",web.url?.port == Int(args[1]) else {exit(65)}
        let script = #"""

const {Field,catalogue,send}=await import('/residents/field.js');
const db=await catalogue(),out=[];
const field=new Field();
const raw=async(code,values)=>{
 const data=await (await send(code,kind,values)).arrayBuffer(),off=4+new DataView(data).getUint32(0,true);
 const meta=JSON.parse(new TextDecoder().decode(new Uint8Array(data,4,off-4))),count=meta.faceChart.count;
 return {meta,count,v:new Float32Array(data,off+24,count*13),rgba:new Uint8Array(data,off+24,count*52),chart:new Uint16Array(data,off+meta.meshBytes,count*8)}
};
for(const code of codes){
 const base=db.defaults[code],model=await field.model({code,kind:kind,values:base,rows:db.rows});
 const first=await raw(code,base),s=first.meta.faceChart;
 const indices=[];
 for(let i=0;i<first.count;++i){
    const x=Math.abs(first.v[13*i]*1000),y=first.v[13*i+1]*1000,z=first.v[13*i+2]*1000-s.reference[2];
    if(first.chart[i*8+3]===0&&x<75&&y>47&&z>=2&&z<45)indices.push(i);
 }
 const run=async(name,changes)=>{
    const v={...base,...changes};model.sculpt.evaluate(v);
    const result=model.sculpt.read(true),settled=await raw(code,v);
    let sum=0,before=0,peak=0,bad=0,changed=0,changedOff=0,covered=0;
    for(const i of indices){
       const delta=result[9*i+7],mask=result[9*i+8];
       if(mask>.012)covered++;
       if(first.v[13*i]!==settled.v[13*i])throw Error('surface mismatch at '+i);
       for(let k=0;k<3;k++){
          const a=first.rgba[52*i+24+k],b=settled.rgba[52*i+24+k];
          const c=Math.min(255,Math.max(0,a+(255*s.rootInk[k]-a)*delta));
          const e=Math.abs(c-b);
          peak=Math.max(peak,e);bad+=+(e>3);
          if(Math.abs(a-b)>3||Math.abs(a-c)>3){
             sum+=e;before+=Math.abs(a-b);++changed;
             if(Math.abs(a-b)>16&&Math.abs(a-c)<1)++changedOff
          }
          if(!Number.isFinite(e))throw Error('Non-finite coverage');
       }
    }
    const record={code,name,skin:indices.length,covered,changed,beforeMAE:before/changed,afterMAE:sum/changed,
       worst:peak,bad,missed:changedOff,gl:field.stage.g.getError()};
    if(!changed||record.gl||bad||changedOff||record.afterMAE>1||(name==='zero'?covered!==0:covered<20)){
       throw Error('Brow mismatch '+JSON.stringify(record));
    }
    out.push(record);
 };
 await run('peak',{browPeak:4});
 await run('down',{browHead:-3,browPeak:-4,browTail:-4});
 await run('spread',{browGap:4.4,tailLength:4.8,peakAt:.47,browWidth:7.7,browFill:.65});
 await run('zero',{browFill:0});
 model.sculpt.evaluate(base);
 const reset=model.sculpt.read(true);
 let residue=0;
 for(let i=0;i<reset.length;i+=9)if(reset[i+7]||reset[i]||reset[i+1]||reset[i+2])++residue;
 if(residue)throw Error('Residual change after reset: '+code);model.dispose()
}
return JSON.stringify({kind,out})

"""#
        web.callAsyncJavaScript(script,arguments:["codes":ids.isEmpty ? allowed : ids,
                "kind":args.contains("--full") ? "full" : "head"],in:nil,in:.page){result in
            switch result {
            case .success(let value):
                guard let line=value as? String else {exit(3)}
                print(line);exit(0)
            case .failure(let err):
                FileHandle.standardError.write(Data("\(err)\n".utf8));exit(2)
            }
        }
    }
    func webView(_ web:WKWebView,didFailProvisionalNavigation navigation:WKNavigation!,withError error:Error){
        FileHandle.standardError.write(Data("\(error)\n".utf8));exit(4)
    }
}
let checker=Check()
web.navigationDelegate=checker
web.load(URLRequest(url:url))
DispatchQueue.main.asyncAfter(deadline:.now()+450){exit(5)}
app.run()
