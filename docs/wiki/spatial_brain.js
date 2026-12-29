/**
 * 模块化技术“数字大脑”3D 裂变沙盘构建器。
 * 核心工程保障：
 * 1) 分离边的“几何有效性(hasGeometry)”与“过滤可见性(filterVisible)”，彻底修复 7 条模块内连线在初始/二次裂变/120Hz 高刷屏下隐身或原点悬浮幽灵光珠；
 * 2) 平行边按同对模块序号扇形错开，彻底消除 13 条连线同轴 Z-fighting；
 * 3) 仅对本帧发生位移的模块增量重建相关可见边，并按需切换 transparent 避免双倍 RenderTarget 与透明队列浪费；
 * 4) 支持 3D 主核/子粒与突触连线的精准 Hover 高亮反馈及目标坐标预测运镜。
 */
import * as THREE from 'three';

/** 根据不透明度按需切换透明与深度写入，保持不透明积木 Early-Z 与正确遮挡 */
function setMatAlpha(mat, alpha, baseTransparent = false, baseOpacity = 1.0) {
  const op = Math.max(0, Math.min(1, alpha * baseOpacity));
  const wantTransparent = baseTransparent || op < 0.99;
  if (mat.transparent !== wantTransparent) {
    mat.transparent = wantTransparent;
    mat.needsUpdate = true;
  }
  mat.opacity = op;
  mat.depthWrite = !wantTransparent || op > 0.65;
}

