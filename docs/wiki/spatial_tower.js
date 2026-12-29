/**
 * 艾恩葛朗特百层 3D 爆炸拆解沙盘构建器。
 * 为什么这样构建：
 * 1) 严格复用 C++ Envelope.cpp 18 点半径曲线与 Geography.h 路网/水系真值；
 * 2) 增加倒锥浮空岩磐、外骨骼斜向立柱、红玉宫建筑尖塔与晴空/金暮/百层灯火三时段大气，摆脱积木蛋糕感；
 * 3) 用统一 sampleHillHeight 高程函数将 F01 地标与七树种 InstancedMesh 贴地放置，并隔离 F01 解剖态拾取列表防止隐身楼层拦截。
 */
import * as THREE from 'three';

const WORLD_SCALE = 1 / 625; // 5000m 基底半径映射为 8.0 三维单位

/** 按 Envelope.cpp 分段线性插值第 zeroBased (0..99) 层半径（米） */
export function interpolateFloorRadius(knots, zeroBased) {
  for (let k = 1; k < knots.length; k++) {
    const [i0, r0] = knots[k - 1];
    const [i1, r1] = knots[k];
    if (zeroBased <= i1) {
      return r0 + ((r1 - r0) * (zeroBased - i0)) / (i1 - i0);
    }
  }
  return knots[knots.length - 1][1];
}

/** 将 SAO 米制坐标 (x东, y北, z高) 转为 Three.js 微缩沙盘坐标 (X东, Y高, Z南) */
export function saoToMini(x, y, z = 0) {
  return new THREE.Vector3(x * WORLD_SCALE, z * WORLD_SCALE * 3.2, -y * WORLD_SCALE);
}

/** 根据不透明度按需切换材质透明与深度写入，避免不透明物体空走透明排序队列与破坏 Early-Z */
function setMaterialOpacity(mat, opacity, baseTransparent = false) {
  const op = Math.max(0, Math.min(1, opacity));
  const wantTransparent = baseTransparent || op < 0.99;
  if (mat.transparent !== wantTransparent) {
    mat.transparent = wantTransparent;
    mat.needsUpdate = true;
  }
  mat.opacity = op;
  mat.depthWrite = !wantTransparent || op > 0.65;
}

/** 生成程序化环城万家灯火 emissiveMap（高对比璀璨暖金窗格与拱廊灯带，让夜景真正点亮百层灯火） */
function createCityLightsTexture() {
  const canvas = document.createElement('canvas');
  canvas.width = 512;
  canvas.height = 32;
  const ctx = canvas.getContext('2d');
  ctx.fillStyle = '#000000';
  ctx.fillRect(0, 0, 512, 32);

  // 底层连贯暖金灯廊微光带，远景拉远时形成优雅的百层灯火光环
  const bandGrad = ctx.createLinearGradient(0, 8, 0, 26);
  bandGrad.addColorStop(0, 'rgba(255, 184, 88, 0.08)');
  bandGrad.addColorStop(0.5, 'rgba(255, 206, 122, 0.36)');
  bandGrad.addColorStop(1, 'rgba(255, 174, 76, 0.08)');
  ctx.fillStyle = bandGrad;
  ctx.fillRect(0, 8, 512, 18);

  // 确定性伪随机点亮高密度璀璨暖金/星蓝建筑灯窗，近景层次丰富
  let seed = 1337;
  const rand = () => {
    seed = (seed * 16807) % 2147483647;
    return (seed - 1) / 2147483646;
  };
  for (let x = 2; x < 510; x += 4) {
    if (rand() > 0.16) {
      const r = rand();
      ctx.fillStyle = r > 0.22 ? '#ffe1a6' : (r > 0.08 ? '#ffb75e' : '#9ee5ff');
      const w = rand() > 0.65 ? 3 : 2;
      const h = rand() > 0.45 ? 10 : 6;
      const y = 7 + Math.floor(rand() * 12);
      ctx.fillRect(x, y, w, h);
    }
  }
  const tex = new THREE.CanvasTexture(canvas);
  tex.wrapS = THREE.RepeatWrapping;
  tex.wrapT = THREE.ClampToEdgeWrapping;
  tex.repeat.set(6, 1);
  tex.colorSpace = THREE.SRGBColorSpace;
  return tex;
}

/** 构造贴地扁平立体曲线丝带（保持每一点真实 Y 高程，彻底告别 geometry.scale(1,sy,1) 压扁高程活埋星落溪） */
function createCurveRibbonGeometry(curve, segments, halfWidth, thickness = 0.03) {
  const pts = curve.getPoints(segments);
  const positions = [];
  const uvs = [];
  const indices = [];
  const up = new THREE.Vector3(0, 1, 0);
  const tangent = new THREE.Vector3();
  const side = new THREE.Vector3();

  for (let i = 0; i <= segments; i++) {
    const p = pts[i];
    const pPrev = pts[Math.max(0, i - 1)];
    const pNext = pts[Math.min(segments, i + 1)];
    tangent.subVectors(pNext, pPrev);
    tangent.y = 0;
    if (tangent.lengthSq() < 1e-6) tangent.set(1, 0, 0);
    else tangent.normalize();
    side.crossVectors(tangent, up).normalize().multiplyScalar(halfWidth);

    const lx = p.x - side.x, lz = p.z - side.z;
    const rx = p.x + side.x, rz = p.z + side.z;
    const yTop = p.y + thickness * 0.5;
    const yBot = p.y - thickness * 0.5;
    const v = i / segments;

    // 4 顶点每截面：0 左上、1 右上、2 右下、3 左下
    positions.push(lx, yTop, lz, rx, yTop, rz, rx, yBot, rz, lx, yBot, lz);
    uvs.push(0, v, 1, v, 1, v, 0, v);

    if (i < segments) {
      const a = i * 4;
      const b = (i + 1) * 4;
      // 顶面 + 左右侧面
      indices.push(a + 0, b + 0, a + 1, a + 1, b + 0, b + 1);
      indices.push(a + 1, b + 1, a + 2, a + 2, b + 1, b + 2);
      indices.push(a + 3, b + 3, a + 0, a + 0, b + 3, b + 0);
    }
  }
  const geo = new THREE.BufferGeometry();
  geo.setAttribute('position', new THREE.Float32BufferAttribute(positions, 3));
  geo.setAttribute('uv', new THREE.Float32BufferAttribute(uvs, 2));
  geo.setIndex(indices);
  geo.computeVertexNormals();
  return geo;
}

/** 生成底座指南针刻度贴图（N/S/E/W + 5km 标尺环） */
function createCompassTexture() {
  const size = 1024;
  const canvas = document.createElement('canvas');
  canvas.width = size;
  canvas.height = size;
  const ctx = canvas.getContext('2d');
  const cx = size / 2;
  const cy = size / 2;

  ctx.clearRect(0, 0, size, size);
  const grad = ctx.createRadialGradient(cx, cy, 40, cx, cy, size * 0.49);
  grad.addColorStop(0, 'rgba(236, 245, 252, 0.44)');
  grad.addColorStop(0.68, 'rgba(225, 239, 250, 0.26)');
  grad.addColorStop(1, 'rgba(225, 239, 250, 0.0)');
  ctx.fillStyle = grad;
  ctx.beginPath();
  ctx.arc(cx, cy, size * 0.49, 0, Math.PI * 2);
  ctx.fill();

  // 同心距离圈与精细刻度
  const rings = [0.22, 0.34, 0.43];
  ctx.strokeStyle = 'rgba(42, 96, 136, 0.34)';
  for (const rf of rings) {
    ctx.lineWidth = rf === 0.34 ? 2.4 : 1.2;
    ctx.beginPath();
    ctx.arc(cx, cy, size * rf, 0, Math.PI * 2);
    ctx.stroke();
  }

  for (let i = 0; i < 72; i++) {
    const a = (i / 72) * Math.PI * 2;
    const major = i % 6 === 0;
    const r0 = size * (major ? 0.325 : 0.333);
    const r1 = size * 0.348;
    ctx.strokeStyle = major ? 'rgba(32, 82, 120, 0.55)' : 'rgba(60, 110, 146, 0.28)';
    ctx.lineWidth = major ? 2 : 1;
    ctx.beginPath();
    ctx.moveTo(cx + Math.cos(a) * r0, cy + Math.sin(a) * r0);
    ctx.lineTo(cx + Math.cos(a) * r1, cy + Math.sin(a) * r1);
    ctx.stroke();
  }

  // 精致低调方位刻度（缩小字号、收拢半径，避免 F01 俯冲时被四边裁切或被迷宫塔底压住）
  ctx.font = '600 17px -apple-system, "PingFang SC", sans-serif';
  ctx.fillStyle = 'rgba(26, 74, 112, 0.52)';
  ctx.textAlign = 'center';
  ctx.textBaseline = 'middle';
  ctx.fillText('N', cx, cy - size * 0.375);
  ctx.fillText('S', cx, cy + size * 0.375);
  ctx.fillText('E', cx + size * 0.375, cy);
  ctx.fillText('W', cx - size * 0.375, cy);

  ctx.font = '500 15px ui-monospace, SFMono-Regular, monospace';
  ctx.fillStyle = 'rgba(46, 94, 130, 0.44)';
  ctx.fillText('R = 5.0 KM', cx, cy + size * 0.31);

  const tex = new THREE.CanvasTexture(canvas);
  tex.colorSpace = THREE.SRGBColorSpace;
  tex.anisotropy = 4;
  return tex;
}

