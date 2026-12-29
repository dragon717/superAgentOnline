"""Build an offline inspector from the files emitted by the two Metal probes."""
import base64,json,sys,statistics
from pathlib import Path
from html import escape

root=Path(sys.argv[1])
meta=json.loads((root/'metrics.json').read_text())
samples=json.loads((root/'callbacks.json').read_text())['samples']
items=meta['trials']
raw={r['name']:r for r in items}
cases=[
 ('002','镜面反射','002-ref 002-live','同一组三角形先建加速结构。右图允许镜面射线继续反射四次，检查两颗球互相映照的位置。'),
 ('003','蒙特卡洛路径追踪','003-ref 003-live','主射线遍历同一场景，沿余弦分布采样漫反射，光源来自环境。样本数增加，地面的噪声随之减小。'),
 ('005','顶点着色器','005-ref 005-live','用顶点程序改变网格位置，三角网拓扑保持不变。比较上下两条外轮廓。'),
 ('006','片元着色器','006-ref 006-live','顶点位置完全相同，只改变颜色条纹的频率。检查轮廓时，两张图的像素覆盖逐点一致。'),
 ('007','计算着色器','007-ref 007-live','每轮在两张 128 × 64 温度网格间交换读写。下方误差是每个网格点与 CPU 解的最大绝对差。'),
 ('008','网格着色器','008-ref 008-live','对象阶段筛选 78 个候选簇，网格阶段为每个通过的簇输出 6 或 12 个三角形。在回读图像中逐簇检查中心覆盖。'),
 ('009 · 010','前向与延迟渲染','009-live 010-live','同一份不透明三角面和四盏灯。延迟路径先写两个 8 位几何缓冲，再逐像素受光。两次绘制的 RGB 平均差为 %.4f / 255。'%raw['010-live']['meanRGBError']),
 ('011','几何缓冲附件','011-ref 011-live','两幅图来自同一次实际绘制的两个颜色目标。程序检查两个目标的有效像素位置逐点吻合。'),
 ('012','深度测试','012-ref 012-live','改变 Z 值的比较和写入条件。观察绿色三角形在交界处遮住红色的部分。'),
 ('013','模板测试','013-ref 013-live','先把一个三角形的覆盖区域写成模板值 1。第二次绘制只有在模板相等时才能写颜色。'),
 ('014','背面剔除','014-ref 014-live','两组三角形绕序相反。打开背面剔除后只剩当前正面。'),
 ('052','多重采样抗锯齿','052-ref 052-live','右图使用四倍多重采样渲染目标并解析到普通纹理。点图放大后检查斜边。'),
 ('054','MetalFX 空间放大','054-ref 054-live','同一张 320 × 160 输入纹理，两种路径都输出 640 × 320。右侧调用 MTLFXSpatialScaler。此处验证空间放大，未使用时间历史。'),
 ('062','GPU 粒子','062-ref 062-live','并行更新 65,536 个粒子的速度和位置。顶点着色器直接读取同一缓冲。每侧都对照 CPU 的第 30 步位置。'),
 ('077','顶点动画贴图','077-ref 077-live','把 80 个节点的 30 帧数据写入浮点纹理。顶点阶段插值两帧位置，再展开成带状几何。'),
 ('091 – 093','绘制调用、合批、实例化','091-live 092-live 093-live','同一画面包含 72 个对象。三种提交方式的输出字节完全一致。命令条数和整帧速度需要分别测量。'),
 ('095','多级渐远纹理','095-ref 095-live','GPU 从同一个颜色目标生成多级缩小纹理，片元程序显式采样指定层级。'),
 ('098','离屏渲染与复用','098-ref 098-live','把离屏颜色目标作为下一个绘制通道的输入。右图的片元程序重新计算采样位置。')
]
def snippet(row):
    notes=[]
    data=[('visible','可见簇'),('triangles','三角面'),('primaryRays','主射线'),('changedPixels','变化像素'),('draws','绘制提交'),('dispatches','计算分派')]
    for key,text in data:
        if key in row:notes.append(f'{text} {row[key]:,}')
    if 'maxError' in row:notes.append('最大误差 %.2g'%row['maxError'])
    return '　·　'.join(notes)
def panel(tag):
    row=raw[tag]
    file=base64.b64encode((root/(tag+'.png')).read_bytes()).decode()
    return f'''<figure><a href="#zoom" aria-label="放大{row["label"]}"><img alt="{row['label']}" src="data:image/png;base64,{file}" width="640" height="320"></a>
    <figcaption><b>{row['label']}</b><code>{row['gpuMs']:.4f} ms</code></figcaption><small>{snippet(row)}</small></figure>'''
body=[];nav=[]
for code,name,tags,note in cases:
    nav.append(f'<a href="#s{code[:3]}"><code>{code[:3]}</code>{name}</a>')
    figures=''.join(map(panel,tags.split()))
    body.append(f'<section id="s{code[:3]}"><h2><code>{code}</code>{name}</h2><p>{note}</p><div>{figures}</div></section>')
