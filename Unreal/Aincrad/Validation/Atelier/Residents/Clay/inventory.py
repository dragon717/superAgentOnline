"""Inventory of the historical study and distinct game assembly, with visual evidence."""
from atelier import *
OLD=[
('女 1 · 初稿左一','Potter','眼裂窄，鼻翼和上唇重','偏分短发，左前 45° 侧夹与发面间露底，耳侧上下两截','交领、围裙和陶壶','双手扶壶，低头看壶','让发夹穿入主束，耳侧内扣，保留露耳坠的空隙'),
('女 2 · 修订稿左','Courier','下颌偏硬，眼神较平','左后 135° 马尾等宽，绸带呈直杆','披肩、腰袋、封蜡信','探身、眨一只眼、递信','做短圆脸与开阔上睑，收紧束根，错开发尾和双飘带'),
('女 3 · 修订稿右','Herbalist','颧下阴影重，嘴角向下','侧髻是薄环，左前 45° 兰花悬空，长鬓从颧骨直角折出','上衣、裙摆、药瓶和草药','举瓶、注视药瓶','改成有重量的盘髻和贴根花簪，保留细长脸和窄下巴'),
('女 4 · 初稿右一','Scout','眉眼缺少倾角，颊面窄','右侧 90° 粗辫与短发分离，后枕缺少收束','披肩、腰袋、镜筒','双手抬镜、观察、移动和搬运','加强颧弓和眉骨，发流从枕部汇到右侧，渐细收辫'),
('男 1 · 男修订左一','Smith','面中过长，眼眶与果商过近','左前 45° 刘海双眼都遮，后发呈直排','皮围裙、锤、砧台','握锤、蓄力、击打','留出远眼，压斜主束并错开后发，做强肩臂和腰围'),
('男 2 · 男修订左二','Orchard','面颊偏瘦，下颌缺少软过渡','右侧 90° 头顶细缝，耳上细束重叠，正面与铁匠相近','背心、袖子、腰袋、苹果','手托苹果、递出','打开中分，额发回卷，放宽颊面和眼裂'),
('男 3 · 男修订左三','Warden','颧骨下转折重，眉压眼','前发压眼，左前 45° 细梢不连贯，后发未上掠','护肩、披肩、佩剑','警戒、持剑，完整巡视未验证','扬起侧分露出额角和耳轮，强调高领、分片肩甲与星针'),
('男 4 · 男修订右一','Bard','鼻翼重，颏点宽','两侧 90° 前发成排遮住面颊，后发分成双壳','上衣、腰带、弦乐器','按弦、拨弦、看琴','后束归拢，颊侧拆成弯曲细绺，露出耳穗，拉长颈肩线')]
def render():
    base=W/'Pre'
    result='''<!doctype html><html lang="zh-CN"><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1"><title>首层居民 · 旧版盘点</title>
<style>
*{box-sizing:border-box}body{background:#191b1b;color:#ebe8df;font:15px/1.72 "PingFang SC",sans-serif;margin:0}main{max-width:1340px;margin:0 auto;padding:40px 4% 90px}a{color:#edc485;text-underline-offset:4px}h1,h2{font-family:Songti SC,serif;font-weight:600;letter-spacing:.05em}h1{font-size:clamp(30px,4vw,56px);margin:14px 0}small,b{color:#d6b17e}nav{display:flex;flex-wrap:wrap;gap:17px;position:sticky;top:0;background:#191b1bf3;padding:12px 0;border-block:1px solid #444;z-index:2}nav a{text-decoration:none}section{margin:30px 0 52px;scroll-margin:86px;border-bottom:1px solid #494a47}figure{margin:0;text-align:center;min-width:0}img{width:100%;display:block;}figure img{height:clamp(170px,25vw,326px);object-fit:contain;background:#464646}figcaption{font-size:13px;color:#b7baae;padding:8px 0 12px}.views{display:grid;grid-template-columns:repeat(4,1fr);gap:3px}dl{display:grid;grid-template-columns:145px 1fr}dt{color:#b3b5ac}dd{margin:0}dd,dt{border-top:1px solid #353837;padding:8px 0}p{max-width:1020px;color:#c4c3b9}footer{color:#bab9b3} @media(max-width:740px){.views{grid-template-columns:repeat(2,1fr)}dl{grid-template-columns:100px 1fr}nav{gap:8px;font-size:13px}}
</style><main><small>艾恩葛朗特　／　首层居民　　00　留档　　2026.12.26</small><h1>重拍旧版，分清两套人物</h1>
<p>左起为入选原画、旧制作灰模、卸装人台和旧游戏职业姿势。灰图均由本次回读的三维网格重拍。点击图片打开原图。八人均为已选设计，原板只画到局部，背面、鞋与下装的细节并无三视图确认。</p>
<nav>''' + ''.join(f'<a href="#{k}">{k} {n}</a>' for k,n in IDS)+'''</nav>
<a href="hair0.png"><img src="hair0.png" alt="八人旧灰模"></a>
<p>工程为 UE 5.9.0 CL 61469031，分支 codex/aincrad-ue59-vision-pro，开始时为 ec2573d。旧制作输入缺失，按原程序从本机 9 组预设重新提取并核对。发型对照图与历史第 14 批约 99.7% 像素一致，保留原档，未视为逐字节相同。旧版发根复测仅覆盖每人早期 136 束。没有找到八人灰模已获作者确认的记录。</p>
<p><a href="../Reference/approved.png">八张入选原画</a>　<a href="bare0.png">无发正面</a>　<a href="bare-90.png">无发侧面</a>　<a href="hair-90.png">带发侧面</a>　<a href="game0.png">游戏几何</a>　<a href="../Logs/bind.txt">旧绑定复测</a>　<a href="../Archive/protected.sha256">原件校验</a></p>'''
    for i,(k,n) in enumerate(IDS):
        art,role,face,hair,dress,motion,todo=OLD[i]
        pics=[('../Reference/'+k+'.png','入选原画'),(k+'/hair-45.png','旧制作灰模 · 左前'),(k+'/shape0.png','实际卸装 · T 姿势'),(k+'/game0.png','现有程序几何 · 离线重拍')]
        result+=f'<section id="{k}"><h2>{k}　{n}　<small>已退回</small></h2><div class="views">'
        for f,title in pics:result+=f'<figure><a href="{f}"><img loading="lazy" src="{f}" alt="{title}"></a><figcaption>{title}</figcaption></figure>'
        result+='</div><dl>'
        for tag,body in [
          ('原画',art+'，原板与历史留档哈希一致。'),('可编辑源','旧版为可改参数和网格的 C++ 制作脚本。未找到该人独立的旧 Blender 原件。重建数据见下方。'),
          ('无发头模','制作中。'+face+'。'),('身体',f'制作中。旧无发名义身高 {HEIGHT[i]} mm。历史第 10 批带量体层，本次另行直接读取身体，完整性另验。'),
          ('头发','已退回。'+hair+'。'),('衣装与道具',dress+'见旧游戏，独立灰模未开始。'),
          ('旧骨骼与蒙皮','有 T 姿势、1 至 4 个权重和 92 对接口的复测，关节运动未验证。'),
          ('原动作与表情',motion+'。原程序另有眨眼、口型、眉眼和目光控制。未按动作规范验收。'),
          ('UE 当前路径',f'Residents.inl → TownLife::perform / {role}，Traveler{int(i<4)}.bin 供脸部数据。衣发和道具由 C++ 生成。脸部载入失败可退回旧代理。本次未启动设备。'),
          ('验收记录',f'<a href="{k}/heads.png">无发及带发八视图</a>　<a href="{k}/body.png">人台及游戏对照</a>　<a href="BodyProof/{k}.png">旧量体层复拍</a>　<a href="{k}/Archive.glb">重建分层网格</a>'),
          ('下一步',todo+'。')]:
            result+=f'<dt>{tag}</dt><dd>{body}</dd>'
        result+='</dl></section>'
    (base/'index.html').write_text(result+'''<footer>Archive.glb 内的 Runtime 节点是另一套人物，单独显示。<br>旧审阅仅有头部、发根和量体记录。此页不授予灰模、正式角色、动作或头显通过状态。</footer></main></html>''')
if __name__=='__main__':render()