/** 根据主模块角色塑造不同轮廓的精密立体微缩积木造型 */
function buildCoreSculpture(shape, primaryColor, healthColor) {
  const g = new THREE.Group();
  const baseMat = new THREE.MeshStandardMaterial({
    color: primaryColor,
    roughness: 0.42,
    metalness: 0.14,
  });
  const ivoryMat = new THREE.MeshStandardMaterial({
    color: '#f5f3ee',
    roughness: 0.52,
    metalness: 0.06,
  });
  // 用 clearcoat + 高反射率替代 transmission，免除每帧额外 Transmission Pass 开销
  const glassMat = new THREE.MeshPhysicalMaterial({
    color: '#eef8ff',
    roughness: 0.14,
    metalness: 0.06,
    transparent: true,
    opacity: 0.78,
    clearcoat: 1.0,
    envMapIntensity: 1.2,
  });
  const healthMat = new THREE.MeshStandardMaterial({
    color: healthColor,
    roughness: 0.30,
    metalness: 0.18,
  });

  const pedestal = new THREE.Mesh(new THREE.CylinderGeometry(1.12, 1.24, 0.24, 24), ivoryMat);
  pedestal.position.y = -0.35;
  const ring = new THREE.Mesh(new THREE.TorusGeometry(1.26, 0.068, 10, 36), healthMat);
  ring.rotation.x = Math.PI / 2;
  ring.position.y = -0.32;
  g.add(pedestal, ring);

  if (shape === 'core') {
    const outerRing = new THREE.Mesh(new THREE.TorusGeometry(1.05, 0.06, 10, 32), ivoryMat);
    outerRing.rotation.x = Math.PI / 3;
    const crystal = new THREE.Mesh(new THREE.OctahedronGeometry(0.86, 0), baseMat);
    crystal.position.y = 0.42;
    const crown = new THREE.Mesh(new THREE.OctahedronGeometry(0.54, 0), glassMat);
    crown.position.y = 0.42;
    g.add(outerRing, crystal, crown);
  } else if (shape === 'hex') {
    const s1 = new THREE.Mesh(new THREE.CylinderGeometry(0.95, 1.02, 0.32, 6), baseMat);
    s1.position.y = -0.05;
    const s2 = new THREE.Mesh(new THREE.CylinderGeometry(0.68, 0.76, 0.32, 6), ivoryMat);
    s2.position.y = 0.28;
    const s3 = new THREE.Mesh(new THREE.CylinderGeometry(0.4, 0.48, 0.34, 6), baseMat);
    s3.position.y = 0.62;
    g.add(s1, s2, s3);
  } else if (shape === 'prism') {
    const p1 = new THREE.Mesh(new THREE.CylinderGeometry(0.82, 0.92, 0.36, 3), baseMat);
    p1.position.y = 0.02;
    const p2 = new THREE.Mesh(new THREE.CylinderGeometry(0.62, 0.72, 0.46, 3), glassMat);
    p2.position.y = 0.46;
    p2.rotation.y = Math.PI / 3;
    const cap = new THREE.Mesh(new THREE.SphereGeometry(0.24, 16, 12), ivoryMat);
    cap.position.y = 0.88;
    g.add(p1, p2, cap);
  } else if (shape === 'ring') {
    const r1 = new THREE.Mesh(new THREE.TorusGeometry(0.74, 0.085, 12, 30), baseMat);
    r1.position.y = 0.44;
    const r2 = new THREE.Mesh(new THREE.TorusGeometry(0.52, 0.075, 12, 30), ivoryMat);
    r2.rotation.y = Math.PI / 2;
    r2.position.y = 0.44;
    const core = new THREE.Mesh(new THREE.SphereGeometry(0.26, 16, 12), baseMat);
    core.position.y = 0.44;
    g.add(r1, r2, core);
  } else if (shape === 'tower') {
    const c1 = new THREE.Mesh(new THREE.BoxGeometry(0.42, 1.05, 0.42), baseMat);
    c1.position.set(-0.24, 0.3, 0);
    const c2 = new THREE.Mesh(new THREE.BoxGeometry(0.34, 0.68, 0.34), ivoryMat);
    c2.position.set(0.28, 0.12, 0.16);
    const c3 = new THREE.Mesh(new THREE.CylinderGeometry(0.16, 0.18, 0.44, 12), baseMat);
    c3.position.set(0.24, 0.0, -0.32);
    g.add(c1, c2, c3);
  } else if (shape === 'dome') {
    const dome = new THREE.Mesh(new THREE.SphereGeometry(0.76, 20, 14, 0, Math.PI * 2, 0, Math.PI * 0.55), baseMat);
    dome.position.y = -0.18;
    const wave1 = new THREE.Mesh(new THREE.TorusGeometry(0.54, 0.045, 8, 28), ivoryMat);
    wave1.rotation.x = Math.PI / 2;
    wave1.position.y = 0.56;
    const wave2 = new THREE.Mesh(new THREE.TorusGeometry(0.32, 0.04, 8, 24), glassMat);
    wave2.rotation.x = Math.PI / 2;
    wave2.position.y = 0.78;
    g.add(dome, wave1, wave2);
  } else if (shape === 'grid') {
    for (let gx = -1; gx <= 1; gx++) {
      for (let gz = -1; gz <= 1; gz++) {
        const h = 0.24 + ((gx + gz + 4) % 3) * 0.16;
        const cell = new THREE.Mesh(
          new THREE.BoxGeometry(0.34, h, 0.34),
          (gx === 0 && gz === 0) ? ivoryMat : baseMat
        );
        cell.position.set(gx * 0.42, -0.14 + h * 0.5, gz * 0.42);
        g.add(cell);
      }
    }
  } else {
    const b1 = new THREE.Mesh(new THREE.BoxGeometry(1.36, 0.32, 1.05), baseMat);
    b1.position.y = 0.0;
    const b2 = new THREE.Mesh(new THREE.BoxGeometry(0.96, 0.28, 0.76), ivoryMat);
    b2.position.y = 0.34;
    const b3 = new THREE.Mesh(new THREE.BoxGeometry(0.48, 0.26, 0.48), baseMat);
    b3.position.y = 0.62;
    g.add(b1, b2, b3);
  }

  g.traverse(obj => {
    if (obj.isMesh) {
      obj.castShadow = true;
      obj.receiveShadow = true;
    }
  });

  return {
    group: g,
    materials: [
      { mat: baseMat, baseTransparent: false, baseOpacity: 1.0 },
      { mat: ivoryMat, baseTransparent: false, baseOpacity: 1.0 },
      { mat: glassMat, baseTransparent: true, baseOpacity: 0.78 },
      { mat: healthMat, baseTransparent: false, baseOpacity: 1.0 },
    ],
    baseMat,
    healthMat,
  };
}

