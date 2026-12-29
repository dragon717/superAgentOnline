// Character line-up on a common metric grid. Input buffers are the colour
// and coverage passes from one orthographic camera. Never fit each actor.
import Foundation
import AppKit
import ImageIO

struct Hand:Decodable {let wrist:[Double],tip:[Double],mm:Double}
struct Actor:Decodable {
    let code:String,name:String
    let x:Double,nominal:Double,crown:Double,hair:Double,headHeight:Double,headUnits:Double
    let span:Double?
    let hands:[Hand]
}
let root=URL(fileURLWithPath:CommandLine.arguments[1],isDirectory:true)
let rows=try JSONDecoder().decode([Actor].self,from:Data(contentsOf:root.appendingPathComponent("measurements.json")))
let cs=CGColorSpace(name:CGColorSpace.sRGB)!
func ink(_ c:UInt32,_ opacity:Double=1)->NSColor{
    NSColor(srgbRed:Double(c>>16&255)/255,green:Double(c>>8&255)/255,blue:Double(c&255)/255,alpha:opacity)
}
let dark=ink(0x1C2D34),mid=ink(0x4B6067),paper=ink(0xF7F7F3),grid=ink(0x57737B)
let head=ink(0x006C69),tip=ink(0xA85519),tint=ink(0xEBF3F0)

func png(_ path:String)->CGImage{
    let src=CGImageSourceCreateWithURL(root.appendingPathComponent(path) as CFURL,nil)!
    return CGImageSourceCreateImageAtIndex(src,0,nil)!
}
func plate(_ stem:String)->CGImage {
    let img=png(stem+".png"),m=png(stem+"Mask.png")
    precondition(m.bitsPerPixel==8 && m.width==img.width && m.height==img.height)
    let coverage=CGImage(maskWidth:m.width,height:m.height,bitsPerComponent:8,bitsPerPixel:8,bytesPerRow:m.bytesPerRow,
                          provider:m.dataProvider!,decode:nil,shouldInterpolate:false)!
    return img.masking(coverage)!
}

func output(name:String,width:Double,height:Double,scale:Double=1,draw:(CGContext)->Void){
    let w=Int(width*scale),h=Int(height*scale)
    let c=CGContext(data:nil,width:w,height:h,bitsPerComponent:8,bytesPerRow:0,space:cs,bitmapInfo:CGImageAlphaInfo.premultipliedLast.rawValue)!
    c.scaleBy(x:scale,y:scale)
    c.setFillColor(paper.cgColor);c.fill(CGRect(x:0,y:0,width:width,height:height))
    c.interpolationQuality = .high
    NSGraphicsContext.saveGraphicsState()
    NSGraphicsContext.current=NSGraphicsContext(cgContext:c,flipped:false)
    draw(c)
    NSGraphicsContext.restoreGraphicsState()
    let url=root.appendingPathComponent(name+".png")
    let dst=CGImageDestinationCreateWithURL(url as CFURL,"public.png" as CFString,1,nil)!
    CGImageDestinationAddImage(dst,c.makeImage()!,nil)
    precondition(CGImageDestinationFinalize(dst))
    print(url.lastPathComponent,w,h)
}

