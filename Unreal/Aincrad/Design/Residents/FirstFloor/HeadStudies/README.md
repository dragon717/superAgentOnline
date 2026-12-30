# 首层居民带发与无发三视图

[居民操作与复测](../../../../Docs/GM面板复验.md)　·　[脸型术语](../../../../Docs/角色规范/12-AF面部精调与术语.md)　·　[发束](../../../../Docs/角色规范/13-自然发束与定型.md)

Hair 是供核对发型和整体气质的带发三视图。Bare 是根据设计图推定的无发参考。两套均为三视图，K01 朝画面左转，其他七人朝右转。每格标定宽 724 像素。K01 带发图右侧末列少 1 像素，读取时保留真实宽度和所有原始测点。参考图用于观察设计和测量比例。

| 居民 | 造型重点 | 原图 | AF |
|---|---|---|---|
| A01 陶艺师 | 颊峰、圆润的颏底和前额偏分 | [无发](Bare/A01.png) ・ [带发](Hair/A01.png) | [精调](http://127.0.0.1:46186/residents/?id=A01&part=jaw&hair=off&compare=1) |
| A02 信使 | 眼裂、鼻翼和高马尾 | [无发](Bare/A02.png) ・ [带发](Hair/A02.png) | [精调](http://127.0.0.1:46186/residents/?id=A02&part=jaw&hair=off&compare=1) |
| A03 药师 | 卵形轮廓、唇峰和高发髻 | [无发](Bare/A03.png) ・ [带发](Hair/A03.png) | [精调](http://127.0.0.1:46186/residents/?id=A03&part=jaw&hair=off&compare=1) |
| A04 侦察员 | 下颌宽度、眉部疤痕与辫尾 | [无发](Bare/A04.png) ・ [带发](Hair/A04.png) | [精调](http://127.0.0.1:46186/residents/?id=A04&part=jaw&hair=off&compare=1) |
| K01 铁匠 | 耳下颌角、上睑和向左的侧面 | [无发](Bare/K01.png) ・ [带发](Hair/K01.png) | [精调](http://127.0.0.1:46186/residents/?id=K01&part=jaw&hair=off&compare=1) |
| K02 果商 | 颊面体积、窄下巴和发带 | [无发](Bare/K02.png) ・ [带发](Hair/K02.png) | [精调](http://127.0.0.1:46186/residents/?id=K02&part=jaw&hair=off&compare=1) |
| K03 卫队长 | 颏前点、下颌转折和前额大弧线 | [无发](Bare/K03.png) ・ [带发](Hair/K03.png) | [精调](http://127.0.0.1:46186/residents/?id=K03&part=jaw&hair=off&compare=1) |
| K04 乐师 | 眉头、下睑弧度和长发分层 | [无发](Bare/K04.png) ・ [带发](Hair/K04.png) | [精调](http://127.0.0.1:46186/residents/?id=K04&part=jaw&hair=off&compare=1) |

用[卫队长造型参照](../../../Characters/AF/ThreeViews/K03.png)对照肩甲和护手。认定建模效果应查看 AF 实际网格与第一层画面。[无发参考的生成记录](无发参考.md)保留设计来源。

## 从无发校准到带发复验

先选[本人参考](README.md)，再在[八人配方](../../../../Source/Aincrad/Play/AF/ResidentCards.inl)上调整。复建与运行验收见[第 11 节](../../../../Docs/角色规范/11-八位居民程序化建模与盲审.md)。

1. 关闭头发和材质，核对颅顶、眼球、睑缘、鼻翼和下颌转折。
2. 上色后检查眉底与毛流是否重合。移动眉峰，密度归零，再复位。
3. 恢复发型，检查扎点、散发、肩领避让与装饰。A03 的发饰、K01 的外翻发梢和 K04 的侧发层次仍可继续贴近设计图。
4. 对照[游戏适配](../../../../Docs/角色规范/05-居民表情与毛发.md)复查近远两档、眨眼、转头和试风。
