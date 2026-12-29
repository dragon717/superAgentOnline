import Foundation
import AppKit
import WebKit
// Fixed-rate capture of the very same canvas as the interactive T-pose desk.
// Drive its clock, then read the presented frame. No desktop, other window
// or microphone is recorded. Bytes are piped straight into the encoder.
let app = NSApplication.shared
app.setActivationPolicy(.accessory)
let args = CommandLine.arguments
guard args.count >= 3, let url = URL(string:args[1]), url.host=="127.0.0.1",
      let fps=Int(args[2]), (1...60).contains(fps) else {exit(64)}
let config=WKWebViewConfiguration()
config.websiteDataStore = .nonPersistent()
let inject = "window.problems=[];window.addEventListener('error',e=>problems.push(e.message));window.addEventListener('unhandledrejection',e=>problems.push(String(e.reason)))"
config.userContentController.addUserScript(WKUserScript(source:inject,injectionTime:.atDocumentStart,forMainFrameOnly:true))
let size=NSRect(x:0,y:0,width:1920,height:1080)
let web=WKWebView(frame:size,configuration:config)
let window=NSWindow(contentRect:size,styleMask:.borderless,backing:.buffered,defer:false)
window.contentView=web;window.setFrameOrigin(NSPoint(x:-8500,y:20));window.orderBack(nil)
func log(_ line:String){FileHandle.standardError.write(Data((line+"\n").utf8))}
class Recorder:NSObject, WKNavigationDelegate {
    let fps=Int(CommandLine.arguments[2])!
    var count=0,frames=0
    var shotTimes=Array(CommandLine.arguments.dropFirst(3)).compactMap(Double.init)
    let start=Date()
    let format=ProcessInfo.processInfo.environment["AF_CAPTURE_PNG"]=="1" ? "image/png" : "image/jpeg"
    func webView(_ view:WKWebView,didFinish navigation:WKNavigation!){check()}
    func check(){
        web.evaluateJavaScript("window.characterReady?window.characterDuration:(problems.length?problems.join(' '):document.getElementById('status').textContent)") { v,err in
            if let n=v as? Double {
                self.frames=self.shotTimes.isEmpty ? Int((n*Double(self.fps)).rounded()) : self.shotTimes.count
                self.tick()
            }else if Date().timeIntervalSince(self.start)<45 {
                DispatchQueue.main.asyncAfter(deadline:.now()+0.21){self.check()}
            }else{log("not ready: \(String(describing:v)) \(String(describing:err))");exit(2)}
        }
    }
    func tick(){
        if count==frames{log("OK \(count) canvas frames at \(fps) fps");exit(0)}
        let t=shotTimes.isEmpty ? Double(count)/Double(self.fps) : shotTimes[count]
        let call="""
        if(problems.length)throw Error(problems.join(' '));
        window.characterFrame(\(t));
        let screen=document.getElementById('picture');
        return screen.toDataURL('\(format)',.977).split(',')[1]
        """
        // The frame driver is synchronous. Keep large PNG strings out of
        // WebKit's async result bridge, which can reject a valid canvas.
        web.evaluateJavaScript("(()=>{"+call+"})()"){ value,error in
            guard let base=value as? String,
                  let data=Data(base64Encoded:base),data.count>25000 else {
                log("Missing frame \(self.count)")
                if let error { log(error.localizedDescription) }
                exit(3)
            }
            FileHandle.standardOutput.write(data)
            self.count+=1
            if self.count%30==0{log("\(self.count)/\(self.frames) \(Int(Date().timeIntervalSince(self.start)))s")}
            DispatchQueue.main.async{self.tick()}
        }
    }
    func webView(_ view:WKWebView,didFail navigation:WKNavigation!,withError error:Error){log(error.localizedDescription);exit(4)}
}
let recorder=Recorder()
web.navigationDelegate=recorder
web.load(URLRequest(url:url))
DispatchQueue.main.asyncAfter(deadline:.now()+1500){log("timeout");exit(5)}
app.run()