/** 构造三时段晴空云海舞台（用 InstancedMesh 合并云朵以大幅减少 Draw Calls） */
export function createSkyAndClouds(scene) {
  const skyPresets = {
    day: {
      zenith: new THREE.Color('#3e8fd4'),
      mid: new THREE.Color('#8ec8f2'),
      horizon: new THREE.Color('#eaf4fc'),
      ground: new THREE.Color('#d2e4f2'),
      fog: new THREE.Color('#dfeef9'),
      fogDensity: 0.0058,
      sunColor: new THREE.Color('#fff7e8'),
      sunIntensity: 2.25,
      sunPos: new THREE.Vector3(26, 40, 22),
      hemiSky: new THREE.Color('#d8efff'),
      hemiGround: new THREE.Color('#bfcfbe'),
      hemiIntensity: 1.1,
      rimColor: new THREE.Color('#aed8f8'),
      rimIntensity: 0.65,
      cloudColor: new THREE.Color('#ffffff'),
      cloudOpacity: 0.78,
      emissiveLevel: 0.0,
    },
    dusk: {
      zenith: new THREE.Color('#284c7c'),
      mid: new THREE.Color('#7f7ea6'),
      horizon: new THREE.Color('#f4ba8e'),
      ground: new THREE.Color('#c89c8a'),
      fog: new THREE.Color('#e6c2a8'),
      fogDensity: 0.0064,
      sunColor: new THREE.Color('#ffbd7a'),
      sunIntensity: 2.55,
      sunPos: new THREE.Vector3(-34, 18, 24),
      hemiSky: new THREE.Color('#ffd4b0'),
      hemiGround: new THREE.Color('#6a6c82'),
      hemiIntensity: 0.85,
      rimColor: new THREE.Color('#95b7e8'),
      rimIntensity: 0.55,
      cloudColor: new THREE.Color('#ffe8d6'),
      cloudOpacity: 0.72,
      emissiveLevel: 0.55,
    },
    night: {
      zenith: new THREE.Color('#040914'),
      mid: new THREE.Color('#091529'),
      horizon: new THREE.Color('#142a48'),
      ground: new THREE.Color('#060d1a'),
      fog: new THREE.Color('#0b1a30'),
      fogDensity: 0.0052,
      sunColor: new THREE.Color('#6f9ed8'),
      sunIntensity: 0.55,
      sunPos: new THREE.Vector3(-24, 34, -24),
      hemiSky: new THREE.Color('#27476e'),
      hemiGround: new THREE.Color('#0b1220'),
      hemiIntensity: 0.34,
      rimColor: new THREE.Color('#4c85c7'),
      rimIntensity: 0.48,
      cloudColor: new THREE.Color('#264266'),
      cloudOpacity: 0.22,
      emissiveLevel: 2.35,
      starOpacity: 0.88,
      nightDarken: 0.38,
    },
  };

  skyPresets.day.starOpacity = 0.0;
  skyPresets.day.nightDarken = 1.0;
  skyPresets.dusk.starOpacity = 0.18;
  skyPresets.dusk.nightDarken = 0.82;
  let targetMood = 'day';
  let currentEmissive = 0.0;
  let currentNightDarken = 1.0;

  const skyGeo = new THREE.SphereGeometry(210, 32, 24);
  const skyMat = new THREE.ShaderMaterial({
    side: THREE.BackSide,
    depthWrite: false,
    uniforms: {
      uZenith: { value: skyPresets.day.zenith.clone() },
      uMid: { value: skyPresets.day.mid.clone() },
      uHorizon: { value: skyPresets.day.horizon.clone() },
      uGround: { value: skyPresets.day.ground.clone() },
    },
    vertexShader: `
      varying vec3 vPos;
      void main() {
        vPos = position;
        gl_Position = projectionMatrix * modelViewMatrix * vec4(position, 1.0);
      }
    `,
    fragmentShader: `
      uniform vec3 uZenith;
      uniform vec3 uMid;
      uniform vec3 uHorizon;
      uniform vec3 uGround;
      varying vec3 vPos;
      void main() {
        float h = normalize(vPos).y;
        vec3 col = mix(uGround, uHorizon, smoothstep(-0.24, 0.02, h));
        col = mix(col, uMid, smoothstep(0.02, 0.36, h));
        col = mix(col, uZenith, smoothstep(0.32, 0.86, h));
        gl_FragColor = vec4(col, 1.0);
      }
    `,
  });
  const skyDome = new THREE.Mesh(skyGeo, skyMat);
  scene.add(skyDome);

  // 彻底撤掉穿帮塑料扁飞碟云，改用柔和程序化径向羽化大气云海环 + 夜景璀璨 3D 星空
  const mistCanvas = document.createElement('canvas');
  mistCanvas.width = 512;
  mistCanvas.height = 512;
  const mctx = mistCanvas.getContext('2d');
  const mgrad = mctx.createRadialGradient(256, 256, 80, 256, 256, 252);
  mgrad.addColorStop(0, 'rgba(255,255,255,0)');
  mgrad.addColorStop(0.45, 'rgba(255,255,255,0.22)');
  mgrad.addColorStop(0.72, 'rgba(255,255,255,0.12)');
  mgrad.addColorStop(1, 'rgba(255,255,255,0)');
  mctx.fillStyle = mgrad;
  mctx.fillRect(0, 0, 512, 512);
  const mistTex = new THREE.CanvasTexture(mistCanvas);

  const cloudMat = new THREE.MeshBasicMaterial({
    map: mistTex,
    color: '#ffffff',
    transparent: true,
    opacity: 0.72,
    depthWrite: false,
    side: THREE.DoubleSide,
  });
  const mistGroup = new THREE.Group();
  const mistLayers = [
    { y: -5.4, scale: 56, speed: 0.012 },
    { y: -6.8, scale: 76, speed: -0.008 },
  ];
  const mistGeo = new THREE.PlaneGeometry(1, 1);
  const mistMeshes = mistLayers.map(cfg => {
    const m = new THREE.Mesh(mistGeo, cloudMat);
    m.rotation.x = -Math.PI / 2;
    m.position.y = cfg.y;
    m.scale.setScalar(cfg.scale);
    mistGroup.add(m);
    return { mesh: m, speed: cfg.speed };
  });
  scene.add(mistGroup);

  // 夜景深空星辰点阵（晴空时自动隐身，金暮微显，百层灯火夜全面点亮）
  const starCount = 420;
  const starPos = new Float32Array(starCount * 3);
  let sSeed = 9001;
  const srand = () => {
    sSeed = (sSeed * 16807) % 2147483647;
    return (sSeed - 1) / 2147483646;
  };
  for (let i = 0; i < starCount; i++) {
    const theta = srand() * Math.PI * 2;
    const phi = Math.acos(0.12 + srand() * 0.88);
    const r = 160 + srand() * 32;
    starPos[i * 3] = r * Math.sin(phi) * Math.cos(theta);
    starPos[i * 3 + 1] = r * Math.cos(phi);
    starPos[i * 3 + 2] = r * Math.sin(phi) * Math.sin(theta);
  }
  const starGeo = new THREE.BufferGeometry();
  starGeo.setAttribute('position', new THREE.BufferAttribute(starPos, 3));
  const starMat = new THREE.PointsMaterial({
    color: '#dceeff',
    size: 1.15,
    transparent: true,
    opacity: 0.0,
    depthWrite: false,
    sizeAttenuation: true,
  });
  const starField = new THREE.Points(starGeo, starMat);
  scene.add(starField);

  return {
    skyDome,
    setMood(mood) {
      if (skyPresets[mood]) targetMood = mood;
    },
    getMood() {
      return targetMood;
    },
    getEmissiveLevel() {
      return currentEmissive;
    },
    getNightDarken() {
      return currentNightDarken;
    },
    update(dt, lights) {
      for (const m of mistMeshes) {
        m.mesh.rotation.z += m.speed * dt;
      }

      const p = skyPresets[targetMood];
      const k = 1 - Math.exp(-5.0 * dt);
      skyMat.uniforms.uZenith.value.lerp(p.zenith, k);
      skyMat.uniforms.uMid.value.lerp(p.mid, k);
      skyMat.uniforms.uHorizon.value.lerp(p.horizon, k);
      skyMat.uniforms.uGround.value.lerp(p.ground, k);
      cloudMat.color.lerp(p.cloudColor, k);
      cloudMat.opacity += (p.cloudOpacity - cloudMat.opacity) * k;
      starMat.opacity += (p.starOpacity - starMat.opacity) * k;
      currentEmissive += (p.emissiveLevel - currentEmissive) * k;
      currentNightDarken += (p.nightDarken - currentNightDarken) * k;

      if (scene.fog) {
        scene.fog.color.lerp(p.fog, k);
        scene.fog.density += (p.fogDensity - scene.fog.density) * k;
      }
      if (lights) {
        lights.sun.color.lerp(p.sunColor, k);
        lights.sun.intensity += (p.sunIntensity - lights.sun.intensity) * k;
        lights.sun.position.lerp(p.sunPos, k);
        lights.hemi.color.lerp(p.hemiSky, k);
        lights.hemi.groundColor.lerp(p.hemiGround, k);
        lights.hemi.intensity += (p.hemiIntensity - lights.hemi.intensity) * k;
        lights.rim.color.lerp(p.rimColor, k);
        lights.rim.intensity += (p.rimIntensity - lights.rim.intensity) * k;
      }
    },
    dispose() {
      skyGeo.dispose();
      skyMat.dispose();
      mistGeo.dispose();
      mistTex.dispose();
      cloudMat.dispose();
      starGeo.dispose();
      starMat.dispose();
    },
  };
}

