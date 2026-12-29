// Shared GM schema. Key, default, lower/upper bounds, slider step, button step,
// unit, simplified Chinese, traditional Chinese, English. Five rails per page.
SAO_ENV(hueShift,0,-45,45,1,3,Angle,"色相偏移","色相偏移","Hue shift")
SAO_ENV(saturation,1,.20,1.60,.01,.05,Percent,"饱和度","飽和度","Saturation")
SAO_ENV(valueGain,1,.35,1.65,.01,.05,Percent,"明度","明度","Brightness")
SAO_ENV(contrast,1,.60,1.40,.01,.05,Percent,"对比度","對比度","Contrast")
SAO_ENV(whiteK,6500,3500,9500,50,250,Kelvin,"白平衡","白平衡","White balance")

SAO_ENV(exposure,0,-2,2,.05,.25,Ev,"曝光补偿","曝光補償","Exposure")
SAO_ENV(localContrast,1,0,1.5,.01,.10,Percent,"局部对比度","局部對比度","Local contrast")
SAO_ENV(filmToe,.56,.20,.80,.01,.05,Percent,"暗部过渡","暗部過渡","Film toe")
SAO_ENV(filmSlope,.92,.55,1,.01,.05,Percent,"中间调斜率","中間調斜率","Film slope")
SAO_ENV(filmShoulder,.25,.05,.60,.01,.05,Percent,"高光过渡","高光過渡","Film shoulder")

SAO_ENV(azimuth,0,-180,180,1,10,Angle,"太阳方位偏移","太陽方位偏移","Sun azimuth offset")
SAO_ENV(keyGain,1,0,2,.01,.10,Percent,"主光强度","主光強度","Key light")
SAO_ENV(skyGain,.66,0,2,.01,.10,Percent,"天空光强度","天空光強度","Sky light")
SAO_ENV(balance,0,-2,2,.05,.25,Ev,"主光与补光光比","主光與補光光比","Key / fill balance")
SAO_ENV(sunAngle,1.1,.1,5.,.1,.2,DecimalAngle,"半影 · 光源张角","半影 · 光源張角","Penumbra angle")

SAO_ENV(diffuseGain,1,.25,1.5,.01,.05,Percent,"漫反射","漫反射","Diffuse")
SAO_ENV(bounceGain,1,0,2,.01,.10,Percent,"间接光","間接光","Indirect light")
SAO_ENV(aoRadius,140,15,300,5,15,Cm,"环境遮蔽半径","環境遮蔽半徑","AO radius")
SAO_ENV(cloudShade,.2,0,1,.01,.05,Percent,"云层遮光","雲層遮光","Cloud shadows")
#if AINCRAD_VISIONOS
SAO_ENV(shadowReach,24,4,36,1,2,Metre,"动态阴影距离","動態陰影距離","Shadow distance")
#else
SAO_ENV(shadowReach,120,20,180,5,10,Metre,"动态阴影距离","動態陰影距離","Shadow distance")
#endif

SAO_ENV(fogDensity,1,0,3,.01,.10,Percent,"高度雾密度","高度霧密度","Height fog")
SAO_ENV(fogStart,65,0,100,1,5,Metre,"起雾距离","起霧距離","Fog start")
SAO_ENV(volumetric,1,0,2,.01,.10,Percent,"体积雾消光","體積霧消光","Volume extinction")
SAO_ENV(shafts,1,0,2,.01,.10,Percent,"丁达尔光束","丁達爾光束","Light shafts")
SAO_ENV(scatterG,.64,0,.9,.01,.05,Fraction,"前向散射","前向散射","Forward scattering")

SAO_ENV(leafHue,0,-40,40,1,3,Angle,"树叶色相","樹葉色相","Leaf hue")
SAO_ENV(leafChroma,.77,0,1.5,.01,.05,Percent,"树叶饱和度","樹葉飽和度","Leaf saturation")
SAO_ENV(leafValue,.70,.2,1.4,.01,.05,Percent,"树叶明度","樹葉明度","Leaf brightness")
SAO_ENV(canopy,.58,0,1,.01,.05,Percent,"冠层遮蔽","冠層遮蔽","Canopy occlusion")
SAO_ENV(leafVar,1,0,2,.01,.10,Percent,"顶点色与叶色变化","頂點色與葉色變化","Leaf variation")

SAO_ENV(transmission,.62,0,1.6,.01,.05,Percent,"光线透射","光線透射","Transmission")
SAO_ENV(thicknessMap,1,0,2,.01,.10,Percent,"厚度图影响","厚度圖影響","Thickness map")
SAO_ENV(leafBack,1,.1,1.5,.01,.05,Percent,"叶背亮度","葉背亮度","Underside")
SAO_ENV(leafRough,.5,0,1,.01,.05,Percent,"叶面粗糙度","葉面粗糙度","Leaf roughness")
SAO_ENV(leafNormal,1,0,1.8,.01,.10,Percent,"叶脉法线","葉脈法線","Vein relief")

SAO_ENV(windSpeed,3.5,0,16,.1,.5,Mps,"风速","風速","Wind speed")
SAO_ENV(windBearing,35,0,360,1,15,Angle,"风吹向 · 北为零","風吹向 · 北為零","Wind toward · N = 0")
SAO_ENV(gust,.38,0,1,.01,.05,Percent,"阵风强度","陣風強度","Gust amplitude")
SAO_ENV(gustPeriod,7.5,1.5,20,.1,.5,Second,"阵风周期","陣風週期","Gust period")
SAO_ENV(shelter,.64,0,1,.01,.05,Percent,"林下避风","林下避風","Wind shelter")

SAO_ENV(branchBend,1,0,2,.01,.1,Percent,"枝梢摆幅","枝梢擺幅","Branch sway")
SAO_ENV(flutter,1,0,2,.01,.10,Percent,"叶片颤动","葉片顫動","Leaf flutter")
SAO_ENV(grassBend,1,0,2,.01,.10,Percent,"草浪摆幅","草浪擺幅","Grass sway")
SAO_ENV(reedBend,1,0,2,.01,.10,Percent,"芦苇摆幅","蘆葦擺幅","Reed sway")
SAO_ENV(windReach,76,16,140,2,8,Metre,"远景停摆距离","遠景停擺距離","Wind fade distance")

SAO_ENV(desktopFov,88,60,105,1,5,Angle,"桌面水平视场角","桌面水平視場角","Desktop field of view")
SAO_ENV(fogReach,115,30,180,5,10,Metre,"体积雾距离","體積霧距離","Volume distance")
SAO_ENV(leafReach,1,.60,1.2,.01,.05,Percent,"树冠可见距离","樹冠可見距離","Tree draw distance")
SAO_ENV(groundReach,1,.50,1.2,.01,.05,Percent,"地被可见距离","地被可見距離","Ground cover distance")
SAO_ENV(poseRate,60,15,60,15,15,Fps,"巨物姿态更新上限","巨物姿態更新上限","Giant pose limit")