func label(_ str:String,_ x:Double,_ y:Double,_ pt:Double,_ color:NSColor=dark,
           _ weight:NSFont.Weight = .regular,_ align:Double=0.5,_ mono:Bool=false){
    let font=mono ? NSFont.monospacedDigitSystemFont(ofSize:pt,weight:weight):NSFont.systemFont(ofSize:pt,weight:weight)
    let opts:[NSAttributedString.Key:Any]=[.font:font,.foregroundColor:color]
    let text=str as NSString
    let box=text.size(withAttributes:opts)
    text.draw(at:NSPoint(x:x-box.width*align,y:y-box.height*0.5),withAttributes:opts)
}
func rect(_ x:Double,_ y:Double,_ w:Double,_ h:Double,_ col:NSColor){
    let c=NSGraphicsContext.current!.cgContext
    c.setFillColor(col.cgColor);c.fill(CGRect(x:x,y:y,width:w,height:h))
}
func line(_ x:Double,_ y:Double,_ xx:Double,_ yy:Double,_ color:NSColor,_ width:Double=2){
    let c=NSGraphicsContext.current!.cgContext
    c.setStrokeColor(color.cgColor);c.setLineWidth(width)
    c.move(to:CGPoint(x:x,y:y));c.addLine(to:CGPoint(x:xx,y:yy));c.strokePath()
}
func dot(_ x:Double,_ y:Double,_ r:Double,_ color:NSColor){
    let c=NSGraphicsContext.current!.cgContext
    c.setFillColor(color.cgColor);c.fillEllipse(in:CGRect(x:x-r,y:y-r,width:2*r,height:2*r))
}
func cm(_ mm:Double)->String{String(format:"%.1f",mm/10)}
func ruler(_ x:Double,_ y:Double,_ w:Double,_ h:Double){
    // 10 world millimetres per minor cell; the main lines are decimetres.
    for i in 0...Int(w/10){
        let a=x+Double(i)*10
        let major=i%10==0,half=i%5==0
        line(a,y,a,y+h,grid.withAlphaComponent(major ? 0.29 : half ? 0.165 : 0.072),major ? 2.5 : half ? 1.6 : 1.0)
        if half {line(a,y+h,a,y+h+(major ? 17 : 8),mid,2)}
        if i%50==0{label(String(i),a,y+h+54,39,mid,.medium,0.5,true)}
    }
    for i in 0...Int(h/10){
        let a=y+Double(i)*10
        let major=i%10==0,half=i%5==0
        line(x,a,x+w,a,grid.withAlphaComponent(major ? 0.40 : half ? 0.21 : 0.072),major ? 3 : half ? 1.7 : 1.0)
        let ext:Double=major ? 28 : half ? 19 : 8
        for side in [0,1]{
            let edge=x+w*Double(side),dir=side==0 ? -1.0 : 1.0
            line(edge,a,edge+dir*ext,a,major ? dark : mid,major ? 4 : 1.8)
            if major {label(String(i),edge+dir*51,a,47,dark,.medium,side==0 ? 1 : 0,true)}
        }
    }
    line(x,y,x,y+h,mid,3)
    line(x+w,y,x+w,y+h,mid,3)
    line(x,y+h,x+w,y+h,mid,3)
    line(x,y,x+w,y,dark,6)
}
func lineup(_ hair:Bool,_ scale:Double,_ group:Range<Int>?=nil,uniform:Bool=false){
    let img=plate(uniform ? "Uniform":hair ? "Hair":"Crown")
    let active=group ?? 0..<rows.count
    let pitch=Double(img.width)/Double(rows.count)
    let subset=img.cropping(to:CGRect(x:Double(active.lowerBound)*pitch,y:0,width:Double(active.count)*pitch,height:Double(img.height)))!
    let W=Double(subset.width)+480,H=3020.0
    let left=200.0,foot=518.0,gridW=W-2*left
    let basename=(uniform ? "职业装身高对照图":hair ? "角色身高对照图":"无发身高对照图")+(group == nil ? "" : "·"+String(active.lowerBound/4+1))
    let standing=rows[0].span != nil
    output(name:basename+(scale<1 ? "·预览":""),width:W,height:H,scale:scale){ c in
        rect(0,0,W,102,ink(0x20353A))
        let part=group == nil ? "" : (active.lowerBound==0 ? "    1 / 2":"    2 / 2")
        label("首层居民  /  角色身高对照图"+part,left,H-147,114,dark,.bold,0)
        label(uniform ? "CHARACTER LINE-UP     /     03     职业装":hair ? "CHARACTER LINE-UP     /     01     打底服":"CHARACTER LINE-UP     /     02     无发",left,H-280,49,head,.semibold,0)
        label(standing ? "T-POSE    ·    正交正面    ·    赤足共地" : "正交正面    ·    赤足站姿    ·    同一地面",W-left,H-111,61,dark,.semibold,1)
        label("单位 cm     /     主格 10 × 10     中格 5 × 5     细格 1 × 1",W-left,H-207,53,mid,.medium,1)
        label("不计头发及饰物",W-left,H-292,47,mid,.regular,1)
        line(W-left-1250,H-291,W-left-1142,H-291,head,7)
        label("颅顶",W-left-1114,H-291,48,head,.medium,0)
        if hair {
            line(W-left-948,H-291,W-left-834,H-291,tip,7)
            label("发顶",W-left-797,H-291,48,tip,.medium,0)
        }
        let yMax=foot+2000.0
        ruler(left,foot,gridW,2000)
        label("cm",W-left+62,yMax+54,46,mid,.medium,0)
        c.draw(subset,in:CGRect(x:(W-Double(subset.width))/2,y:foot-50,
                              width:Double(subset.width),height:Double(subset.height)))
        for (j,row) in rows[active].enumerated(){
            let x=(W-Double(subset.width))/2+Double(img.width)/2-row.x-pitch*Double(active.lowerBound)
            let hc=foot+row.crown,ht=foot+row.hair,chin=hc-row.headHeight
            let b=x-(standing ? 284:235)
            // The dimensional bracket on the left is one head, without hair.
            line(b,hc,b,chin,head,5)
            line(b-13,hc,x-83,hc,head,5)
            line(b-13,chin,x-80,chin,head,4)
            dot(b,hc,8,head);dot(b,chin,6,head)
            label(cm(row.headHeight),b-18,(hc+chin)/2,45,head,.bold,1,true)
            if hair {
                line(x+78,ht,x+242,ht,tip,5);dot(x+242,ht,7,tip)
            }
            let top=hair ? ht:hc
            label(cm(row.crown),x,top+55,67,head,.bold,0.5,true)
            // End markers follow real projected wrist and fingertip, never
            // a scaled copy of another character's hand.
            if let hand=row.hands.first {
                let sx=x-hand.wrist[0],sy=foot+hand.wrist[2]
                let ex=x-hand.tip[0],ey=foot+hand.tip[2]
                if standing {
                    let y=max(sy,ey)+95
                    line(sx,y,ex,y,head,4.6)
                    line(sx,y+11,sx,sy,head,3.3)
                    line(ex,y+11,ex,ey,head,3.3)
                    label(cm(hand.mm),(sx+ex)/2,y+44,46,head,.bold,0.5,true)
                } else {
                    let bx=min(sx,ex)-59
                    line(bx,sy,bx,ey,head,4.2)
                    line(bx-9,sy,sx,sy,head,3.2)
                    line(bx-9,ey,ex,ey,head,3.2)
                }
                dot(sx,sy,5.8,head)
                dot(ex,ey,5.8,head)
            }
            let tile=Double(img.width)/Double(rows.count)
            if j>0 {line(x-tile/2,134,x-tile/2,465,grid.withAlphaComponent(0.32),2)}
            label(row.code+"    "+row.name,x,foot-88,60,dark,.semibold)
            label(cm(row.crown)+" cm",x,foot-191,84,head,.bold,0.5,true)
            let span=row.span.map{"      臂展 "+cm($0)} ?? ""
            label("头长 "+cm(row.headHeight)+"      手长 "+cm(row.hands[0].mm)+span,x,foot-289,standing ? 56:47,dark,.medium,0.5,true)
            let ratio=String(format:"%.2f 头身",row.headUnits)
            label(ratio+(hair ? "    发顶 "+cm(row.hair):""),x,foot-365,standing ? 51:45,mid,.medium,0.5,true)
        }
        label("身高量至颅顶     /     头长从颅顶量到颏底     /     手长取右腕关节中心至中指尖的空间距离",left,53,44,ink(0xF4F6F5),.medium,0)
        let low=rows[active].first!.crown,high=rows[active].last!.crown
        label("最低  "+cm(low)+"      最高  "+cm(high)+"      高差  "+cm(high-low)+" cm",W-left,53,44,ink(0xD9F3E9),.medium,1)
    }
}
for hair in [true,false] {
    lineup(hair,1)
    lineup(hair,rows[0].span == nil ? 0.25:0.15)
    if hair && rows[0].span != nil {
        for i in [0,4] {lineup(hair,0.28,i..<i+4)}
    }
}

if FileManager.default.fileExists(atPath:root.appendingPathComponent("Uniform.png").path) {
    lineup(true,1,uniform:true)
    lineup(true,0.15,uniform:true)
    for i in [0,4] {lineup(true,0.28,i..<i+4,uniform:true)}
}