/**
 * 为每个 20 层文明组在其顶层平台生成实体微缩建筑剪影。
 * 为什么直接复用 civMaterials 并回传 extraMats：
 * 保证隔离聚焦某组文明时其余顶层建筑同步淡出，且右侧调色盘改色时建筑剪影即时响应。
 */
function buildCivilizationMotif(civ, radius, mats) {
  const g = new THREE.Group();
  const r = radius * 0.68;

  if (civ.motif === 'medieval') {
    const towerGeo = new THREE.CylinderGeometry(0.15, 0.2, 0.72, 10);
    const capGeo = new THREE.ConeGeometry(0.22, 0.36, 10);
    for (let i = 0; i < 6; i++) {
      const a = (i / 6) * Math.PI * 2 + 0.4;
      const tower = new THREE.Mesh(towerGeo, mats.rimMat);
      tower.position.set(Math.cos(a) * r, 0.36, Math.sin(a) * r);
      tower.castShadow = true;
      const cap = new THREE.Mesh(capGeo, mats.accentMat);
      cap.position.set(Math.cos(a) * r, 0.88, Math.sin(a) * r);
      g.add(tower, cap);
    }
  } else if (civ.motif === 'steam') {
    const gearRing = new THREE.Mesh(new THREE.TorusGeometry(r * 0.74, 0.11, 10, 36), mats.accentMat);
    gearRing.rotation.x = Math.PI / 2;
    gearRing.position.y = 0.24;
    g.add(gearRing);
    const stackGeo = new THREE.CylinderGeometry(0.11, 0.16, 0.92, 10);
    for (let i = 0; i < 8; i++) {
      const a = (i / 8) * Math.PI * 2;
      const stack = new THREE.Mesh(stackGeo, i % 2 === 0 ? mats.accentMat : mats.rimMat);
      stack.position.set(Math.cos(a) * r * 0.76, 0.46, Math.sin(a) * r * 0.76);
      stack.castShadow = true;
      g.add(stack);
    }
  } else if (civ.motif === 'xianxia') {
    const eavesGeo = new THREE.ConeGeometry(0.32, 0.14, 6);
    for (let i = 0; i < 5; i++) {
      const a = (i / 5) * Math.PI * 2 + 0.2;
      const h = 0.65 + (i % 3) * 0.28;
      const peak = new THREE.Mesh(new THREE.ConeGeometry(0.45, h, 7), mats.topMat);
      peak.position.set(Math.cos(a) * r * 0.72, h * 0.5, Math.sin(a) * r * 0.72);
      peak.castShadow = true;
      const eaves = new THREE.Mesh(eavesGeo, mats.rimMat);
      eaves.position.set(Math.cos(a) * r * 0.72, h + 0.06, Math.sin(a) * r * 0.72);
      g.add(peak, eaves);
    }
  } else if (civ.motif === 'underworld') {
    const pillarGeo = new THREE.BoxGeometry(0.08, 0.62, 0.08);
    const lintelGeo = new THREE.BoxGeometry(0.72, 0.09, 0.14);
    for (let i = 0; i < 6; i++) {
      const a = (i / 6) * Math.PI * 2;
      const arch = new THREE.Group();
      const p1 = new THREE.Mesh(pillarGeo, mats.accentMat);
      const p2 = new THREE.Mesh(pillarGeo, mats.accentMat);
      p1.position.set(-0.22, 0.31, 0);
      p2.position.set(0.22, 0.31, 0);
      const lintel = new THREE.Mesh(lintelGeo, mats.accentMat);
      lintel.position.set(0, 0.62, 0);
      arch.add(p1, p2, lintel);
      arch.position.set(Math.cos(a) * r * 0.78, 0, Math.sin(a) * r * 0.78);
      arch.rotation.y = -a + Math.PI / 2;
      g.add(arch);
    }
  } else if (civ.motif === 'citadel') {
    // 重塑第 100 层红玉宫建筑尖塔（多层八角列柱基台 + 镂空拱环 + 红玉晶核 + 层次收尖冠顶，告别交通锥感）
    const rubyMat = new THREE.MeshStandardMaterial({
      color: '#b83c4c',
      emissive: '#6e1624',
      emissiveIntensity: 0.25,
      roughness: 0.28,
      metalness: 0.22,
    });
    mats.extraMats.push(rubyMat);

    const plinth1 = new THREE.Mesh(new THREE.CylinderGeometry(r * 0.84, r * 0.96, 0.32, 8), mats.rimMat);
    plinth1.position.y = 0.16;
    const plinth2 = new THREE.Mesh(new THREE.CylinderGeometry(r * 0.68, r * 0.78, 0.28, 8), mats.accentMat);
    plinth2.position.y = 0.46;

    // 8 根外环象牙列柱与微缩尖拱
    const colGeo = new THREE.CylinderGeometry(0.045, 0.055, 0.78, 8);
    for (let i = 0; i < 8; i++) {
      const a = (i / 8) * Math.PI * 2;
      const col = new THREE.Mesh(colGeo, mats.rimMat);
      col.position.set(Math.cos(a) * r * 0.58, 0.94, Math.sin(a) * r * 0.58);
      col.castShadow = true;
      g.add(col);
    }
    const crownRing = new THREE.Mesh(new THREE.TorusGeometry(r * 0.58, 0.055, 8, 24), mats.rimMat);
    crownRing.rotation.x = Math.PI / 2;
    crownRing.position.y = 1.32;

    const rubySanctum = new THREE.Mesh(new THREE.CylinderGeometry(r * 0.38, r * 0.46, 0.88, 8), rubyMat);
    rubySanctum.position.y = 1.02;
    rubySanctum.castShadow = true;

    const eaves = new THREE.Mesh(new THREE.CylinderGeometry(r * 0.24, r * 0.50, 0.36, 8), mats.rimMat);
    eaves.position.y = 1.62;

    const finial = new THREE.Mesh(new THREE.ConeGeometry(r * 0.20, 0.98, 8), rubyMat);
    finial.position.y = 2.28;
    finial.castShadow = true;

    const starTip = new THREE.Mesh(new THREE.OctahedronGeometry(0.11, 0), mats.accentMat);
    starTip.position.y = 2.86;

    g.add(plinth1, plinth2, crownRing, rubySanctum, eaves, finial, starTip);
  }
  return g;
}