/** 构造裂变子粒微缩积木（复用共享几何体以减少显存开销） */
function buildChildBrick(child, parentColor, healthColor, sharedGeos) {
  const g = new THREE.Group();
  const bodyMat = new THREE.MeshStandardMaterial({
    color: child.health === 'risk' ? '#f7dede' : '#f7f6f2',
    roughness: 0.48,
    metalness: 0.08,
  });
  const capMat = new THREE.MeshStandardMaterial({
    color: child.health === 'risk' ? '#c9353b' : parentColor,
    roughness: 0.38,
    metalness: 0.14,
  });
  const haloMat = new THREE.MeshStandardMaterial({
    color: healthColor,
    roughness: 0.3,
    metalness: 0.16,
  });

  const body = new THREE.Mesh(sharedGeos.bodyGeo, bodyMat);
  body.castShadow = true;
  body.receiveShadow = true;

  const cap = new THREE.Mesh(sharedGeos.capGeo, capMat);
  cap.position.y = 0.28;
  cap.castShadow = true;

  const ring = new THREE.Mesh(sharedGeos.ringGeo, haloMat);
  ring.rotation.x = Math.PI / 2;
  ring.position.y = -0.18;

  g.add(body, cap, ring);
  return {
    group: g,
    materials: [
      { mat: bodyMat, baseTransparent: false, baseOpacity: 1.0 },
      { mat: capMat, baseTransparent: false, baseOpacity: 1.0 },
      { mat: haloMat, baseTransparent: false, baseOpacity: 1.0 },
    ],
    capMat,
  };
}

/**
 * 构建模块化技术“数字大脑”三维控制器
 */
