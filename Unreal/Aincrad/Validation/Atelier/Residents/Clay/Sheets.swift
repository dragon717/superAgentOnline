// Contact prints only. No colour transforms, sharpening, grading or retouching.
// Input lines: destination width height cols rows <tab> image <tab> caption ...
import AppKit
import ImageIO
func printSheet(_ fields:[String]) {
    let config=fields[0].split(separator:" ")
    let dst=String(config[0]), w=Int(config[1])!, h=Int(config[2])!, cols=Int(config[3])!, rows=Int(config[4])!
    let strip=Int(config[5])!, side=Int(config[6])!
    let W=cols*w,H=rows*(h+strip)
    let color=CGColorSpaceCreateDeviceRGB()
    let ctx=CGContext(data:nil,width:W,height:H,bitsPerComponent:8,bytesPerRow:0,space:color,bitmapInfo:CGImageAlphaInfo.premultipliedLast.rawValue)!
    ctx.setFillColor(CGColor(gray:side==1 ? 1 : 70.0/255,alpha:1))
    ctx.fill(CGRect(x:0,y:0,width:W,height:H))
    ctx.interpolationQuality = .high
    NSGraphicsContext.saveGraphicsState()
    NSGraphicsContext.current=NSGraphicsContext(cgContext:ctx,flipped:false)
    for k in 0..<(fields.count-1)/2 {
        let p=fields[2*k+1]
        let path=URL(fileURLWithPath:p)
        guard let source=CGImageSourceCreateWithURL(path as CFURL,nil),let im=CGImageSourceCreateImageAtIndex(source,0,nil) else {fatalError("Missing "+p)}
        let x=(k%cols)*w, y=H-(k/cols+1)*(h+strip)
        let scale=min(Double(w)/Double(im.width),Double(h)/Double(im.height))
        let dw=Int((Double(im.width)*scale).rounded()),dh=Int((Double(im.height)*scale).rounded())
        ctx.draw(im,in:CGRect(x:x+(w-dw)/2,y:y+strip+(h-dh)/2,width:dw,height:dh))
        if strip>0 {
            ctx.setFillColor(CGColor(gray:0.115,alpha:1))
            ctx.fill(CGRect(x:x,y:y,width:w,height:strip))
            let caption=fields[2*k+2] as NSString
            let attr:[NSAttributedString.Key:Any]=[.font:NSFont.systemFont(ofSize:CGFloat(strip)*0.46,weight:.medium),.foregroundColor:NSColor(white:0.90,alpha:1)]
            let size=caption.size(withAttributes:attr)
            caption.draw(at:NSPoint(x:CGFloat(x)+(CGFloat(w)-size.width)/2,y:CGFloat(y)+(CGFloat(strip)-size.height)/2),withAttributes:attr)
        }
    }
    NSGraphicsContext.restoreGraphicsState()
    let image=ctx.makeImage()!
    let out=CGImageDestinationCreateWithURL(URL(fileURLWithPath:dst) as CFURL,"public.png" as CFString,1,nil)!
    CGImageDestinationAddImage(out,image,nil)
    guard CGImageDestinationFinalize(out) else{fatalError(dst)}
}
while let line=readLine(){
    if !line.isEmpty{autoreleasepool{printSheet(line.components(separatedBy:"\t"))}}
}