/** 构造 F01 起始之层精细实体微缩沙盘（修复地标/树木活埋、拱桥错位与 F02 天井洞口） */
function buildF01Diorama(towerData, healthLegend) {
  const group = new THREE.Group();
  group.name = 'F01Diorama';

  const pickables = [];
  const pinAnchors = [];
  const flowDots = [];

  const grassMat = new THREE.MeshStandardMaterial({ color: '#78b087', roughness: 0.84, metalness: 0.02 });
  const hillMat = new THREE.MeshStandardMaterial({ color: '#6ba27a', roughness: 0.86, metalness: 0.02 });
  const stoneMat = new THREE.MeshStandardMaterial({ color: '#ece6da', roughness: 0.68, metalness: 0.04 });
  const roofTerracotta = new THREE.MeshStandardMaterial({ color: '#c47652', roughness: 0.64, metalness: 0.05 });
  const darkRoof = new THREE.MeshStandardMaterial({ color: '#455a6e', roughness: 0.56, metalness: 0.14 });
  // 用高光透明反射替代 transmission，避免 WebGL 每帧空跑双倍 RenderTarget Pass 且防止水面透底穿帮
  const waterMat = new THREE.MeshPhysicalMaterial({
    color: '#3ea8cf',
    roughness: 0.14,
    metalness: 0.05,
    transparent: true,
    opacity: 0.88,
    clearcoat: 1.0,
    clearcoatRoughness: 0.1,
    envMapIntensity: 1.15,
  });
  const foamMat = new THREE.MeshStandardMaterial({ color: '#f2faff', roughness: 0.36, metalness: 0.0 });

  // 1) 山丘布局（经过坐标验算：显式避让南主城、南北主干道、三段瀑布槽谷与 L5 巨石拱门）
  const hills = [
    { x: -3.45, z: 2.35, sx: 2.25, sy: 0.48, sz: 1.95 },
    { x: 3.35, z: 1.75, sx: 2.20, sy: 0.44, sz: 1.90 },
    { x: -3.95, z: -1.85, sx: 2.15, sy: 0.72, sz: 2.10 },
    { x: 3.40, z: -2.65, sx: 2.35, sy: 0.66, sz: 2.20 },
    { x: -2.45, z: 4.55, sx: 1.35, sy: 0.56, sz: 1.15 }, // 星落溪源头西侧高崖，不掩埋瀑布本尊
    { x: 3.05, z: -4.95, sx: 2.05, sy: 0.58, sz: 1.80 },
  ];

  /** 统一 F01 微缩地表高程采样函数：所有树干与地标必须读此真值贴地摆放，彻底根治山丘活埋 */
  function sampleHillHeight(x, z) {
    let h = 0.06;
    for (const hl of hills) {
      const dx = (x - hl.x) / hl.sx;
      const dz = (z - hl.z) / hl.sz;
      const d2 = dx * dx + dz * dz;
      if (d2 < 1.0) {
        const surfaceY = 0.06 + hl.sy * Math.sqrt(1.0 - d2);
        if (surfaceY > h) h = surfaceY;
      }
    }
    return h;
  }

  const hillGeo = new THREE.SphereGeometry(1, 20, 14, 0, Math.PI * 2, 0, Math.PI * 0.5);
  for (const hl of hills) {
    const m = new THREE.Mesh(hillGeo, hillMat);
    m.scale.set(hl.sx, hl.sy, hl.sz);
    m.position.set(hl.x, 0.06, hl.z);
    m.receiveShadow = true;
    m.castShadow = true;
    group.add(m);
  }

  // 2) 南端半圆城墙（起始之城）
  const cityCenter = saoToMini(0, -4520, 0);
  const wallArc = new THREE.Mesh(new THREE.TorusGeometry(1.45, 0.085, 10, 32, Math.PI), stoneMat);
  wallArc.rotation.x = Math.PI / 2;
  wallArc.rotation.z = Math.PI;
  wallArc.position.set(cityCenter.x, 0.14, cityCenter.z + 0.15);
  wallArc.castShadow = true;
  group.add(wallArc);

  const wallTowerGeo = new THREE.CylinderGeometry(0.08, 0.1, 0.34, 8);
  for (let i = 0; i <= 6; i++) {
    const a = Math.PI + (i / 6) * Math.PI;
    const t = new THREE.Mesh(wallTowerGeo, stoneMat);
    t.position.set(cityCenter.x + Math.cos(a) * 1.45, 0.22, cityCenter.z + 0.15 + Math.sin(a) * 1.45);
    t.castShadow = true;
    group.add(t);
  }

  // 3) 真实南北主干道（使用保高程贴地丝带，杜绝 geometry.scale 压扁高程埋入地表）
  const roadPts = towerData.f01Route.map(([x, y]) => {
    const p = saoToMini(x, y, 0);
    p.y = sampleHillHeight(p.x, p.z) + 0.035;
    return p;
  });
  const roadCurve = new THREE.CatmullRomCurve3(roadPts);
  const roadGeo = createCurveRibbonGeometry(roadCurve, 96, 0.08, 0.028);
  const roadMesh = new THREE.Mesh(
    roadGeo,
    new THREE.MeshStandardMaterial({ color: '#e6d8be', roughness: 0.85, metalness: 0.0 })
  );
  roadMesh.receiveShadow = true;
  group.add(roadMesh);

  // 4) 星落溪三段梯级瀑布与蜿蜒水系（严格保持真实高程落差，与三段水幕和动线光点严丝合缝）
  const riverPts = towerData.f01River.map(([x, y, z]) => {
    const mx = (x - 157) * WORLD_SCALE * 3.4 + 157 * WORLD_SCALE;
    const mz = -y * WORLD_SCALE;
    const my = Math.max(sampleHillHeight(mx, mz) + 0.035, 0.08 + z * 0.013);
    return new THREE.Vector3(mx, my, mz);
  });
  const riverCurve = new THREE.CatmullRomCurve3(riverPts);
  const riverGeo = createCurveRibbonGeometry(riverCurve, 64, 0.145, 0.036);
  const riverMesh = new THREE.Mesh(riverGeo, waterMat);
  group.add(riverMesh);

  // 三段白色阶梯水幕小模型（精准贴合对应落差点）
  [0.08, 0.30, 0.56].forEach((u, idx) => {
    const pt = riverCurve.getPoint(u);
    const fall = new THREE.Mesh(new THREE.BoxGeometry(0.32 + idx * 0.05, 0.22, 0.07), foamMat);
    fall.position.set(pt.x, pt.y + 0.05, pt.z);
    fall.rotation.y = 0.28;
    group.add(fall);
  });

  // 东北翡翠大湖水面釉片
  const lakeCenter = new THREE.Vector3(2.15, 0.08, 4.25);
  const lake = new THREE.Mesh(new THREE.CylinderGeometry(1.08, 1.08, 0.05, 28), waterMat);
  lake.scale.set(1.26, 1, 0.86);
  lake.position.copy(lakeCenter);
  group.add(lake);

  // 沿南北主干道与星落溪添加柔和叙事动线光点
  const flowDotGeo = new THREE.SphereGeometry(0.065, 10, 8);
  const roadDotMat = new THREE.MeshBasicMaterial({ color: '#f7c552' });
  const riverDotMat = new THREE.MeshBasicMaterial({ color: '#b4f0ff' });
  for (let i = 0; i < 4; i++) {
    const m = new THREE.Mesh(flowDotGeo, roadDotMat);
    group.add(m);
    flowDots.push({ mesh: m, curve: roadCurve, phase: i / 4, speed: 0.055, lift: 0.12 });
  }
  for (let i = 0; i < 3; i++) {
    const m = new THREE.Mesh(flowDotGeo, riverDotMat);
    group.add(m);
    flowDots.push({ mesh: m, curve: riverCurve, phase: i / 3, speed: 0.11, lift: 0.09 });
  }

  // 5) 合并 45 棵七树种微缩树木为 2 个 InstancedMesh，全部按 sampleHillHeight 精确贴地站立
  const treeColors = ['#5b9b6a', '#cf6447', '#dfb243', '#e29db1', '#48885e'];
  const trunkMat = new THREE.MeshStandardMaterial({ color: '#785e49', roughness: 0.9 });
  const crownMat = new THREE.MeshStandardMaterial({ color: '#ffffff', roughness: 0.72 });
  const crownGeo = new THREE.DodecahedronGeometry(0.14, 0);
  const trunkGeo = new THREE.CylinderGeometry(0.025, 0.036, 0.18, 6);
  const groveCenters = [
    [-1.25, 5.25], [-2.35, 3.65], [1.65, 3.20], [-2.65, 1.15], [2.25, 0.55],
    [-1.85, -2.05], [1.95, -2.25], [-0.95, -4.15], [1.45, -4.85],
  ];
  const treeCount = groveCenters.length * 5;
  const trunkInst = new THREE.InstancedMesh(trunkGeo, trunkMat, treeCount);
  const crownInst = new THREE.InstancedMesh(crownGeo, crownMat, treeCount);
  crownInst.castShadow = true;

  const _tm = new THREE.Matrix4();
  const _tq = new THREE.Quaternion();
  const _tp = new THREE.Vector3();
  const _ts = new THREE.Vector3();
  const _tc = new THREE.Color();
  let tIdx = 0;
  groveCenters.forEach(([gx, gz], gIdx) => {
    for (let k = 0; k < 5; k++) {
      const a = (k / 5) * Math.PI * 2 + gIdx;
      const dist = 0.25 + (k % 3) * 0.22;
      const tx = gx + Math.cos(a) * dist;
      const tz = gz + Math.sin(a) * dist;
      const groundY = sampleHillHeight(tx, tz);
      const sc = 0.82 + ((gIdx + k) % 3) * 0.24;

      _tp.set(tx, groundY + 0.08, tz);
      _ts.set(1, 1, 1);
      _tm.compose(_tp, _tq, _ts);
      trunkInst.setMatrixAt(tIdx, _tm);

      _tp.set(tx, groundY + 0.21 + sc * 0.05, tz);
      _ts.setScalar(sc);
      _tm.compose(_tp, _tq, _ts);
      crownInst.setMatrixAt(tIdx, _tm);
      crownInst.setColorAt(tIdx, _tc.set(treeColors[(gIdx + k) % treeColors.length]));
      tIdx++;
    }
  });
  trunkInst.instanceMatrix.needsUpdate = true;
  crownInst.instanceMatrix.needsUpdate = true;
  if (crownInst.instanceColor) crownInst.instanceColor.needsUpdate = true;
  group.add(trunkInst, crownInst);

  // 6) 十大地标可交互微缩模型（桥精准对齐主干道跨河交点 [0.25, 4.51]，全部按地表高程贴地放立）
  const landmarkLayoutOverrides = {
    'f01-plaza': [0, 7.22],
    'f01-palace': [0, 6.46],
    'f01-market': [1.02, 6.72],
    'f01-meadow': [-0.92, 5.42],
    'f01-waterfall': [-1.18, 4.58],
    'f01-bridge': [0.25, 4.51],
    'f01-giants': [1.22, 4.60],
    'f01-lake': [2.25, 4.18],
    'f01-arch-islands': [-1.62, -0.78],
    'f01-maze-stair': [0, -7.25],
  };

  const ringGeo = new THREE.TorusGeometry(0.36, 0.032, 8, 28);
  const landmarkEntries = new Map();

  for (const lm of towerData.f01Landmarks) {
    const [lx, lz] = landmarkLayoutOverrides[lm.id] || [lm.pos[0] * WORLD_SCALE, -lm.pos[1] * WORLD_SCALE];
    const groundY = sampleHillHeight(lx, lz);
    const lmGroup = new THREE.Group();
    lmGroup.position.set(lx, groundY + 0.02, lz);

    const statusHex = healthLegend?.[lm.status]?.color || '#0e7c7b';
    const ringMat = new THREE.MeshStandardMaterial({ color: statusHex, roughness: 0.34, metalness: 0.14 });
    const badgeRing = new THREE.Mesh(ringGeo, ringMat);
    badgeRing.rotation.x = Math.PI / 2;
    badgeRing.position.y = 0.03;
    lmGroup.add(badgeRing);

    let pinY = 0.72;
    if (lm.kind === 'plaza') {
      const disk = new THREE.Mesh(new THREE.CylinderGeometry(0.34, 0.38, 0.08, 24), stoneMat);
      const crystal = new THREE.Mesh(
        new THREE.OctahedronGeometry(0.16, 0),
        new THREE.MeshPhysicalMaterial({ color: '#39aef2', roughness: 0.14, clearcoat: 1.0 })
      );
      crystal.scale.set(0.7, 1.55, 0.7);
      crystal.position.y = 0.34;
      lmGroup.add(disk, crystal);
      pinY = 0.78;
    } else if (lm.kind === 'palace') {
      const hall = new THREE.Mesh(new THREE.BoxGeometry(0.56, 0.32, 0.42), stoneMat);
      hall.position.y = 0.16;
      const dome = new THREE.Mesh(new THREE.SphereGeometry(0.24, 18, 12, 0, Math.PI * 2, 0, Math.PI * 0.55), darkRoof);
      dome.position.y = 0.32;
      const sideGeo = new THREE.SphereGeometry(0.13, 14, 10, 0, Math.PI * 2, 0, Math.PI * 0.55);
      const side1 = new THREE.Mesh(sideGeo, darkRoof);
      side1.position.set(-0.24, 0.28, 0);
      const side2 = new THREE.Mesh(sideGeo, darkRoof);
      side2.position.set(0.24, 0.28, 0);
      lmGroup.add(hall, dome, side1, side2);
      pinY = 0.85;
    } else if (lm.kind === 'market') {
      const hGeo = new THREE.BoxGeometry(0.18, 0.16, 0.18);
      const rGeo = new THREE.ConeGeometry(0.15, 0.12, 4);
      for (let m = 0; m < 4; m++) {
        const house = new THREE.Mesh(hGeo, stoneMat);
        const roof = new THREE.Mesh(rGeo, roofTerracotta);
        const ox = (m % 2 - 0.5) * 0.26;
        const oz = (Math.floor(m / 2) - 0.5) * 0.26;
        house.position.set(ox, 0.08, oz);
        roof.position.set(ox, 0.22, oz);
        roof.rotation.y = Math.PI / 4;
        lmGroup.add(house, roof);
      }
      pinY = 0.65;
    } else if (lm.kind === 'forest') {
      const bigTrunk = new THREE.Mesh(new THREE.CylinderGeometry(0.06, 0.1, 0.38, 8), trunkMat);
      bigTrunk.position.y = 0.19;
      const bigCrown = new THREE.Mesh(
        new THREE.DodecahedronGeometry(0.28, 1),
        new THREE.MeshStandardMaterial({ color: '#d46446', roughness: 0.66 })
      );
      bigCrown.position.y = 0.48;
      lmGroup.add(bigTrunk, bigCrown);
      pinY = 0.92;
    } else if (lm.kind === 'waterfall') {
      const cliff = new THREE.Mesh(new THREE.BoxGeometry(0.56, 0.52, 0.36), new THREE.MeshStandardMaterial({ color: '#879197', roughness: 0.85 }));
      cliff.position.y = 0.26;
      const curtain = new THREE.Mesh(new THREE.BoxGeometry(0.38, 0.50, 0.09), foamMat);
      curtain.position.set(0, 0.25, 0.19);
      lmGroup.add(cliff, curtain);
      pinY = 0.88;
    } else if (lm.kind === 'bridge') {
      // 桥沿南北道路跨河对齐摆放
      const bridgeGrp = new THREE.Group();
      bridgeGrp.rotation.y = Math.PI / 2 - 0.14;
      const span = new THREE.Mesh(new THREE.BoxGeometry(0.56, 0.08, 0.22), stoneMat);
      span.position.y = 0.18;
      const pierGeo = new THREE.BoxGeometry(0.09, 0.18, 0.22);
      for (const px of [-0.22, 0, 0.22]) {
        const pier = new THREE.Mesh(pierGeo, stoneMat);
        pier.position.set(px, 0.09, 0);
        bridgeGrp.add(pier);
      }
      bridgeGrp.add(span);
      lmGroup.add(bridgeGrp);
      pinY = 0.62;
    } else if (lm.kind === 'giants') {
      const g1 = new THREE.Mesh(new THREE.BoxGeometry(0.22, 0.36, 0.18), new THREE.MeshStandardMaterial({ color: '#70635a', roughness: 0.72 }));
      g1.position.set(-0.12, 0.18, 0);
      const g2 = new THREE.Mesh(new THREE.BoxGeometry(0.20, 0.52, 0.22), new THREE.MeshStandardMaterial({ color: '#87766a', roughness: 0.72 }));
      g2.position.set(0.14, 0.26, 0.06);
      lmGroup.add(g1, g2);
      pinY = 0.90;
    } else if (lm.kind === 'lake') {
      const pavilion = new THREE.Mesh(new THREE.CylinderGeometry(0.16, 0.18, 0.12, 12), stoneMat);
      pavilion.position.y = 0.08;
      const beacon = new THREE.Mesh(new THREE.OctahedronGeometry(0.11), waterMat);
      beacon.position.y = 0.28;
      lmGroup.add(pavilion, beacon);
      pinY = 0.68;
    } else if (lm.kind === 'islands') {
      const arch = new THREE.Mesh(
        new THREE.TorusGeometry(0.38, 0.09, 10, 20, Math.PI),
        new THREE.MeshStandardMaterial({ color: '#8d9699', roughness: 0.8 })
      );
      arch.position.y = 0.14;
      const floatRock = new THREE.Mesh(new THREE.ConeGeometry(0.22, 0.36, 6), new THREE.MeshStandardMaterial({ color: '#72967c', roughness: 0.78 }));
      floatRock.rotation.x = Math.PI;
      floatRock.position.set(0.34, 0.72, -0.1);
      const floatTop = new THREE.Mesh(new THREE.CylinderGeometry(0.22, 0.2, 0.06, 6), grassMat);
      floatTop.position.set(0.34, 0.92, -0.1);
      lmGroup.add(arch, floatRock, floatTop);
      pinY = 1.18;
    } else if (lm.kind === 'maze') {
      const mazeTower = new THREE.Mesh(
        new THREE.CylinderGeometry(0.46, 0.5, 0.92, 24),
        new THREE.MeshStandardMaterial({ color: '#d9d3c7', roughness: 0.66 })
      );
      mazeTower.position.y = 0.46;
      const stairCore = new THREE.Mesh(
        new THREE.BoxGeometry(0.18, 1.92, 0.24),
        new THREE.MeshStandardMaterial({ color: '#2b82bd', roughness: 0.32, metalness: 0.15 })
      );
      stairCore.position.y = 0.96;
      lmGroup.add(mazeTower, stairCore);
      pinY = 2.12;
    }

    const hit = new THREE.Mesh(
      new THREE.CylinderGeometry(0.46, 0.46, Math.max(0.75, pinY), 12),
      new THREE.MeshBasicMaterial({ visible: false })
    );
    hit.position.y = Math.max(0.35, pinY * 0.45);
    hit.userData = { pickType: 'landmark', id: lm.id, data: lm };
    lmGroup.add(hit);
    pickables.push(hit);

    lmGroup.traverse(obj => {
      if (obj.isMesh && obj !== hit) {
        obj.castShadow = true;
        obj.receiveShadow = true;
      }
    });

    group.add(lmGroup);
    landmarkEntries.set(lm.id, { group: lmGroup, ringMat, baseY: groundY + 0.02 });
    pinAnchors.push({
      id: lm.id,
      type: 'landmark',
      title: lm.name,
      badge: lm.tag,
      status: lm.status,
      obj: lmGroup,
      offsetY: pinY,
    });
  }

  // 7) 真实北端开洞的半透明 F02.Plate 天顶层板（用 Shape + Hole 在北塔 (0, -7.25) 精准开矩形洞，消除中心错洞与 Z-fighting）
  const f02Canopy = new THREE.Group();
  const plateShape = new THREE.Shape();
  plateShape.absarc(0, 0, 7.92, 0, Math.PI * 2, false);
  // 绕 X 轴旋 -π/2 后，2D 局部 (x, y) 映射到 3D (x, 0, -y)，因此 (0, +7.25) 正好落于世界 (0, 1.95, -7.25)
  const hole = new THREE.Path();
  const hx = 0.34;
  const hy = 0.42;
  hole.moveTo(-hx, 7.25 - hy);
  hole.lineTo(hx, 7.25 - hy);
  hole.lineTo(hx, 7.25 + hy);
  hole.lineTo(-hx, 7.25 + hy);
  hole.closePath();
  plateShape.holes.push(hole);

  const f02PlateMat = new THREE.MeshPhysicalMaterial({
    color: '#e5f2fb',
    roughness: 0.24,
    metalness: 0.04,
    transparent: true,
    opacity: 0.0,
    depthWrite: false,
    side: THREE.DoubleSide,
  });
  const f02Plate = new THREE.Mesh(new THREE.ShapeGeometry(plateShape, 64), f02PlateMat);
  f02Plate.rotation.x = -Math.PI / 2;
  f02Plate.position.y = 1.95;

  // 北端天井框线，沿洞口外沿微凸，无 Z-fighting
  const frameMat = new THREE.MeshStandardMaterial({
    color: '#2579b3',
    roughness: 0.35,
    transparent: true,
    opacity: 0.0,
    depthWrite: false,
  });
  const borderEdges = [
    [0, 7.25 - hy, hx * 2 + 0.08, 0.08],
    [0, 7.25 + hy, hx * 2 + 0.08, 0.08],
    [-hx, 7.25, 0.08, hy * 2],
    [hx, 7.25, 0.08, hy * 2],
  ];
  for (const [bx, bz2d, bw, bd] of borderEdges) {
    const bar = new THREE.Mesh(new THREE.BoxGeometry(bw, 0.08, bd), frameMat);
    bar.position.set(bx, 1.96, -bz2d);
    f02Canopy.add(bar);
  }
  f02Canopy.add(f02Plate);

  group.visible = false;
  f02Canopy.visible = false;
  return { group, f02Canopy, f02PlateMat, frameMat, pickables, pinAnchors, landmarkEntries, flowDots };
}