export function createBrainWorld(data) {
  const root = new THREE.Group();
  root.name = 'TechBrainWorld';

  const brainData = data.brain;
  const healthLegend = brainData.healthLegend;
  const edgeTypes = brainData.edgeTypes;

  // 底部柔和建筑罗盘展示台（承接阴影，不抢戏）
  const stagePlinth = new THREE.Mesh(
    new THREE.CylinderGeometry(13.2, 13.6, 0.24, 72),
    new THREE.MeshPhysicalMaterial({
      color: '#eef5fb',
      roughness: 0.46,
      metalness: 0.04,
      transparent: true,
      opacity: 0.62,
      depthWrite: false,
    })
  );
  stagePlinth.position.y = -5.2;
  stagePlinth.receiveShadow = true;
  root.add(stagePlinth);

  for (const r of [4.4, 8.6, 12.2]) {
    const ring = new THREE.Mesh(
      new THREE.RingGeometry(r, r + 0.055, 72),
      new THREE.MeshBasicMaterial({ color: '#6b9ab8', transparent: true, opacity: 0.32, side: THREE.DoubleSide, depthWrite: false })
    );
    ring.rotation.x = -Math.PI / 2;
    ring.position.y = -5.06;
    root.add(ring);
  }

  const sharedGeos = {
    bodyGeo: new THREE.BoxGeometry(0.76, 0.42, 0.76),
    capGeo: new THREE.BoxGeometry(0.68, 0.14, 0.68),
    ringGeo: new THREE.TorusGeometry(0.52, 0.042, 8, 24),
    chHitGeo: new THREE.BoxGeometry(0.96, 0.80, 0.96),
    strutGeo: new THREE.CylinderGeometry(0.024, 0.024, 1, 6),
    modHitGeo: new THREE.CylinderGeometry(1.38, 1.38, 1.7, 16),
    beadGeo: new THREE.SphereGeometry(0.095, 12, 10),
  };

  const moduleMap = new Map();
  const childMap = new Map();
  const nodeToModuleId = new Map();

  // 1) 创建 8 大主脑核与 43 颗裂变子粒
  for (const mod of brainData.modules) {
    const healthInfo = healthLegend[mod.health] || healthLegend.pending;
    const modGroup = new THREE.Group();
    modGroup.position.set(mod.pos[0], mod.pos[1], mod.pos[2]);

    const core = buildCoreSculpture(mod.shape, mod.color, healthInfo.color);
    modGroup.add(core.group);

    // 主核拾取体直接挂入 core.group，确保裂变华盖上升时拾取盒同步跟随不错位
    const hit = new THREE.Mesh(sharedGeos.modHitGeo, new THREE.MeshBasicMaterial({ visible: false }));
    hit.position.y = 0.2;
    hit.userData = { pickType: 'brain-module', id: mod.id, data: mod };
    core.group.add(hit);

    const childrenGroup = new THREE.Group();
    modGroup.add(childrenGroup);

    const childrenEntries = [];
    const childCount = mod.children.length;
    // 兼顾后排间距，保持全部裂变子粒之间净间距宽裕不贴撞
    const ringRadius = childCount <= 4 ? 2.38 : 2.68;

    mod.children.forEach((child, idx) => {
      const chHealth = healthLegend[child.health] || healthLegend.pending;
      const brick = buildChildBrick(child, mod.color, chHealth.color, sharedGeos);

      const angle = (idx / childCount) * Math.PI * 2 - Math.PI / 2;
      const targetPos = new THREE.Vector3(
        Math.cos(angle) * ringRadius,
        -0.58 + Math.sin(idx * 1.7) * 0.28,
        Math.sin(angle) * ringRadius
      );

      brick.group.position.set(0, 0, 0);
      brick.group.scale.setScalar(0.001);
      brick.group.visible = false;

      const chHit = new THREE.Mesh(sharedGeos.chHitGeo, new THREE.MeshBasicMaterial({ visible: false }));
      chHit.userData = { pickType: 'brain-child', id: child.id, parentId: mod.id, data: child, parentData: mod };
      brick.group.add(chHit);

      const strutMat = new THREE.MeshStandardMaterial({
        color: mod.color,
        roughness: 0.45,
        metalness: 0.12,
        transparent: true,
        opacity: 0.68,
        depthWrite: false,
      });
      const strut = new THREE.Mesh(sharedGeos.strutGeo, strutMat);
      strut.visible = false;
      childrenGroup.add(strut, brick.group);

      const childEntry = {
        id: child.id,
        parentId: mod.id,
        data: child,
        parentData: mod,
        group: brick.group,
        hit: chHit,
        materials: brick.materials,
        capMat: brick.capMat,
        strut,
        strutMat,
        targetPos,
        currentPos: new THREE.Vector3(),
      };
      childrenEntries.push(childEntry);
      childMap.set(child.id, childEntry);
      nodeToModuleId.set(child.id, mod.id);
    });

    nodeToModuleId.set(mod.id, mod.id);
    root.add(modGroup);

    moduleMap.set(mod.id, {
      id: mod.id,
      data: mod,
      group: modGroup,
      hit,
      coreGroup: core.group,
      coreMaterials: core.materials,
      baseMat: core.baseMat,
      healthMat: core.healthMat,
      baseY: mod.pos[1],
      expanded: false,
      fissionProgress: 0,
      children: childrenEntries,
    });
  }

  // 2) 创建四类 3D 突触连线，并为同对模块间的平行边分配对称扇形偏移槽位以根治 Z-fighting
  const edgeContainer = new THREE.Group();
  root.add(edgeContainer);

  const pairBuckets = new Map();
  const edgeEntries = brainData.edges.map((edge, idx) => {
    const fromModId = nodeToModuleId.get(edge.from) || edge.from;
    const toModId = nodeToModuleId.get(edge.to) || edge.to;
    // 同模块内部边与跨模块边独立分桶，且记录规范化方向防止未来反向平行边正负抵消重叠
    const isInternal = fromModId === toModId;
    const pairKey = isInternal
      ? `INT:${fromModId}:${edge.from < edge.to ? `${edge.from}|${edge.to}` : `${edge.to}|${edge.from}`}`
      : (fromModId < toModId ? `EXT:${fromModId}|${toModId}` : `EXT:${toModId}|${fromModId}`);
    if (!pairBuckets.has(pairKey)) pairBuckets.set(pairKey, []);

    const et = edgeTypes[edge.type] || edgeTypes.dataflow;
    const mat = new THREE.MeshStandardMaterial({
      color: et.color,
      roughness: 0.30,
      metalness: 0.10,
      transparent: true,
      opacity: 0.72,
      depthWrite: false,
    });
    const beadMat = new THREE.MeshStandardMaterial({
      color: '#ffffff',
      emissive: et.color,
      emissiveIntensity: 0.55,
      roughness: 0.2,
    });
    const mesh = new THREE.Mesh(new THREE.BufferGeometry(), mat);
    mesh.userData = { pickType: 'brain-edge', index: idx, edge, edgeType: et };
    const bead = new THREE.Mesh(sharedGeos.beadGeo, beadMat);
    edgeContainer.add(mesh, bead);

    const ent = {
      index: idx,
      data: edge,
      fromModId,
      toModId,
      pairKey,
      slotIdx: 0,
      slotTotal: 1,
      mesh,
      mat,
      bead,
      beadMat,
      curve: null,
      phase: (idx * 0.17) % 1,
      hasGeometry: false,
      filterVisible: true,
      isRelated: true,
      activeOpacity: 0.72,
    };
    pairBuckets.get(pairKey).push(ent);
    return ent;
  });

  for (const list of pairBuckets.values()) {
    list.forEach((ent, i) => {
      ent.slotIdx = i;
      ent.slotTotal = list.length;
    });
  }

  const state = {
    selectedId: null,
    hoveredMeta: null,
    edgeFilter: 'all',
    onlyRiskMode: false,
    dirtyAllEdges: true,
    animating: false,
    time: 0,
  };

  /** 单一出口同步边的最终可见性：必须同时满足 hasGeometry && filterVisible 才显示，根治幽灵光珠与隐身红灯 */
  function syncEdgeVisibility(e) {
    const hoveredEdge = state.hoveredMeta?.pickType === 'brain-edge' && state.hoveredMeta.index === e.index;
    const op = hoveredEdge ? 0.98 : e.activeOpacity;
    e.mat.opacity = op;
    e.mat.emissive.set(hoveredEdge ? (edgeTypes[e.data.type]?.color || '#2684bd') : '#000000');
    e.mat.emissiveIntensity = hoveredEdge ? 0.45 : 0.0;

    const showMesh = e.hasGeometry && e.filterVisible && op > 0.02;
    const showBead = e.hasGeometry && e.filterVisible && (!state.selectedId || e.isRelated || hoveredEdge);
    e.mesh.visible = showMesh;
    e.bead.visible = showBead;
  }

  /** 获取节点当前 3D 世界坐标（裂变时精准锚定子粒，收起时锚定主核） */
  function getNodeWorldPos(nodeId, out) {
    const ch = childMap.get(nodeId);
    if (ch) {
      const mod = moduleMap.get(ch.parentId);
      if (mod && mod.fissionProgress > 0.06) {
        ch.group.getWorldPosition(out);
        return out;
      }
      if (mod) {
        mod.group.getWorldPosition(out);
        out.y += 0.25;
        return out;
      }
    }
    const mod = moduleMap.get(nodeId);
    if (mod) {
      mod.group.getWorldPosition(out);
      out.y += 0.25;
      return out;
    }
    return out.set(0, 0, 0);
  }

  /** 预测节点完全展开后的最终世界坐标，供跨模块点击未展开子粒时一步飞镜到位 */
  function getNodeTargetWorldPos(nodeId, out) {
    const ch = childMap.get(nodeId);
    if (ch) {
      const mod = moduleMap.get(ch.parentId);
      if (mod) {
        return out.set(
          mod.data.pos[0] + ch.targetPos.x,
          mod.data.pos[1] + ch.targetPos.y,
          mod.data.pos[2] + ch.targetPos.z
        );
      }
    }
    const mod = moduleMap.get(nodeId);
    if (mod) {
      return out.set(mod.data.pos[0], mod.data.pos[1] + 0.25, mod.data.pos[2]);
    }
    return out.set(0, 0, 0);
  }

  const _pA = new THREE.Vector3();
  const _pB = new THREE.Vector3();
  const _mid = new THREE.Vector3();
  const _side = new THREE.Vector3();
  const _up = new THREE.Vector3(0, 1, 0);

  /** 增量重建突触连线几何体（movedModIds 为 null 时全量重建） */
  function rebuildEdges(movedModIds = null) {
    for (const e of edgeEntries) {
      if (movedModIds && !movedModIds.has(e.fromModId) && !movedModIds.has(e.toModId)) {
        continue;
      }
      getNodeWorldPos(e.data.from, _pA);
      getNodeWorldPos(e.data.to, _pB);
      const dist = _pA.distanceTo(_pB);
      if (dist < 0.12) {
        // 两端重合并入同一主核时彻底清理旧曲线并标记无几何体，杜绝空气残影与原点光珠
        e.hasGeometry = false;
        e.curve = null;
        syncEdgeVisibility(e);
        continue;
      }

      _mid.copy(_pA).add(_pB).multiplyScalar(0.5);
      // 平行多边沿规范化水平法向量扇形展开（保证反向平行边不会正负抵消重合）
      let latOff = 0;
      let yExtra = 0;
      if (e.slotTotal > 1) {
        const centered = e.slotIdx - (e.slotTotal - 1) / 2;
        latOff = centered * 0.58;
        yExtra = Math.abs(centered) * 0.24;
      }
      const flipDir = e.fromModId > e.toModId ? -1 : 1;
      _side.copy(_pB).sub(_pA).multiplyScalar(flipDir).cross(_up);
      if (_side.lengthSq() > 1e-4) {
        _side.normalize();
        _mid.addScaledVector(_side, latOff);
      }
      _mid.y += Math.min(2.8, 0.65 + dist * 0.18 + yExtra);

      e.curve = new THREE.QuadraticBezierCurve3(_pA.clone(), _mid.clone(), _pB.clone());
      const radius = e.data.type === 'risk_coupling' ? 0.048 : 0.032;
      const newGeo = new THREE.TubeGeometry(e.curve, 22, radius, 6, false);
      e.mesh.geometry.dispose();
      e.mesh.geometry = newGeo;
      e.hasGeometry = true;
      e.curve.getPoint(e.phase, e.bead.position);
      syncEdgeVisibility(e);
    }
    if (!movedModIds) state.dirtyAllEdges = false;
  }

  function isEdgeRelatedToSelection(e) {
    if (!state.selectedId) return true;
    const sel = state.selectedId;
    return e.data.from === sel || e.data.to === sel || e.fromModId === sel || e.toModId === sel;
  }

  /** 计算红灯模式涉及的全部节点与模块（包含 health==='risk' 以及所有 risk_coupling 边两端点） */
  function collectRiskGraph() {
    const riskNodes = new Set();
    const riskMods = new Set();
    for (const mod of moduleMap.values()) {
      if (mod.data.health === 'risk') {
        riskNodes.add(mod.id);
        riskMods.add(mod.id);
      }
      for (const ch of mod.children) {
        if (ch.data.health === 'risk') {
          riskNodes.add(ch.id);
          riskMods.add(mod.id);
        }
      }
    }
    for (const e of edgeEntries) {
      if (e.data.type === 'risk_coupling') {
        riskNodes.add(e.data.from);
        riskNodes.add(e.data.to);
        riskMods.add(e.fromModId);
        riskMods.add(e.toModId);
      }
    }
    return { riskNodes, riskMods };
  }

  function applyHighlightAndFilter() {
    const connectedIds = new Set();
    if (state.selectedId) {
      connectedIds.add(state.selectedId);
      const selModId = nodeToModuleId.get(state.selectedId);
      if (selModId) connectedIds.add(selModId);
    }

    const { riskNodes, riskMods } = state.onlyRiskMode ? collectRiskGraph() : { riskNodes: null, riskMods: null };

    for (const e of edgeEntries) {
      const passType = state.edgeFilter === 'all' || e.data.type === state.edgeFilter;
      const passRisk = !state.onlyRiskMode || e.data.type === 'risk_coupling';
      const rel = isEdgeRelatedToSelection(e);
      e.filterVisible = passType && passRisk;
      e.isRelated = rel;
      if (e.filterVisible && state.selectedId && rel) {
        connectedIds.add(e.data.from);
        connectedIds.add(e.data.to);
        connectedIds.add(e.fromModId);
        connectedIds.add(e.toModId);
      }
      e.activeOpacity = !e.filterVisible ? 0 : (state.selectedId ? (rel ? 0.92 : 0.09) : 0.66);
      syncEdgeVisibility(e);
    }

    const hovMod = state.hoveredMeta?.pickType === 'brain-module' ? state.hoveredMeta.id : null;
    const hovChild = state.hoveredMeta?.pickType === 'brain-child' ? state.hoveredMeta.id : null;

    for (const mod of moduleMap.values()) {
      let modAlpha = 1.0;
      if (state.onlyRiskMode && !riskMods.has(mod.id)) modAlpha = 0.20;
      else if (state.selectedId && !connectedIds.has(mod.id)) modAlpha = 0.24;

      for (const m of mod.coreMaterials) {
        setMatAlpha(m.mat, modAlpha, m.baseTransparent, m.baseOpacity);
      }
      const modBoost = mod.id === hovMod || mod.id === state.selectedId;
      mod.baseMat.emissive.set(modBoost ? mod.data.color : '#000000');
      mod.baseMat.emissiveIntensity = mod.id === hovMod ? 0.28 : (mod.id === state.selectedId ? 0.14 : 0.0);

      for (const ch of mod.children) {
        let chAlpha = 1.0;
        if (state.onlyRiskMode && !riskNodes.has(ch.id)) chAlpha = 0.22;
        else if (state.selectedId && !connectedIds.has(ch.id) && state.selectedId !== mod.id) chAlpha = 0.26;
        for (const m of ch.materials) {
          setMatAlpha(m.mat, chAlpha, m.baseTransparent, m.baseOpacity);
        }
        ch.strutMat.opacity = chAlpha * 0.65;
        const chBoost = ch.id === hovChild || ch.id === state.selectedId;
        ch.capMat.emissive.set(chBoost ? ch.capMat.color : '#000000');
        ch.capMat.emissiveIntensity = ch.id === hovChild ? 0.35 : (ch.id === state.selectedId ? 0.16 : 0.0);
      }
    }
  }

  rebuildEdges(null);
  applyHighlightAndFilter();

  const _dir = new THREE.Vector3();
  const _origin = new THREE.Vector3();
  const _tmpLbl = new THREE.Vector3();

  return {
    root,
    getPickables() {
      const active = [];
      for (const mod of moduleMap.values()) {
        active.push(mod.hit);
        if (mod.fissionProgress > 0.25) {
          for (const ch of mod.children) active.push(ch.hit);
        }
      }
      return active;
    },
    getEdgePickables() {
      const out = [];
      for (const e of edgeEntries) {
        if (e.mesh.visible && e.activeOpacity > 0.2) out.push(e.mesh);
      }
      return out;
    },
    toggleFission(modId, forceState) {
      const mod = moduleMap.get(modId);
      if (!mod) return false;
      mod.expanded = typeof forceState === 'boolean' ? forceState : !mod.expanded;
      state.dirtyAllEdges = true;
      state.animating = true;
      applyHighlightAndFilter();
      return mod.expanded;
    },
    setFissionIds(ids) {
      const set = new Set(ids || []);
      for (const mod of moduleMap.values()) {
        mod.expanded = set.has(mod.id);
      }
      state.dirtyAllEdges = true;
      state.animating = true;
      applyHighlightAndFilter();
    },
    fissionAll(open) {
      for (const mod of moduleMap.values()) {
        mod.expanded = !!open;
      }
      state.dirtyAllEdges = true;
      state.animating = true;
      applyHighlightAndFilter();
    },
    isExpanded(modId) {
      const m = moduleMap.get(modId);
      return !!(m && m.expanded);
    },
    selectNode(nodeId) {
      state.selectedId = nodeId || null;
      if (nodeId && childMap.has(nodeId)) {
        const parentId = childMap.get(nodeId).parentId;
        const p = moduleMap.get(parentId);
        if (p && !p.expanded) {
          p.expanded = true;
          state.dirtyAllEdges = true;
          state.animating = true;
        }
      }
      applyHighlightAndFilter();
    },
    setHovered(meta) {
      const prevKey = state.hoveredMeta ? `${state.hoveredMeta.pickType}:${state.hoveredMeta.id ?? state.hoveredMeta.index}` : '';
      const nextKey = meta ? `${meta.pickType}:${meta.id ?? meta.index}` : '';
      if (prevKey === nextKey) return;
      state.hoveredMeta = meta || null;
      applyHighlightAndFilter();
    },
    setEdgeFilter(filterType) {
      state.edgeFilter = filterType || 'all';
      if (state.edgeFilter !== 'risk_coupling' && state.edgeFilter !== 'all') {
        state.onlyRiskMode = false;
      }
      applyHighlightAndFilter();
    },
    setOnlyRiskMode(onlyRisk) {
      state.onlyRiskMode = !!onlyRisk;
      if (onlyRisk) {
        const { riskMods } = collectRiskGraph();
        for (const mod of moduleMap.values()) {
          if (riskMods.has(mod.id)) mod.expanded = true;
        }
        state.dirtyAllEdges = true;
        state.animating = true;
      }
      applyHighlightAndFilter();
    },
    getNodeWorldPosition(nodeId) {
      const v = new THREE.Vector3();
      return getNodeWorldPos(nodeId, v);
    },
    getNodeTargetWorldPosition(nodeId) {
      const v = new THREE.Vector3();
      return getNodeTargetWorldPos(nodeId, v);
    },
    getRelatedEdges(nodeId) {
      if (!nodeId) return [];
      const modId = nodeToModuleId.get(nodeId);
      return brainData.edges.filter(e =>
        e.from === nodeId || e.to === nodeId ||
        (nodeId === modId && (nodeToModuleId.get(e.from) === modId || nodeToModuleId.get(e.to) === modId))
      );
    },
    isAnimating() {
      return state.animating;
    },
    getModuleIdOf(nodeId) {
      return nodeToModuleId.get(nodeId) || nodeId;
    },
    getLabels() {
      const items = [];
      const { riskNodes, riskMods } = state.onlyRiskMode ? collectRiskGraph() : { riskNodes: null, riskMods: null };

      for (const mod of moduleMap.values()) {
        // 红灯聚焦模式下彻底隐藏与架构红灯无关的主核和子粒标牌，消除画面噪声
        if (state.onlyRiskMode && !riskMods.has(mod.id)) continue;

        mod.group.getWorldPosition(_tmpLbl);
        const anchorPos = _tmpLbl.clone();
        anchorPos.y += mod.expanded ? 1.15 : 0.92;
        const labelPos = _tmpLbl.clone();
        labelPos.y += mod.expanded ? 1.65 : 1.38;
        items.push({
          id: mod.id,
          pickType: 'brain-module',
          title: mod.data.shortName || mod.data.name,
          sub: mod.expanded ? `已裂变 · 1→${mod.children.length} 粒` : `点击裂变 · ${mod.children.length} 粒`,
          status: mod.data.health,
          color: mod.data.color,
          worldPos: labelPos,
          anchorPos,
          priority: state.selectedId === mod.id ? 5 : 3,
          selected: state.selectedId === mod.id,
          expanded: mod.expanded,
        });

        if (mod.fissionProgress > 0.55) {
          for (const ch of mod.children) {
            if (state.onlyRiskMode && !riskNodes.has(ch.id)) continue;
            ch.group.getWorldPosition(_tmpLbl);
            const chAnchor = _tmpLbl.clone();
            chAnchor.y += 0.35;
            const chLabel = _tmpLbl.clone();
            chLabel.y += 0.68;
            items.push({
              id: ch.id,
              pickType: 'brain-child',
              title: ch.data.name,
              sub: healthLegend[ch.data.health]?.label || '',
              status: ch.data.health,
              worldPos: chLabel,
              anchorPos: chAnchor,
              priority: state.selectedId === ch.id ? 5 : (ch.data.health === 'risk' ? 4 : 2),
              selected: state.selectedId === ch.id,
              isChild: true,
            });
          }
        }
      }
      return items;
    },
    update(dt) {
      state.time += dt;
      const k = 1 - Math.exp(-8.5 * dt);
      const movedMods = new Set();

      for (const mod of moduleMap.values()) {
        const target = mod.expanded ? 1 : 0;
        const diff = Math.abs(mod.fissionProgress - target);
        if (diff > 0.001) {
          mod.fissionProgress += (target - mod.fissionProgress) * k;
          movedMods.add(mod.id);
        } else if (diff > 0) {
          mod.fissionProgress = target;
          movedMods.add(mod.id);
        }

        const p = mod.fissionProgress;
        mod.coreGroup.position.y = p * 0.52;
        const coreScale = 1 - p * 0.14;
        mod.coreGroup.scale.setScalar(coreScale);

        for (const ch of mod.children) {
          if (p > 0.01) {
            ch.group.visible = true;
            ch.strut.visible = true;
            ch.currentPos.copy(ch.targetPos).multiplyScalar(p);
            ch.group.position.copy(ch.currentPos);
            ch.group.scale.setScalar(Math.max(0.01, p));

            _origin.set(0, mod.coreGroup.position.y, 0);
            _dir.copy(ch.currentPos).sub(_origin);
            const len = _dir.length();
            if (len > 0.02) {
              ch.strut.position.copy(_origin).addScaledVector(_dir, 0.5);
              ch.strut.scale.set(1, len, 1);
              ch.strut.quaternion.setFromUnitVectors(_up, _dir.normalize());
            }
          } else {
            ch.group.visible = false;
            ch.strut.visible = false;
            ch.group.scale.setScalar(0.001);
          }
        }
      }

      if (state.dirtyAllEdges) {
        rebuildEdges(null);
      } else if (movedMods.size > 0) {
        rebuildEdges(movedMods);
      }
      state.animating = movedMods.size > 0;

      for (const e of edgeEntries) {
        if (e.bead.visible && e.curve) {
          e.phase = (e.phase + dt * (e.data.type === 'risk_coupling' ? 0.24 : 0.16)) % 1;
          e.curve.getPoint(e.phase, e.bead.position);
        }
      }
    },
    dispose() {
      Object.values(sharedGeos).forEach(g => g.dispose());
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