period=statistics.median(s['displayInterval']for s in samples)
p95=sorted(s['wallInterval']for s in samples)[int(len(samples)*.95)-1]
def curve(key):
    return ' '.join(f'{(i/179*1000):.2f},{172-min(159,s[key]*scale):.2f}' for i,s in enumerate(samples[:180]))
scale=150/max([17]+[min(40,s['wallInterval'])for s in samples])
nav.append('<a href="#s099"><code>099</code>显示与耗时</a>')
body.append(f'''<section id="s099"><h2><code>099 · 100</code>刷新回调与计算耗时</h2>
<p>预热 10 次后，记录 180 次屏幕同步回调。依次运行光栅化、布料、粗糙度实验，每项 60 次。蓝线是回调间隔，橙线是一次 256 × 128 软件绘制的 CPU 耗时。竖轴单位为毫秒。</p>
<svg viewBox="-45 0 1055 209" aria-label="回调间隔与实验绘制耗时">
<rect x="333" width="333" height="172" fill="#e3ebe6"/>
{''.join(f'<path stroke="#adbbb4" d="M0,{172-ms*scale}h1000"/><text x="-41" y="{177-ms*scale}">{ms:g}</text>' for ms in [0,8.33,16.67])}
<polyline fill="none" stroke-width="2.1" stroke="#08716d" points="{curve('wallInterval')}"/>
<polyline fill="none" stroke-width="2.1" stroke="#d37e32" points="{curve('cpuMs')}"/>
<text x="150" y="198">光栅化</text><text x="482" y="198">布料</text><text x="816" y="198">粗糙度</text>
</svg><p>显示时间戳间隔中位数为 {period:.2f} ms，应用实际收到回调的间隔 P95 为 {p95:.2f} ms。此项不改系统刷新设置，也不测量头显或 UE 的整帧速率。</p></section>''')
output=f'''<!doctype html><html lang="zh-Hans"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>木鸟领域 · Metal 技术试验</title>
<style>
*{{box-sizing:border-box}}html{{background:#f7f8f5;color:#183730;font:15px/1.65 'PingFang SC',sans-serif}}body{{margin:auto;max-width:1460px;display:grid;grid-template-columns:221px minmax(0,1fr);gap:32px;padding:0 34px}}
aside{{position:sticky;top:0;align-self:start;height:100dvh;overflow-y:auto;border-right:1px solid #cedbd6;padding:31px 6px 20px 0}}
aside b{{display:block;margin-bottom:19px;font-size:18px}}a{{text-decoration:none;color:inherit}}aside a{{display:block;color:#41635b;padding:6px 0;font-size:13px}}code{{font:12px Menlo,monospace;color:#0b7d65;font-variant-numeric:tabular-nums}}aside code{{margin-right:10px}}aside a:hover{{color:#00856d}}header{{padding:34px 0 19px}}h1{{margin:6px 0;font-size:32px}}p{{color:#4a655e;max-width:77ch;margin:.45em 0 1.3em}}h2{{display:flex;gap:18px;align-items:center;font-size:21px;margin:0}}h2 code{{font-size:16px}}section{{padding:24px 0;border-top:1px solid #cedbd6}}section>div{{display:flex;gap:16px}}figure{{margin:0;flex:1;min-width:0}}
img{{display:block;width:100%;height:auto;border-radius:10px;cursor:zoom-in}}figcaption{{display:flex;justify-content:space-between;gap:4px;flex-wrap:wrap;margin-top:9px;align-items:center}}small{{color:#60746c;font-size:12px}}dialog{{border:none;padding:0;width:min(96vw,1380px);background:none;overflow:visible}}dialog::backdrop{{background:#12261de6}}dialog img{{cursor:zoom-out}}dialog button{{position:absolute;top:12px;right:12px;background:white;font-size:19px;width:30px;height:30px;border:0;border-radius:50%;cursor:pointer}}
svg{{width:100%;max-height:310px}}svg text{{font-family:Menlo,'PingFang SC';font-size:14px;fill:#49635c}}
@media(max-width:925px){{body{{display:block;padding:0 16px}}aside{{display:none}}h1{{font-size:26px}}}}
@media(max-width:650px){{section>div{{display:grid}}}}
</style><body><aside><b>木鸟领域　/　实测</b>{''.join(nav)}</aside><main><header>
<code>{escape(meta['device'])}　 /　 640 × 320　 /　 METAL</code>
<h1>渲染管线的 21 项 GPU 试验</h1>
<p>按实验编号浏览原生程序回读的 37 张画面。点图放大。每次预热两轮，再取九轮 GPU 命令缓冲耗时的中位数，单位为毫秒。计时不含回读、压图和人机交互。末尾另列 099 与 100 的显示回调记录。</p></header>
{''.join(body)}</main><dialog id="zoom"><img alt=""><button aria-label="关闭">×</button></dialog>
<script>const d=document.querySelector('dialog');document.querySelectorAll('figure a').forEach(el=>el.onclick=e=>{{e.preventDefault();let i=el.querySelector('img');d.firstChild.src=i.src;d.firstChild.alt=i.alt;d.showModal()}});d.onclick=()=>d.close()</script></body></html>'''
(root/'Metal.html').write_text(output,encoding='utf-8')
print('Built Metal.html with',len(items),'frames and',len(samples),'display samples')