/** 构造风格化倒锥浮空岩磐（Hanging Rock Keel），赋予浮游城标志性悬空剪影 */
function buildFloatingRockKeel() {
  const geo = new THREE.ConeGeometry(7.92, 4.6, 28, 6);
  // 倒置圆锥使宽口贴合 F01 底部，尖端朝下悬空
  geo.rotateX(Math.PI);
  const pos = geo.attributes.position;
  for (let i = 0; i < pos.count; i++) {
    const x = pos.getX(i);
    const y = pos.getY(i);
    const z = pos.getZ(i);
    // 顶部接口保持平整圆环，下方岩壁施加确定性岩石褶皱微扰
    const t = THREE.MathUtils.clamp((2.3 - y) / 4.6, 0, 1);
    if (t > 0.06 && t < 0.96) {
      const a = Math.atan2(z, x);
      const bump = 1 + (Math.sin(a * 5 + y * 1.3) * 0.06 + Math.cos(a * 9 - y * 2.1) * 0.035) * t;
      pos.setXYZ(i, x * bump, y, z * bump);
    }
  }
  geo.computeVertexNormals();
  const mat = new THREE.MeshStandardMaterial({
    color: '#939da3',
    roughness: 0.88,
    metalness: 0.06,
    flatShading: true,
  });
  const keel = new THREE.Mesh(geo, mat);
  keel.position.y = -2.38;
  keel.castShadow = true;
  keel.receiveShadow = true;
  return keel;
}

/**
 * 构建完整的百层艾恩葛朗特 3D 沙盘控制器
 */
export function createTowerWorld(data) {
  const root = new THREE.Group();
  root.name = 'AincradTowerWorld';

  const towerData = data.tower;
  const knots = towerData.radiusKnots;
  const civs = towerData.civilizations;
  const healthLegend = data.brain?.healthLegend || {};

  const pickables = [];
  const floorEntries = [];
  const civGroups = new Map();
  const civLabelAnchors = [];

  // 1) 轻盈透明罗盘刻度环（取代厚重纯白蛋糕托盘）
  const compassTex = createCompassTexture();
  const compassPlane = new THREE.Mesh(
    new THREE.PlaneGeometry(25.2, 25.2),
    new THREE.MeshBasicMaterial({ map: compassTex, transparent: true, depthWrite: false, opacity: 0.92 })
  );
  compassPlane.rotation.x = -Math.PI / 2;
  compassPlane.position.y = -5.15;
  root.add(compassPlane);

  // 2) 艾恩葛朗特底部倒锥浮空岩磐
  const rockKeel = buildFloatingRockKeel();
  root.add(rockKeel);

  // 3) 中心半透明骨柱（爆炸时显现垂直结构骨架）
  const spineMat = new THREE.MeshStandardMaterial({
    color: '#b9d1e3',
    roughness: 0.35,
    metalness: 0.16,
    transparent: true,
    opacity: 0.42,
    depthWrite: false,
  });
  const centralSpine = new THREE.Mesh(new THREE.CylinderGeometry(0.16, 0.34, 1, 16), spineMat);
  root.add(centralSpine);

  // 4) 共享万家灯火纹理与五大文明材质集（记录原始基色供百层灯火夜景压暗石体凸显璀璨暖光）
  const cityLightsTex = createCityLightsTexture();
  const civMaterials = new Map();
  for (const civ of civs) {
    const baseTop = new THREE.Color(civ.color);
    const baseRim = new THREE.Color(civ.rimColor || '#e5ded0');
    const baseAccent = new THREE.Color(civ.accentColor || '#c9a268');
    const topMat = new THREE.MeshStandardMaterial({
      color: baseTop.clone(),
      roughness: 0.68,
      metalness: 0.06,
    });
    const rimMat = new THREE.MeshStandardMaterial({
      color: baseRim.clone(),
      roughness: 0.58,
      metalness: 0.10,
      emissive: new THREE.Color('#ffca72'),
      emissiveMap: cityLightsTex,
      emissiveIntensity: 0.0,
    });
    const accentMat = new THREE.MeshStandardMaterial({
      color: baseAccent.clone(),
      roughness: 0.44,
      metalness: 0.22,
      emissive: new THREE.Color('#ffba5a'),
      emissiveIntensity: 0.0,
    });
    const grooveMat = new THREE.MeshStandardMaterial({
      color: '#4e5b68',
      roughness: 0.85,
      metalness: 0.12,
    });
    civMaterials.set(civ.id, { topMat, rimMat, accentMat, grooveMat, baseTop, baseRim, baseAccent, extraMats: [] });
    civGroups.set(civ.id, []);
  }

  // 5) 100 层建筑圆盘 + 深阴影凹槽 + 结构腰带护圈 + 外骨骼斜肋立柱（16 道）
  const girdleFloors = new Set([6, 15, 25, 34, 44, 53, 60, 69, 72, 81, 89, 95]);
  const strutGeo = new THREE.BoxGeometry(0.065, 0.17, 0.09);

  for (let i = 0; i < 100; i++) {
    const floorNum = i + 1;
    const rMeters = interpolateFloorRadius(knots, i);
    const radius = rMeters * WORLD_SCALE;
    const civ = civs.find(c => floorNum >= c.floorStart && floorNum <= c.floorEnd) || civs[0];
    const mats = civMaterials.get(civ.id);

    const floorGroup = new THREE.Group();
    const slabH = i === 0 ? 0.18 : 0.102;

    // 实体楼层圆盘
    const slabGeo = new THREE.CylinderGeometry(radius, radius * 0.992, slabH, 48, 1, false);
    const slab = new THREE.Mesh(slabGeo, [mats.rimMat, mats.topMat, mats.rimMat]);
    slab.castShadow = i % 3 === 0;
    slab.receiveShadow = true;
    slab.userData = { pickType: 'civ', id: civ.id, floorNum, data: civ };
    floorGroup.add(slab);
    pickables.push(slab);

    // 层间深色阴影缩进环（强化建筑立体咬合，告别塑料叠饼感）
    if (i > 0) {
      const groove = new THREE.Mesh(
        new THREE.CylinderGeometry(radius * 0.945, radius * 0.955, 0.068, 36),
        mats.grooveMat
      );
      groove.position.y = -slabH * 0.8;
      floorGroup.add(groove);
    }

    // 结构腰带与外廓斜柱（每 5 层与腰带层布置，构筑清晰浮游城外骨骼肌理）
    if (girdleFloors.has(i) || i === 0 || i % 10 === 0) {
      const collar = new THREE.Mesh(
        new THREE.TorusGeometry(radius + 0.055, i === 0 ? 0.075 : 0.042, 8, 48),
        mats.accentMat
      );
      collar.rotation.x = Math.PI / 2;
      collar.position.y = -slabH * 0.18;
      floorGroup.add(collar);
    }
    if (i > 0 && i % 4 === 0 && i < 98) {
      const ribCount = 12;
      const ribs = new THREE.InstancedMesh(strutGeo, mats.rimMat, ribCount);
      const rm = new THREE.Matrix4();
      const rq = new THREE.Quaternion();
      const rp = new THREE.Vector3();
      const rs = new THREE.Vector3(1, 1, 1);
      const eul = new THREE.Euler();
      for (let k = 0; k < ribCount; k++) {
        const a = (k / ribCount) * Math.PI * 2 + (civ.index * 0.13);
        rp.set(Math.cos(a) * (radius + 0.02), -0.02, Math.sin(a) * (radius + 0.02));
        eul.set(0, -a, 0.16);
        rq.setFromEuler(eul);
        rm.compose(rp, rq, rs);
        ribs.setMatrixAt(k, rm);
      }
      ribs.instanceMatrix.needsUpdate = true;
      floorGroup.add(ribs);
    }

    // 在每组文明的标志顶层（L20/40/60/80/100）摆放复用材质的专属微缩建筑剪影
    if (floorNum === civ.floorEnd) {
      const motifGroup = buildCivilizationMotif(civ, radius, mats);
      motifGroup.position.y = slabH * 0.5;
      floorGroup.add(motifGroup);
      civLabelAnchors.push({
        id: civ.id,
        type: 'civ',
        civ,
        floorIndex: i,
        radius,
        obj: floorGroup,
      });
    }

    const baseY = i * 0.175;
    floorGroup.position.y = baseY;
    root.add(floorGroup);

    const entry = {
      index: i,
      floorNum,
      radius,
      civ,
      group: floorGroup,
      baseY,
      targetY: baseY,
      targetScale: 1.0,
    };
    floorEntries.push(entry);
    civGroups.get(civ.id).push(entry);
  }

  // 6) 构建 F01 精细微缩沙盘 + 独立升降淡入的 F02 天井
  const f01Diorama = buildF01Diorama(towerData, healthLegend);
  floorEntries[0].group.add(f01Diorama.group);
  f01Diorama.group.position.y = 0.09;
  floorEntries[0].group.add(f01Diorama.f02Canopy);

  const state = {
    explode: 0.16,
    targetExplode: 0.16,
    selectedCivId: null,
    selectedLandmarkId: null,
    hoveredMeta: null,
    f01Open: false,
    f01Scale: 0.001,
    f02Alpha: 0.0,
    animating: true,
    emissiveLevel: 0.0,
    nightDarken: 1.0,
  };

  function refreshTargets() {
    const ex = state.explode;
    const f01Mode = state.f01Open;

    for (const e of floorEntries) {
      const civIdx = e.civ.index - 1;
      const perFloorStep = 0.172 + ex * 0.115;
      const civGap = civIdx * (ex * 1.95);
      let y = e.index * perFloorStep + civGap;
      if (f01Mode && e.index > 0) {
        y += 14.5 + e.index * 0.08;
      }
      e.targetY = y;
      e.targetScale = f01Mode && e.index === 0 ? 1.06 : 1.0;
    }

    const topY = floorEntries[99].targetY;
    centralSpine.scale.y = Math.max(1, topY);
    centralSpine.position.y = topY * 0.5;
    centralSpine.visible = !f01Mode;
    spineMat.opacity = 0.16 + ex * 0.42;

    rockKeel.visible = !f01Mode;
    // F01 解剖模式隐藏外圈指南针平面，彻底杜绝方位字穿模迷宫塔或被视口边缘裁切
    compassPlane.visible = !f01Mode;
    compassPlane.position.y = -5.15;
    state.animating = true;
  }

  function applyCivFocusVisuals() {
    const hovCiv = !state.f01Open && state.hoveredMeta?.pickType === 'civ' ? state.hoveredMeta.id : null;
    for (const civ of civs) {
      const mats = civMaterials.get(civ.id);
      let targetOp = 1.0;
      if (state.f01Open) {
        targetOp = civ.id === 'civ-1' ? 1.0 : 0.14;
      } else if (state.selectedCivId) {
        targetOp = civ.id === state.selectedCivId ? 1.0 : (civ.id === hovCiv ? 0.52 : 0.24);
      }

      const isBoosted = civ.id === hovCiv || civ.id === state.selectedCivId;
      setMaterialOpacity(mats.topMat, targetOp);
      setMaterialOpacity(mats.rimMat, targetOp);
      setMaterialOpacity(mats.accentMat, Math.min(1, targetOp + 0.06));
      setMaterialOpacity(mats.grooveMat, targetOp);
      for (const em of mats.extraMats) {
        setMaterialOpacity(em, targetOp);
      }

      mats.topMat.emissive.set(isBoosted ? civ.color : '#000000');
      mats.topMat.emissiveIntensity = civ.id === hovCiv ? 0.22 : (civ.id === state.selectedCivId ? 0.10 : 0.0);
    }

    for (let i = 1; i < 100; i++) {
      floorEntries[i].group.visible = !state.f01Open;
    }

    // F01 地标 Hover 与选中高亮反馈
    const hovLm = state.f01Open && state.hoveredMeta?.pickType === 'landmark' ? state.hoveredMeta.id : null;
    for (const [id, ent] of f01Diorama.landmarkEntries.entries()) {
      const active = id === hovLm || id === state.selectedLandmarkId;
      ent.group.scale.setScalar(active ? 1.14 : 1.0);
      ent.ringMat.emissive.set(active ? ent.ringMat.color : '#000000');
      ent.ringMat.emissiveIntensity = active ? 0.65 : 0.0;
    }
  }

  refreshTargets();
  applyCivFocusVisuals();

  const _tmpVec = new THREE.Vector3();
  const _camRight = new THREE.Vector3();

  return {
    root,
    getPickables() {
      // F01 解剖模式严禁混入 F01 底盘与隐藏的 F02..F100，彻底消除隐身楼层截击和点草地甩飞镜头
      return state.f01Open ? f01Diorama.pickables : pickables;
    },
    setExplode(val) {
      state.targetExplode = Math.max(0, Math.min(1, val));
      state.animating = true;
    },
    getExplode() {
      return state.targetExplode;
    },
    getCurrentTopY() {
      return floorEntries[99].group.position.y;
    },
    setF01Open(open) {
      state.f01Open = !!open;
      if (open) {
        state.selectedCivId = 'civ-1';
        f01Diorama.group.visible = true;
        f01Diorama.f02Canopy.visible = true;
      }
      applyCivFocusVisuals();
      refreshTargets();
    },
    isF01Open() {
      return state.f01Open;
    },
    selectCiv(civId) {
      state.selectedCivId = civId || null;
      state.selectedLandmarkId = null;
      if (civId && civId !== 'civ-1') {
        state.f01Open = false;
      }
      applyCivFocusVisuals();
      refreshTargets();
    },
    selectLandmark(landmarkId) {
      state.selectedLandmarkId = landmarkId || null;
      applyCivFocusVisuals();
    },
    setHovered(meta) {
      const prevKey = state.hoveredMeta ? `${state.hoveredMeta.pickType}:${state.hoveredMeta.id}` : '';
      const nextKey = meta ? `${meta.pickType}:${meta.id}` : '';
      if (prevKey === nextKey) return;
      state.hoveredMeta = meta || null;
      applyCivFocusVisuals();
    },
    /** 仅预览材质颜色，绝不篡改 appData 内存源对象（取消表单即可无痕复原） */
    previewCivilizationStyle(civId, patch) {
      const mats = civMaterials.get(civId);
      if (!mats || !patch) return;
      if (patch.color) {
        mats.baseTop.set(patch.color);
        mats.topMat.color.copy(mats.baseTop).multiplyScalar(state.nightDarken);
      }
      if (patch.accentColor) {
        mats.baseAccent.set(patch.accentColor);
        mats.accentMat.color.copy(mats.baseAccent).multiplyScalar(state.nightDarken);
      }
      if (patch.rimColor) {
        mats.baseRim.set(patch.rimColor);
        mats.rimMat.color.copy(mats.baseRim).multiplyScalar(state.nightDarken);
      }
    },
    /** 正式落盘后同步更新内存数据与材质 */
    updateCivilizationStyle(updatedCiv) {
      const idx = civs.findIndex(c => c.id === updatedCiv.id);
      if (idx >= 0) {
        Object.assign(civs[idx], updatedCiv);
      }
      this.previewCivilizationStyle(updatedCiv.id, updatedCiv);
    },
    /** 联动三时段大气压暗暗石底色并点亮百层环城暖金灯火，呈现璀璨夜景层次 */
    setAtmosphereLighting(emissiveLevel, nightDarken = 1.0) {
      if (Math.abs(state.emissiveLevel - emissiveLevel) < 0.005 && Math.abs(state.nightDarken - nightDarken) < 0.005) return;
      state.emissiveLevel = emissiveLevel;
      state.nightDarken = nightDarken;
      for (const mats of civMaterials.values()) {
        mats.topMat.color.copy(mats.baseTop).multiplyScalar(nightDarken);
        mats.rimMat.color.copy(mats.baseRim).multiplyScalar(nightDarken);
        mats.accentMat.color.copy(mats.baseAccent).multiplyScalar(nightDarken);
        mats.rimMat.emissiveIntensity = emissiveLevel;
        // 环城结构腰带在夜景微亮成柔和金色走廊光环
        mats.accentMat.emissiveIntensity = emissiveLevel * 0.24;
      }
    },
    getCivCenterY(civId) {
      const list = civGroups.get(civId);
      if (!list || !list.length) return 6;
      const mid = list[Math.floor(list.length / 2)];
      return mid.targetY;
    },
    isAnimating() {
      return state.animating;
    },
    /** 返回 3D 锚点列表：文明标牌沿相机水平右向量悬于中段层外缘晴空处，360° 永不插塔或贴膏药遮挡塔身 */
    getLabels(camera) {
      const items = [];
      if (state.f01Open) {
        for (const a of f01Diorama.pinAnchors) {
          a.obj.getWorldPosition(_tmpVec);
          const anchorPos = _tmpVec.clone();
          anchorPos.y += a.offsetY * 0.55;
          const labelPos = _tmpVec.clone();
          labelPos.y += a.offsetY + 0.16;
          items.push({
            id: a.id,
            pickType: 'landmark',
            title: a.title,
            sub: a.badge,
            status: a.status,
            worldPos: labelPos,
            anchorPos,
            priority: state.selectedLandmarkId === a.id ? 6 : (a.status === 'risk' ? 4 : 2),
            selected: state.selectedLandmarkId === a.id,
          });
        }
        return items;
      }

      // 计算相机水平右方向（XZ 平面），使 5 组文明标牌始终飘在塔身右侧晴空留白处
      if (camera) {
        _camRight.setFromMatrixColumn(camera.matrixWorld, 0);
        _camRight.y = 0;
        if (_camRight.lengthSq() < 1e-4) _camRight.set(1, 0, 0);
        else _camRight.normalize();
      } else {
        _camRight.set(1, 0, 0);
      }

      for (const a of civLabelAnchors) {
        const list = civGroups.get(a.id);
        const midFloor = list[Math.floor(list.length / 2)];
        const midY = midFloor.group.position.y;
        const rimR = midFloor.radius;
        // 精准牵引线锚点贴在塔身中段外缘，标牌本身外伸到右侧蓝天留白区
        const anchorPos = new THREE.Vector3(_camRight.x * (rimR + 0.08), midY, _camRight.z * (rimR + 0.08));
        const labelPos = new THREE.Vector3(_camRight.x * (rimR + 2.35), midY + 0.28, _camRight.z * (rimR + 2.35));
        items.push({
          id: a.id,
          pickType: 'civ',
          title: `L${String(a.civ.floorStart).padStart(2, '0')}–${a.civ.floorEnd} · ${a.civ.name.split('·')[0].trim()}`,
          sub: a.civ.statusLabel,
          color: a.civ.color,
          worldPos: labelPos,
          anchorPos,
          priority: state.selectedCivId === a.id ? 5 : 3,
          selected: state.selectedCivId === a.id,
          alignSide: 'right',
        });
      }
      return items;
    },
    update(dt) {
      const k = 1 - Math.exp(-7.5 * dt);
      let moved = false;

      if (Math.abs(state.explode - state.targetExplode) > 0.0008) {
        state.explode += (state.targetExplode - state.explode) * k;
        refreshTargets();
        moved = true;
      } else if (state.explode !== state.targetExplode) {
        state.explode = state.targetExplode;
        refreshTargets();
        moved = true;
      }

      for (const e of floorEntries) {
        const dy = e.targetY - e.group.position.y;
        if (Math.abs(dy) > 0.001) {
          e.group.position.y += dy * k;
          moved = true;
        } else if (dy !== 0) {
          e.group.position.y = e.targetY;
        }
        const ds = e.targetScale - e.group.scale.x;
        if (Math.abs(ds) > 0.0008) {
          const ns = e.group.scale.x + ds * k;
          e.group.scale.set(ns, 1, ns);
          moved = true;
        } else if (ds !== 0) {
          e.group.scale.set(e.targetScale, 1, e.targetScale);
        }
      }

      // F01 沙盘垂直生长展开 + F02 天井板独立优雅淡入升降（不穿刺建筑）
      const f01Target = state.f01Open ? 1.0 : 0.001;
      if (Math.abs(state.f01Scale - f01Target) > 0.001) {
        state.f01Scale += (f01Target - state.f01Scale) * k;
        f01Diorama.group.scale.set(1, state.f01Scale, 1);
        moved = true;
      } else if (state.f01Scale !== f01Target) {
        state.f01Scale = f01Target;
        f01Diorama.group.scale.set(1, state.f01Scale, 1);
      }

      const f02Target = state.f01Open ? 1.0 : 0.0;
      if (Math.abs(state.f02Alpha - f02Target) > 0.002) {
        state.f02Alpha += (f02Target - state.f02Alpha) * k;
        f01Diorama.f02PlateMat.opacity = state.f02Alpha * 0.30;
        f01Diorama.frameMat.opacity = state.f02Alpha * 0.85;
        f01Diorama.f02Canopy.position.y = 0.09 + (1 - state.f02Alpha) * 0.85;
        moved = true;
      } else {
        state.f02Alpha = f02Target;
        f01Diorama.f02PlateMat.opacity = f02Target * 0.30;
        f01Diorama.frameMat.opacity = f02Target * 0.85;
        f01Diorama.f02Canopy.position.y = 0.09;
      }

      if (!state.f01Open && state.f01Scale < 0.02) {
        f01Diorama.group.visible = false;
        f01Diorama.f02Canopy.visible = false;
      }

      // F01 展开时推进南北主干道与星落溪动线光粒
      if (state.f01Open && f01Diorama.group.visible) {
        for (const fd of f01Diorama.flowDots) {
          fd.phase = (fd.phase + dt * fd.speed) % 1;
          fd.curve.getPoint(fd.phase, fd.mesh.position);
          fd.mesh.position.y += fd.lift;
        }
      }

      state.animating = moved;
    },
    dispose() {
      cityLightsTex.dispose();
      compassTex.dispose();
      root.traverse(obj => {
        if (obj.geometry) obj.geometry.dispose();
        if (obj.material) {
          if (Array.isArray(obj.material)) obj.material.forEach(m => m.dispose());
          else obj.material.dispose();
        }
      });
    },
  };
}
