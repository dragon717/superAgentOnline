/**
 * SAO 3D 空间立体 Wiki 总控器。
 * 职责与核心保障：
 * 1) 驱动晴空/金暮/百层灯火三时段微缩舞台，采用按需阴影更新与空闲/遮罩暂停以节省 GPU；
 * 2) 球面环飞运镜清空 OrbitControls 阻尼残余并钳制平移边界，消除穿模与右键误触；
 * 3) 3D 标牌采用真实 DOM 面板矩形避让 + 实测宽高缓存 + 1px SVG 牵引线，永不钻入抽屉或底栏；
 * 4) 闭环集成 Cmd+K 全局空间检索、安全文明表单（脏检查/撤销/不污染源数据）、弹窗内链不离场、栈式 Esc 与 2D↔3D 双向深链。
 */
import * as THREE from 'three';
import { OrbitControls } from 'three/addons/OrbitControls.js';
import { RoomEnvironment } from 'three/addons/RoomEnvironment.js';
import { createSkyAndClouds, createTowerWorld } from './spatial_tower.js';
import { createBrainWorld } from './spatial_brain.js';

const $ = id => document.getElementById(id);
const REDUCED_MOTION = window.matchMedia?.('(prefers-reduced-motion: reduce)').matches;

let appData = null;
let gmStatus = { '46183': false, '46173': false, '46172': false, checkedAt: '--:--:--' };
let currentMode = 'tower'; // 'tower' | 'brain'
let selectedCtx = null;
let activeTourId = null;
let lastFocusEl = null;

// 文明表单脏状态保护（防止未保存编辑丢失与试色污染 appData）
let activeCivDraft = null; // { civId, snapshot, dirty }

// 文档弹窗内部浏览历史栈与并发请求防覆写序号
const docHistory = [];
let docReqSeq = 0;

// 全局搜索索引缓存
let searchIndex = [];
let searchCursor = 0;

// Three.js 核心对象
let renderer, scene, camera, controls, lights;
let skyRig, towerWorld, brainWorld;
let rafId = null;
let webglLost = false;

// 球面环飞相机补间状态（围绕目标最短弧线绕飞，杜绝直线穿塔撞脑）
const camTween = {
  active: false,
  startTarget: new THREE.Vector3(),
  endTarget: new THREE.Vector3(),
  startSph: new THREE.Spherical(),
  endSph: new THREE.Spherical(),
  deltaTheta: 0,
  progress: 0,
  duration: 0.85,
};

const _offset = new THREE.Vector3();
const _curSph = new THREE.Spherical();

function flyCamera(posArr, targetArr, duration = 0.85) {
  if (!camera || !controls) return;
  // 清空 OrbitControls 残留阻尼速度，防止补间被用户残余惯性拉偏
  const wasDamping = controls.enableDamping;
  controls.enableDamping = false;
  controls.update();
  controls.enableDamping = wasDamping;

  const endTarget = new THREE.Vector3(targetArr[0], targetArr[1], targetArr[2]);
  const endPos = new THREE.Vector3(posArr[0], posArr[1], posArr[2]);

  if (REDUCED_MOTION || duration <= 0.01) {
    camTween.active = false;
    camera.position.copy(endPos);
    controls.target.copy(endTarget);
    camera.lookAt(endTarget);
    return;
  }

  camTween.startTarget.copy(controls.target);
  camTween.endTarget.copy(endTarget);

  _offset.copy(camera.position).sub(controls.target);
  camTween.startSph.setFromVector3(_offset);

  _offset.copy(endPos).sub(endTarget);
  camTween.endSph.setFromVector3(_offset);

  // 计算最短水平方位角差 (-π, π]
  let dTheta = camTween.endSph.theta - camTween.startSph.theta;
  while (dTheta > Math.PI) dTheta -= Math.PI * 2;
  while (dTheta < -Math.PI) dTheta += Math.PI * 2;
  camTween.deltaTheta = dTheta;

  camTween.progress = 0;
  camTween.duration = duration;
  camTween.active = true;
}

function showToast(msg) {
  const el = $('toast');
  el.textContent = msg;
  el.classList.add('show');
  clearTimeout(showToast._timer);
  showToast._timer = setTimeout(() => el.classList.remove('show'), 2600);
}

function escapeHtml(s) {
  return String(s ?? '')
    .replace(/&/g, '&amp;')
    .replace(/</g, '&lt;')
    .replace(/>/g, '&gt;')
    .replace(/"/g, '&quot;')
    .replace(/'/g, '&#39;');
}

function safeHexColor(val, fallback = '#166fa8') {
  return typeof val === 'string' && /^#[0-9a-fA-F]{6}$/.test(val.trim()) ? val.trim() : fallback;
}

function safeHttpUrl(val) {
  if (typeof val !== 'string') return '#';
  const v = val.trim();
  return /^https?:\/\/(127\.0\.0\.1|localhost)(:\d+)?(\/.*)?$/i.test(v) ? v : '#';
}

function healthColor(code) {
  return safeHexColor(appData?.brain?.healthLegend?.[code]?.color, '#0e7c7b');
}

function healthLabel(code) {
  return appData?.brain?.healthLegend?.[code]?.label || '已登记';
}

async function copyText(text, okMsg = '已复制到剪贴板') {
  try {
    await navigator.clipboard.writeText(text);
    showToast(okMsg);
  } catch {
    const ta = document.createElement('textarea');
    ta.value = text;
    document.body.appendChild(ta);
    ta.select();
    document.execCommand('copy');
    ta.remove();
    showToast(okMsg);
  }
}

/** 未保存文明表单保护：离开或关闭前确认并自动回滚试色 */
function confirmDiscardCivDraft() {
  if (!activeCivDraft || !activeCivDraft.dirty) return true;
  const ok = window.confirm('当前文明设定有未保存修改，确定放弃并还原吗？');
  if (ok) {
    towerWorld?.previewCivilizationStyle(activeCivDraft.civId, activeCivDraft.snapshot);
    activeCivDraft = null;
  }
  return ok;
}

function clearTourHighlight() {
  activeTourId = null;
  $('tour-steps')?.querySelectorAll('.tour-btn').forEach(b => b.classList.remove('active'));
  $('tour-progress')?.classList.remove('show');
}

function syncDynamicReadout() {
  const readout = $('tower-height-readout');
  if (!readout || !appData) return;
  if (towerWorld?.isF01Open()) {
    readout.textContent = 'F01 · Ø 10.0 km';
    return;
  }
  const ex = Math.round((towerWorld?.getExplode() ?? 0.16) * 100);
  const hKm = ((appData.meta.totalHeightMeters || 10860) / 1000).toFixed(2);
  readout.textContent = ex > 20 ? `${hKm} km · 炸开 ${ex}%` : `${hKm} km · 100 层`;
}

/** 构造「Agent 上下文派活单」 */
function buildAgentBrief(ctx) {
  if (!ctx) return '';
  const lines = [
    `## SAO 空间上下文派活单（${appData.meta.baseline}）`,
    `- **目标对象**：${ctx.title}（${ctx.kicker}）`,
    `- **核心说明**：${ctx.summary}`,
  ];
  if (ctx.extra) lines.push(`- **空间/状态细节**：${ctx.extra}`);
  if (ctx.sourceFiles?.length) {
    lines.push(`- **源码/规范入口**：${ctx.sourceFiles.map(f => `\`${f}\``).join('、')}`);
  }
  if (ctx.docLink) lines.push(`- **Wiki 文档**：\`${ctx.docLink}\``);
  if (ctx.relations?.length) {
    lines.push('- **关键关联与耦合**：');
    for (const r of ctx.relations.slice(0, 6)) lines.push(`  - ${r}`);
  }
  lines.push(`- **核对时间**：${appData.meta.updatedAt}`);
  return lines.join('\n');
}

/** 内嵌打开仓库 Markdown 原文（支持文内 .md 链接原地压栈浏览、灯箱放大与页内锚点滚动） */
async function openDocPreview(docPath, pushHistory = true) {
  const modal = $('doc-modal-backdrop');
  if (!modal.classList.contains('open')) {
    lastFocusEl = document.activeElement;
    docHistory.length = 0;
  }
  const cleanPath = String(docPath || '').replace(/^\/+/, '');
  if (pushHistory && docHistory[docHistory.length - 1] !== cleanPath) {
    docHistory.push(cleanPath);
  }
  $('btn-doc-back').style.display = docHistory.length > 1 ? 'inline-flex' : 'none';
  $('doc-modal-title').textContent = '加载文档中…';
  $('doc-modal-path').textContent = cleanPath;
  $('doc-modal-body').innerHTML = '<p style="color:var(--ink-soft)">正在实时渲染仓库 Markdown 原文…</p>';
  modal.classList.add('open');
  modal.setAttribute('aria-hidden', 'false');

  const reqId = ++docReqSeq;
  try {
    const [pathOnly, frag] = cleanPath.split('#');
    const res = await fetch(`/api/doc-preview?path=${encodeURIComponent(pathOnly)}`);
    const json = await res.json();
    if (reqId !== docReqSeq) return; // 丢弃已过期的慢请求防止覆写新文档
    if (!res.ok) throw new Error(json.error || '加载失败');
    $('doc-modal-title').textContent = json.title;
    $('doc-modal-path').textContent = json.path;
    $('doc-modal-ext').href = json.url;
    const bodyEl = $('doc-modal-body');
    bodyEl.innerHTML = json.html;
    bodyEl.scrollTop = 0;

    if (frag) {
      try {
        const decoded = decodeURIComponent(frag);
        const target = decoded ? bodyEl.querySelector(`#${CSS.escape(decoded)}`) : null;
        if (target) target.scrollIntoView({ behavior: 'smooth' });
      } catch { /* 忽略畸形锚点编码 */ }
    }
    $('btn-close-doc').focus();
  } catch (err) {
    if (reqId !== docReqSeq) return;
    $('doc-modal-body').innerHTML = `<p style="color:var(--red)">加载失败：${escapeHtml(err.message)}</p>`;
  }
}

function closeDocModal() {
  const modal = $('doc-modal-backdrop');
  if (!modal.classList.contains('open')) return;
  modal.classList.remove('open');
  modal.setAttribute('aria-hidden', 'true');
  docHistory.length = 0;
  lastFocusEl?.focus?.();
}

function openLightbox(src) {
  if (!src) return;
  const lb = $('lightbox');
  $('lightbox-img').src = src;
  lb.classList.add('open');
  lb.setAttribute('aria-hidden', 'false');
}

function closeLightbox() {
  const lb = $('lightbox');
  if (!lb.classList.contains('open')) return;
  lb.classList.remove('open');
  lb.setAttribute('aria-hidden', 'true');
}

function renderGalleryHtml(images) {
  if (!images || !images.length) return '';
  const cls = images.length === 1 ? 'gallery single' : 'gallery';
  const cards = images.map(im => `
    <button type="button" class="shot-card" data-zoom="${escapeHtml(im.src)}">
      <img src="${escapeHtml(im.src)}" alt="${escapeHtml(im.caption)}" loading="lazy">
      <figcaption>${escapeHtml(im.caption)}</figcaption>
    </button>
  `).join('');
  return `<div class="sec-block"><h3>实机验证截图 <span>点击放大</span></h3><div class="${cls}">${cards}</div></div>`;
}

function bindCommonInspectorEvents(container) {
  container.querySelectorAll('[data-zoom]').forEach(el => {
    el.addEventListener('click', () => openLightbox(el.getAttribute('data-zoom')));
  });
  container.querySelectorAll('[data-doc]').forEach(el => {
    el.addEventListener('click', () => openDocPreview(el.getAttribute('data-doc')));
  });
  container.querySelectorAll('[data-copy-brief]').forEach(el => {
    el.addEventListener('click', () => copyText(buildAgentBrief(selectedCtx), '已复制 Agent 上下文派活单'));
  });
  container.querySelectorAll('[data-jump-brain]').forEach(el => {
    el.addEventListener('click', () => {
      if (!confirmDiscardCivDraft()) return;
      const targetId = el.getAttribute('data-jump-brain');
      switchMode('brain', true);
      focusBrainNode(targetId, true);
    });
  });
  container.querySelectorAll('[data-open-gm-hub]').forEach(el => {
    el.addEventListener('click', () => openGmHubInspector());
  });
}

function setDockCollapsed(collapsed) {
  document.body.classList.toggle('dock-collapsed', collapsed);
  const dock = $('left-dock');
  if (dock) {
    dock.inert = collapsed;
    dock.setAttribute('aria-hidden', String(collapsed));
  }
}

function openInspector(kicker, title, sub, htmlContent, ctx) {
  selectedCtx = ctx || null;
  $('insp-kicker').textContent = kicker;
  $('insp-title').textContent = title;
  $('insp-sub').textContent = sub;
  const body = $('insp-body');
  body.innerHTML = htmlContent;
  body.scrollTop = 0;
  bindCommonInspectorEvents(body);

  const insp = $('inspector');
  insp.classList.remove('collapsed');
  insp.inert = false;
  insp.setAttribute('aria-hidden', 'false');

  // 紧凑视口（≤1320px，含 1280×720 笔记本）打开右侧抽屉时自动折叠左侧控制台，彻底消除三栏夹逼与标牌压塔
  if (window.innerWidth <= 1320) {
    setDockCollapsed(true);
  }
}

function closeInspector(force = false) {
  if (!force && !confirmDiscardCivDraft()) return false;
  activeCivDraft = null;
  const insp = $('inspector');
  insp.classList.add('collapsed');
  insp.inert = true;
  insp.setAttribute('aria-hidden', 'true');
  $('btn-gm-hub')?.classList.remove('active');
  $('btn-gm-hub')?.setAttribute('aria-pressed', 'false');
  return true;
}

/** 渲染五组文明快捷清单（左侧栏） */
function renderCivList(selectedId = null) {
  const list = $('civ-list');
  list.innerHTML = appData.tower.civilizations.map(c => `
    <button type="button" class="civ-item ${selectedId === c.id ? 'active' : ''}" data-civ-id="${escapeHtml(c.id)}">
      <span class="civ-swatch" style="background:${safeHexColor(c.color)}"></span>
      <span class="meta">
        <span class="name">${escapeHtml(c.name)}</span>
        <span class="range">L${String(c.floorStart).padStart(2, '0')}–L${c.floorEnd} · ${escapeHtml(c.statusLabel)}</span>
      </span>
    </button>
  `).join('');
  list.querySelectorAll('[data-civ-id]').forEach(btn => {
    btn.addEventListener('click', () => focusCivilization(btn.getAttribute('data-civ-id')));
  });
}

/** 聚焦某组 20 层文明并打开含脏检查、颜色双输入、重置与防重提交的实时编辑器 */
function focusCivilization(civId) {
  // 若正在编辑同一文明且存在未保存修改，仅重飞相机不覆盖表单，防止静默丢稿与材质失步
  if (activeCivDraft && activeCivDraft.civId === civId && activeCivDraft.dirty) {
    const cy = towerWorld.getCivCenterY(civId);
    flyCamera([19.5, cy + 4.0, 20.5], [0, cy, 0], 0.85);
    showToast('当前文明有未保存修改，请先保存或点击重置');
    return;
  }
  if (activeCivDraft && activeCivDraft.civId !== civId && !confirmDiscardCivDraft()) return;
  const civ = appData.tower.civilizations.find(c => c.id === civId);
  if (!civ) return;

  clearTourHighlight();
  towerWorld.selectCiv(civId);
  $('btn-f01-anatomy').classList.toggle('active', towerWorld.isF01Open());
  $('btn-f01-anatomy').setAttribute('aria-pressed', String(towerWorld.isF01Open()));
  renderCivList(civId);
  syncDynamicReadout();

  const cy = towerWorld.getCivCenterY(civId);
  // 留足上下与右侧抽屉呼吸感，避免塔尖顶栏截断
  flyCamera([27.0, cy + 5.2, 28.5], [0, cy, 0], 0.85);

  const f01Btn = civ.id === 'civ-1'
    ? `<button type="button" class="act-btn primary" id="insp-btn-f01">立体解剖 F01 地标沙盘</button>`
    : '';

  const curColor = safeHexColor(civ.color, '#6fa684');
  const curAccent = safeHexColor(civ.accentColor, '#c9a268');

  const html = `
    <p class="insp-summary" id="civ-live-summary">${escapeHtml(civ.livingStyle)}</p>
    <div class="action-bar">
      ${f01Btn}
      <button type="button" class="act-btn" data-doc="${escapeHtml(civ.docLink)}">阅读关联规范</button>
      <button type="button" class="act-btn" data-copy-brief="1">复制派活单</button>
    </div>

    <div class="sec-block">
      <h3>文明运转规则 <span>每 20 层生态带</span></h3>
      <div style="font-size:12.4px;line-height:1.58;display:flex;flex-direction:column;gap:6px;" id="civ-rules-view">
        <div><strong>资源循环：</strong><span id="civ-live-loop">${escapeHtml(civ.resourceLoop)}</span></div>
        <div><strong>层间往来：</strong>${escapeHtml(civ.interFloorFlow)}</div>
        <div><strong>标志环境差异：</strong>${escapeHtml(civ.signatureTwist)}</div>
      </div>
    </div>

    ${renderGalleryHtml(civ.images)}

    <div class="sec-block">
      <h3>实时改写此文明 <span class="dirty-badge" id="civ-dirty-badge">未保存修改</span></h3>
      <form class="civ-form" id="civ-edit-form" novalidate>
        <label>文明名称 *
          <input type="text" name="name" value="${escapeHtml(civ.name)}" maxlength="60" required>
        </label>
        <div class="form-err" id="civ-form-err"></div>
        <label>副标题 / 意象关键词
          <input type="text" name="subtitle" value="${escapeHtml(civ.subtitle)}" maxlength="140">
        </label>
        <label>当前推进状态标签
          <input type="text" name="statusLabel" value="${escapeHtml(civ.statusLabel)}" maxlength="48">
        </label>
        <div class="color-row">
          <label>层盘主釉色
            <div class="color-pick">
              <input type="color" data-color-for="color" value="${curColor}" aria-label="选择层盘主釉色">
              <input type="text" name="color" value="${curColor}" maxlength="7" aria-label="层盘主釉色十六进制值">
            </div>
          </label>
          <label>建筑点缀色
            <div class="color-pick">
              <input type="color" data-color-for="accentColor" value="${curAccent}" aria-label="选择建筑点缀色">
              <input type="text" name="accentColor" value="${curAccent}" maxlength="7" aria-label="建筑点缀色十六进制值">
            </div>
          </label>
        </div>
        <label>居民生活方式
          <textarea name="livingStyle" maxlength="1000">${escapeHtml(civ.livingStyle)}</textarea>
        </label>
        <label>资源与层间机制
          <textarea name="resourceLoop" maxlength="1000">${escapeHtml(civ.resourceLoop)}</textarea>
        </label>
        <label>你的创作灵感笔记
          <textarea name="notes" maxlength="2000">${escapeHtml(civ.notes)}</textarea>
        </label>
        <div class="form-actions">
          <button type="button" class="act-btn" id="btn-civ-reset">重置</button>
          <button type="submit" class="act-btn primary" id="btn-civ-save" style="justify-content:center;padding:8px;">保存落盘并刷新 3D 塔身</button>
        </div>
      </form>
    </div>
  `;

  openInspector(
    `第 ${civ.index} 组文明 · L${String(civ.floorStart).padStart(2, '0')}–L${civ.floorEnd}`,
    civ.name,
    civ.subtitle,
    html,
    {
      kicker: `艾恩葛朗特 L${civ.floorStart}–L${civ.floorEnd}`,
      title: civ.name,
      summary: civ.livingStyle,
      extra: `资源循环：${civ.resourceLoop}；标志差异：${civ.signatureTwist}`,
      docLink: civ.docLink,
      sourceFiles: ['Unreal/Aincrad/Source/Aincrad/Spatial/Envelope.cpp', 'docs/浮游城/持续开发提示词.md'],
    }
  );

  activeCivDraft = {
    civId: civ.id,
    snapshot: {
      name: civ.name,
      subtitle: civ.subtitle,
      statusLabel: civ.statusLabel,
      color: curColor,
      accentColor: curAccent,
      livingStyle: civ.livingStyle,
      resourceLoop: civ.resourceLoop,
      notes: civ.notes,
    },
    dirty: false,
  };

  $('insp-btn-f01')?.addEventListener('click', () => toggleF01Anatomy(true));

  const form = $('civ-edit-form');
  const errEl = $('civ-form-err');
  const dirtyBadge = $('civ-dirty-badge');

  const markDirty = () => {
    if (!activeCivDraft) return;
    activeCivDraft.dirty = true;
    dirtyBadge.classList.add('show');
    errEl.classList.remove('show');
  };

  form.addEventListener('input', markDirty);

  // 取色器与 #RRGGBB 文本框双向联动，仅预览材质不污染 appData
  form.querySelectorAll('input[type="color"]').forEach(picker => {
    const field = picker.getAttribute('data-color-for');
    const hexInput = form.querySelector(`input[name="${field}"]`);
    picker.addEventListener('input', () => {
      hexInput.value = picker.value;
      markDirty();
      towerWorld.previewCivilizationStyle(civ.id, { [field]: picker.value });
    });
    hexInput.addEventListener('input', () => {
      const v = hexInput.value.trim();
      if (/^#[0-9a-fA-F]{6}$/.test(v)) {
        picker.value = v;
        towerWorld.previewCivilizationStyle(civ.id, { [field]: v });
      }
    });
  });

  $('btn-civ-reset').addEventListener('click', () => {
    if (!activeCivDraft) return;
    const snap = activeCivDraft.snapshot;
    for (const [k, v] of Object.entries(snap)) {
      const inp = form.querySelector(`[name="${k}"]`);
      if (inp) inp.value = v;
      const pk = form.querySelector(`input[data-color-for="${k}"]`);
      if (pk) pk.value = v;
    }
    towerWorld.previewCivilizationStyle(civ.id, snap);
    activeCivDraft.dirty = false;
    dirtyBadge.classList.remove('show');
    errEl.classList.remove('show');
    showToast('已还原未保存的文明修改');
  });

  form.addEventListener('submit', async e => {
    e.preventDefault();
    const fd = new FormData(form);
    const payload = { id: civ.id };
    for (const [k, v] of fd.entries()) payload[k] = String(v).trim();

    if (!payload.name) {
      errEl.textContent = '文明名称不能为空，请填写后再保存。';
      errEl.classList.add('show');
      return;
    }
    if (!/^#[0-9a-fA-F]{6}$/.test(payload.color) || !/^#[0-9a-fA-F]{6}$/.test(payload.accentColor)) {
      errEl.textContent = '颜色值必须为 6 位十六进制格式（例如 #6fa684）。';
      errEl.classList.add('show');
      return;
    }

    const saveBtn = $('btn-civ-save');
    saveBtn.disabled = true;
    saveBtn.textContent = '保存中…';
    try {
      const res = await fetch('/api/spatial/civilization', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify(payload),
      });
      const out = await res.json();
      if (!res.ok || !out.ok) throw new Error(out.error || '保存失败');

      Object.assign(civ, out.civilization);
      appData.meta.updatedAt = out.updatedAt;
      towerWorld.updateCivilizationStyle(out.civilization);
      renderCivList(civ.id);
      buildSearchIndex();

      // 保存后即时同步刷新抽屉顶部标题、正文与派活单上下文
      $('insp-title').textContent = civ.name;
      $('insp-sub').textContent = civ.subtitle;
      $('civ-live-summary').textContent = civ.livingStyle;
      $('civ-live-loop').textContent = civ.resourceLoop;
      $('brand-meta').textContent = `${appData.meta.baseline} · ${out.updatedAt.slice(0, 16)}`;
      $('brand-meta').title = `${appData.meta.baseline} · 更新 ${out.updatedAt}`;
      if (selectedCtx) {
        selectedCtx.title = civ.name;
        selectedCtx.summary = civ.livingStyle;
        selectedCtx.extra = `资源循环：${civ.resourceLoop}；标志差异：${civ.signatureTwist}`;
      }

      activeCivDraft = {
        civId: civ.id,
        snapshot: { ...payload },
        dirty: false,
      };
      dirtyBadge.classList.remove('show');
      showToast('已安全写入 spatial_data.json，并同步刷新 3D 塔身');
    } catch (err) {
      errEl.textContent = `保存失败：${err.message}`;
      errEl.classList.add('show');
      showToast(`保存失败：${err.message}`);
    } finally {
      saveBtn.disabled = false;
      saveBtn.textContent = '保存落盘并刷新 3D 塔身';
    }
  });
}

/** 聚焦 F01 起始之层某处立体地标 */
function focusF01Landmark(landmarkId) {
  if (!confirmDiscardCivDraft()) return;
  const lm = appData.tower.f01Landmarks.find(x => x.id === landmarkId);
  if (!lm) return;

  if (!towerWorld.isF01Open()) toggleF01Anatomy(true, false);
  towerWorld.selectLandmark(landmarkId);

  const label = towerWorld.getLabels(camera).find(l => l.id === landmarkId);
  if (label) {
    const p = label.anchorPos || label.worldPos;
    flyCamera([p.x + 4.8, p.y + 4.2, p.z + 5.6], [p.x, p.y, p.z], 0.78);
  }

  const hColor = healthColor(lm.status);
  const brainButtons = (lm.relatedBrainIds || []).map(bid => {
    const m = appData.brain.modules.find(x => x.id === bid);
    return m ? `<button type="button" class="act-btn" data-jump-brain="${escapeHtml(bid)}">透视「${escapeHtml(m.shortName)}」</button>` : '';
  }).join('');

  const html = `
    <div style="display:flex;align-items:center;gap:8px;flex-wrap:wrap;">
      <span class="status-pill"><i style="background:${hColor}"></i>${escapeHtml(healthLabel(lm.status))}</span>
      <span class="code-chip">SAO 坐标 (${escapeHtml(lm.pos.join(', '))} m)</span>
    </div>
    <p class="insp-summary">${escapeHtml(lm.summary)}</p>
    <div class="sec-block">
      <h3>空间考据与当前状态</h3>
      <div style="font-size:12.4px;line-height:1.58;">${escapeHtml(lm.details)}</div>
    </div>
    <div class="action-bar">
      ${brainButtons}
      <button type="button" class="act-btn" data-doc="${escapeHtml(lm.docLink)}">阅读规范原文</button>
      <button type="button" class="act-btn" data-open-gm-hub="1">联动 GM</button>
      <button type="button" class="act-btn" data-copy-brief="1">复制派活单</button>
    </div>
    ${renderGalleryHtml(lm.images)}
    <div class="sec-block">
      <h3>源码真值入口</h3>
      <div class="code-chips">${(lm.sourceFiles || []).map(f => `<span class="code-chip">${escapeHtml(f)}</span>`).join('')}</div>
    </div>
  `;

  openInspector(
    `F01 起始之层 · ${lm.tag}`,
    lm.name,
    `米制实景地标 · 相对中心 (${lm.pos.join(', ')}) m`,
    html,
    {
      kicker: `F01 地标 · ${lm.tag}`,
      title: lm.name,
      summary: lm.summary,
      extra: `${lm.details}（坐标 ${lm.pos.join(', ')} m）`,
      docLink: lm.docLink,
      sourceFiles: lm.sourceFiles,
    }
  );
}

/** 聚焦技术大脑主核或裂变子粒（使用目标展开坐标飞镜，且就地切裂变不丢滚动） */
function focusBrainNode(nodeId, autoExpand = false, skipFly = false) {
  if (!confirmDiscardCivDraft()) return;
  const mod = appData.brain.modules.find(m => m.id === nodeId);
  let child = null;
  let parentMod = mod;
  if (!mod) {
    for (const m of appData.brain.modules) {
      const found = m.children.find(c => c.id === nodeId);
      if (found) {
        child = found;
        parentMod = m;
        break;
      }
    }
  }
  if (!parentMod) return;

  if (mod && autoExpand) {
    brainWorld.toggleFission(mod.id, true);
  }
  brainWorld.selectNode(nodeId);

  if (!skipFly) {
    // 若点中尚未展开的子粒，按目标展开位置一步到位运镜，防止镜头飞向父核中心偏差
    const wp = child ? brainWorld.getNodeTargetWorldPosition(nodeId) : brainWorld.getNodeWorldPosition(nodeId);
    flyCamera([wp.x + 6.6, wp.y + 4.8, wp.z + 8.0], [wp.x, wp.y, wp.z], 0.78);
  }

  const target = child || parentMod;
  const hColor = healthColor(target.health);
  const relEdges = brainWorld.getRelatedEdges(nodeId);
  const edgeTypes = appData.brain.edgeTypes;

  const childrenSection = !child ? `
    <div class="sec-block">
      <h3>模块颗粒裂变（1 → ${parentMod.children.length} 粒）
        <button type="button" class="act-btn" id="insp-toggle-fission" style="padding:3px 8px;font-size:11px;">
          ${brainWorld.isExpanded(parentMod.id) ? '收起子粒' : '立即裂变'}
        </button>
      </h3>
      <div class="pill-list">
        ${parentMod.children.map(ch => `
          <button type="button" class="rel-item" data-focus-brain="${escapeHtml(ch.id)}">
            <span class="dot" style="background:${healthColor(ch.health)}"></span>
            <div>
              <strong>${escapeHtml(ch.name)}</strong>
              <small>${escapeHtml(ch.summary)}</small>
            </div>
          </button>
        `).join('')}
      </div>
    </div>
  ` : `
    <div class="action-bar">
      <button type="button" class="act-btn" data-focus-brain="${escapeHtml(parentMod.id)}">↑ 返回父脑核「${escapeHtml(parentMod.shortName)}」</button>
    </div>
  `;

  const relSection = relEdges.length ? `
    <div class="sec-block">
      <h3>跨模块突触连线（${relEdges.length} 条关系）</h3>
      <div class="pill-list">
        ${relEdges.map(e => {
          const et = edgeTypes[e.type] || edgeTypes.dataflow;
          const fromMod = brainWorld.getModuleIdOf(e.from);
          const toMod = brainWorld.getModuleIdOf(e.to);
          const isInternal = !child && fromMod === nodeId && toMod === nodeId;
          if (isInternal) {
            return `
              <button type="button" class="rel-item" data-focus-brain="${escapeHtml(e.to)}">
                <span class="dot" style="background:${safeHexColor(et.color)}"></span>
                <div>
                  <strong>内部 · ${escapeHtml(findNodeTitle(e.from))} → ${escapeHtml(findNodeTitle(e.to))}</strong>
                  <small>[${escapeHtml(et.label)}] ${escapeHtml(e.label)}</small>
                </div>
              </button>
            `;
          }
          const isOut = e.from === nodeId || (!child && fromMod === nodeId);
          const otherId = isOut ? e.to : e.from;
          const dirIcon = isOut ? '流出 →' : '← 流入';
          return `
            <button type="button" class="rel-item" data-focus-brain="${escapeHtml(otherId)}">
              <span class="dot" style="background:${safeHexColor(et.color)}"></span>
              <div>
                <strong>${dirIcon} ${escapeHtml(findNodeTitle(otherId))}</strong>
                <small>[${escapeHtml(et.label)}] ${escapeHtml(e.label)}</small>
              </div>
            </button>
          `;
        }).join('')}
      </div>
    </div>
  ` : '';

  const portNum = Number.isInteger(target.gmPort) ? target.gmPort : null;
  const gmPortBtn = portNum
    ? `<a class="act-btn primary" href="http://127.0.0.1:${portNum}/" target="_blank" rel="noopener noreferrer">打开本地 GM (:${portNum}) ↗</a>`
    : '';

  const html = `
    <div style="display:flex;align-items:center;gap:8px;flex-wrap:wrap;">
      <span class="status-pill"><i style="background:${hColor}"></i>${escapeHtml(healthLabel(target.health))}</span>
      ${!child ? `<span class="code-chip">包含 ${parentMod.children.length} 个子模块</span>` : `<span class="code-chip">隶属 ${escapeHtml(parentMod.shortName)}</span>`}
    </div>
    <p class="insp-summary">${escapeHtml(target.summary)}</p>
    <div class="action-bar">
      ${gmPortBtn}
      <button type="button" class="act-btn" data-doc="${escapeHtml(target.docLink)}">内嵌阅读规范</button>
      <button type="button" class="act-btn" data-copy-brief="1">复制派活单</button>
    </div>
    ${childrenSection}
    ${relSection}
    ${renderGalleryHtml(target.images || parentMod.images)}
    <div class="sec-block">
      <h3>对应源码与规范路径</h3>
      <div class="code-chips">${(target.sourceFiles || []).map(f => `<span class="code-chip">${escapeHtml(f)}</span>`).join('')}</div>
    </div>
  `;

  openInspector(
    child ? `技术大脑子粒 · ${parentMod.shortName}` : `技术大脑主核 · 1→${parentMod.children.length} 粒`,
    target.name,
    child ? healthLabel(child.health) : parentMod.subtitle,
    html,
    {
      kicker: child ? `技术子粒 (${parentMod.shortName})` : `技术主核 (${parentMod.children.length} 粒)`,
      title: target.name,
      summary: target.summary,
      extra: `五维状态：${healthLabel(target.health)}`,
      docLink: target.docLink,
      sourceFiles: target.sourceFiles,
      relations: relEdges.map(e => `[${edgeTypes[e.type]?.label}] ${findNodeTitle(e.from)} → ${findNodeTitle(e.to)}：${e.label}`),
    }
  );

  const body = $('insp-body');
  body.querySelectorAll('[data-focus-brain]').forEach(el => {
    el.addEventListener('click', () => focusBrainNode(el.getAttribute('data-focus-brain'), false));
  });
  const tfBtn = $('insp-toggle-fission');
  if (tfBtn && !child) {
    tfBtn.addEventListener('click', () => {
      // 就地切裂变并更新按钮文案，不重新飞镜、不重置抽屉滚动位置
      const nowOpen = brainWorld.toggleFission(parentMod.id);
      tfBtn.textContent = nowOpen ? '收起子粒' : '立即裂变';
    });
  }
}

function findNodeTitle(id) {
  for (const m of appData.brain.modules) {
    if (m.id === id) return m.name;
    for (const c of m.children) {
      if (c.id === id) return c.name;
    }
  }
  return id;
}

async function refreshGmStatus(fresh = false) {
  try {
    const res = await fetch(fresh ? '/api/gm-status?fresh=1' : '/api/gm-status');
    if (res.ok) gmStatus = await res.json();
  } catch { /* ignore */ }
}

async function openGmHubInspector(fresh = false) {
  if (!confirmDiscardCivDraft()) return;
  await refreshGmStatus(fresh);
  $('btn-gm-hub')?.classList.add('active');
  $('btn-gm-hub')?.setAttribute('aria-pressed', 'true');

  const cards = appData.gmHub.map(g => {
    const dynPort = g.id === 'gm-scale' ? (gmStatus.ports?.scaleGm ?? g.port)
      : (g.id === 'gm-asset' ? (gmStatus.ports?.assetGm ?? g.port) : g.port);
    const hasPort = typeof dynPort === 'number';
    const online = hasPort ? !!gmStatus[String(dynPort)] : null;
    const badge = hasPort
      ? `<span class="gm-badge ${online ? 'online' : 'offline'}">${online ? `在线 :${dynPort}` : `未启动 :${dynPort}`}</span>`
      : `<span class="gm-badge online">UE 实时内嵌</span>`;
    const targetUrl = hasPort ? `http://127.0.0.1:${dynPort}/` : g.url;
    const safeUrl = safeHttpUrl(targetUrl);
    const actionBtn = hasPort
      ? (online && safeUrl !== '#'
        ? `<a class="act-btn primary" href="${escapeHtml(safeUrl)}" target="_blank" rel="noopener noreferrer">直达 ${escapeHtml(g.code)} ↗</a>`
        : `<button type="button" class="act-btn" data-copy-cmd="${escapeHtml(g.launchHint)}">复制启动指引</button>`)
      : `<button type="button" class="act-btn" data-copy-cmd="${escapeHtml(g.launchHint)}">复制呼出方式</button>`;

    const mediaBlock = g.image
      ? `<button type="button" class="shot-card" data-zoom="${escapeHtml(g.image)}" style="margin:2px 0;width:100%;"><img src="${escapeHtml(g.image)}" alt="${escapeHtml(g.name)}"></button>`
      : '';

    return `
      <div class="gm-card">
        <div class="gm-card-head">
          <strong>${escapeHtml(g.code)} · ${escapeHtml(g.name)}</strong>
          ${badge}
        </div>
        <div style="font-size:11.2px;color:var(--ink-mute);">${escapeHtml(g.engine)}</div>
        <div style="font-size:12.4px;line-height:1.52;">${escapeHtml(g.summary)}</div>
        ${mediaBlock}
        <div class="action-bar">
          ${actionBtn}
          <button type="button" class="act-btn" data-doc="${escapeHtml(g.docLink)}">完整页签清册</button>
        </div>
      </div>
    `;
  }).join('');

  const godotPort = gmStatus.ports?.godotLive ?? 46172;
  const godotOnline = !!gmStatus[String(godotPort)];
  const html = `
    <div style="display:flex;justify-content:space-between;align-items:center;gap:8px;font-size:11.8px;color:var(--ink-soft);">
      <span>探活：${escapeHtml(gmStatus.checkedAt)} · Godot(:${godotPort}) ${godotOnline ? '在线' : '离线'}</span>
      <button type="button" class="act-btn" id="btn-reprobe-gm" style="padding:4px 9px;">重新探活</button>
    </div>
    ${cards}
  `;

  openInspector(
    '全项目调试工具总控',
    '四大 GM 与实验室指挥枢纽',
    'UE 11 页签 / 50 项实验室 / 尺度 GM 46183 / 资产 GM 46173',
    html,
    {
      kicker: 'GM 指挥枢纽',
      title: '四大 GM 工具生态',
      summary: '汇集游戏内玩家 GM（v95 4 页签 / 工程 11 页签含塑形与渲染实验）、活点地图、3D 尺度 GM (46183) 与 Godot 资产 GM (46173)。',
      docLink: '/docs/wiki/GM全景汇总.md',
    }
  );

  $('btn-reprobe-gm')?.addEventListener('click', () => openGmHubInspector(true));
  $('insp-body').querySelectorAll('[data-copy-cmd]').forEach(btn => {
    btn.addEventListener('click', () => copyText(btn.getAttribute('data-copy-cmd'), '已复制启动/呼出方式'));
  });
}

/** 切换主空间模式（清空前模式 Inspector、Tour 高亮与悬停状态） */
function switchMode(mode, keepInspector = false) {
  if (!keepInspector && !confirmDiscardCivDraft()) return;
  currentMode = mode;
  towerWorld.root.visible = mode === 'tower';
  brainWorld.root.visible = mode === 'brain';
  towerWorld.setHovered(null);
  brainWorld.setHovered(null);
  hideEdgeTooltip();

  $('btn-mode-tower').classList.toggle('active', mode === 'tower');
  $('btn-mode-tower').setAttribute('aria-selected', String(mode === 'tower'));
  $('btn-mode-brain').classList.toggle('active', mode === 'brain');
  $('btn-mode-brain').setAttribute('aria-selected', String(mode === 'brain'));
  $('tower-controls').style.display = mode === 'tower' ? 'block' : 'none';
  $('brain-controls').style.display = mode === 'brain' ? 'block' : 'none';
  $('dock-mode-label').textContent = mode === 'tower' ? '百层沙盘控制' : '数字大脑控制';

  clearTourHighlight();
  if (!keepInspector) closeInspector(true);
  markShadowDirty();

  if (mode === 'tower') {
    if (towerWorld.isF01Open()) {
      flyCamera([11.8, 10.6, 14.5], [-0.2, 0.5, 1.2], 0.85);
    } else {
      flyCamera([29.5, 16.5, 32.5], [0, 9.6, 0], 0.85);
    }
  } else {
    flyCamera([15.8, 10.6, 18.8], [0, -0.4, 0], 0.85);
  }
}

function toggleF01Anatomy(forceState, fly = true) {
  if (!confirmDiscardCivDraft()) return;
  const next = typeof forceState === 'boolean' ? forceState : !towerWorld.isF01Open();
  clearTourHighlight();
  towerWorld.setF01Open(next);
  $('btn-f01-anatomy').classList.toggle('active', next);
  $('btn-f01-anatomy').setAttribute('aria-pressed', String(next));
  renderCivList(next ? 'civ-1' : null);
  syncDynamicReadout();
  markShadowDirty();
  if (fly) {
    if (next) {
      flyCamera([11.2, 8.8, 13.4], [0, 0.6, 0.5], 0.9);
      showToast('已立体展开 F01 起始之层沙盘（点击微缩地标查看实拍与源码）');
    } else {
      flyCamera([28.5, 16.5, 31.5], [0, 9.6, 0], 0.85);
    }
  }
}

function setPresentMode(on) {
  const next = !!on;
  if (next && !confirmDiscardCivDraft()) return;
  document.body.classList.toggle('present-mode', next);
  $('btn-present').classList.toggle('active', next);
  $('btn-present').setAttribute('aria-pressed', String(next));
  $('btn-present-label').textContent = next ? '退出演说' : '演说模式';
  const dock = $('left-dock');
  if (dock) {
    const hideDock = next || document.body.classList.contains('dock-collapsed');
    dock.inert = hideDock;
    dock.setAttribute('aria-hidden', String(hideDock));
  }
  if (next) {
    closeInspector(true);
    if (!activeTourId && appData.tourStops.length) {
      applyTourStop(appData.tourStops[0]);
    }
  }
}

/** 执行演说巡航预设分镜 */
function applyTourStop(stop) {
  if (!confirmDiscardCivDraft()) return;
  activeTourId = stop.id;
  const idx = appData.tourStops.findIndex(s => s.id === stop.id);
  $('tour-caption').textContent = `${stop.title} — ${stop.caption}`;
  $('tour-progress').textContent = `${idx + 1} / ${appData.tourStops.length}`;
  $('tour-progress').classList.add('show');
  $('tour-steps').querySelectorAll('.tour-btn').forEach(b => {
    b.classList.toggle('active', b.getAttribute('data-tour-id') === stop.id);
  });

  const isPresent = document.body.classList.contains('present-mode');
  if (stop.mode === 'tower') {
    currentMode = 'tower';
    towerWorld.root.visible = true;
    brainWorld.root.visible = false;
    $('btn-mode-tower').classList.add('active');
    $('btn-mode-tower').setAttribute('aria-selected', 'true');
    $('btn-mode-brain').classList.remove('active');
    $('btn-mode-brain').setAttribute('aria-selected', 'false');
    $('tower-controls').style.display = 'block';
    $('brain-controls').style.display = 'none';
    $('dock-mode-label').textContent = '百层沙盘控制';

    towerWorld.setExplode(stop.explode ?? 0.16);
    $('explode-slider').value = String(Math.round((stop.explode ?? 0.16) * 100));
    $('explode-val').textContent = `${$('explode-slider').value}%`;
    $('btn-explode-toggle').classList.toggle('active', (stop.explode ?? 0) > 0.5);
    $('btn-explode-toggle').setAttribute('aria-pressed', String((stop.explode ?? 0) > 0.5));

    towerWorld.setF01Open(!!stop.f01Open);
    $('btn-f01-anatomy').classList.toggle('active', !!stop.f01Open);
    $('btn-f01-anatomy').setAttribute('aria-pressed', String(!!stop.f01Open));
    syncDynamicReadout();

    if (stop.focusId && stop.focusId.startsWith('civ-')) {
      towerWorld.selectCiv(stop.focusId);
      renderCivList(stop.focusId);
      closeInspector(true);
    } else if (stop.focusId && stop.focusId.startsWith('f01-')) {
      renderCivList('civ-1');
      if (isPresent) closeInspector(true);
      else focusF01Landmark(stop.focusId);
    } else {
      towerWorld.selectCiv(null);
      renderCivList(null);
      closeInspector(true);
    }
  } else {
    currentMode = 'brain';
    towerWorld.root.visible = false;
    brainWorld.root.visible = true;
    $('btn-mode-tower').classList.remove('active');
    $('btn-mode-tower').setAttribute('aria-selected', 'false');
    $('btn-mode-brain').classList.add('active');
    $('btn-mode-brain').setAttribute('aria-selected', 'true');
    $('tower-controls').style.display = 'none';
    $('brain-controls').style.display = 'block';
    $('dock-mode-label').textContent = '数字大脑控制';

    const riskOnly = stop.edgeFilter === 'risk_coupling';
    brainWorld.setFissionIds(stop.fissionIds || []);
    brainWorld.setEdgeFilter(stop.edgeFilter || 'all');
    brainWorld.setOnlyRiskMode(riskOnly);
    $('btn-risk-only').classList.toggle('active', riskOnly);
    $('btn-risk-only').setAttribute('aria-pressed', String(riskOnly));
    $('edge-filters').querySelectorAll('[data-edge]').forEach(b => {
      const hit = b.getAttribute('data-edge') === (stop.edgeFilter || 'all');
      b.classList.toggle('active', hit);
      b.setAttribute('aria-pressed', String(hit));
    });

    if (stop.focusId && !isPresent) {
      focusBrainNode(stop.focusId, false, true);
    } else {
      brainWorld.selectNode(stop.focusId || null);
      closeInspector(true);
    }
  }

  markShadowDirty();
  if (stop.camera && stop.target) {
    flyCamera(stop.camera, stop.target, 1.0);
  }
}

function stepTour(delta) {
  if (!appData?.tourStops?.length) return;
  const stops = appData.tourStops;
  const curIdx = stops.findIndex(s => s.id === activeTourId);
  const nextIdx = curIdx < 0 ? 0 : (curIdx + delta + stops.length) % stops.length;
  applyTourStop(stops[nextIdx]);
}

/** 构造全局搜索索引（覆盖文明、地标、8 主核、43 子粒与 4 大 GM） */
function buildSearchIndex() {
  const rows = [];
  for (const c of appData.tower.civilizations) {
    rows.push({
      kind: 'civ',
      id: c.id,
      title: `L${String(c.floorStart).padStart(2, '0')}–${c.floorEnd} · ${c.name}`,
      sub: c.subtitle,
      cat: '百层文明',
      color: safeHexColor(c.color),
      hay: `${c.name} ${c.subtitle} ${c.livingStyle} ${c.notes}`.toLowerCase(),
    });
  }
  for (const lm of appData.tower.f01Landmarks) {
    rows.push({
      kind: 'landmark',
      id: lm.id,
      title: lm.name,
      sub: lm.summary,
      cat: 'F01 地标',
      color: healthColor(lm.status),
      hay: `${lm.name} ${lm.tag} ${lm.summary} ${(lm.sourceFiles || []).join(' ')}`.toLowerCase(),
    });
  }
  for (const m of appData.brain.modules) {
    rows.push({
      kind: 'brain',
      id: m.id,
      title: m.name,
      sub: m.subtitle,
      cat: '技术主核',
      color: healthColor(m.health),
      hay: `${m.name} ${m.shortName} ${m.subtitle} ${m.summary} ${(m.sourceFiles || []).join(' ')}`.toLowerCase(),
    });
    for (const ch of m.children) {
      rows.push({
        kind: 'brain',
        id: ch.id,
        title: ch.name,
        sub: `${m.shortName} · ${ch.summary}`,
        cat: healthLabel(ch.health),
        color: healthColor(ch.health),
        hay: `${ch.name} ${m.shortName} ${ch.summary} ${(ch.sourceFiles || []).join(' ')}`.toLowerCase(),
      });
    }
  }
  for (const g of appData.gmHub) {
    rows.push({
      kind: 'gm',
      id: g.id,
      title: `${g.code} · ${g.name}`,
      sub: g.summary,
      cat: 'GM 工具',
      color: '#166fa8',
      hay: `${g.code} ${g.name} ${g.engine} ${g.summary}`.toLowerCase(),
    });
  }
  searchIndex = rows;
}

function openSearchModal() {
  $('toast')?.classList.remove('show');
  const bd = $('search-modal-backdrop');
  lastFocusEl = document.activeElement;
  bd.classList.add('open');
  bd.setAttribute('aria-hidden', 'false');
  const inp = $('search-input');
  inp.value = '';
  renderSearchResults('');
  setTimeout(() => inp.focus(), 20);
}

function closeSearchModal() {
  const bd = $('search-modal-backdrop');
  if (!bd.classList.contains('open')) return;
  bd.classList.remove('open');
  bd.setAttribute('aria-hidden', 'true');
  lastFocusEl?.focus?.();
}

function renderSearchResults(query) {
  const q = query.trim().toLowerCase();
  const hits = (q ? searchIndex.filter(r => r.hay.includes(q)) : searchIndex).slice(0, 14);
  searchCursor = 0;
  const box = $('search-results');
  if (!hits.length) {
    box.innerHTML = `<div style="padding:18px;text-align:center;font-size:12.5px;color:var(--ink-mute);">未找到匹配“${escapeHtml(query)}”的空间节点或源码入口</div>`;
    return;
  }
  box.innerHTML = hits.map((r, i) => `
    <button type="button" class="search-row ${i === 0 ? 'active' : ''}" data-s-idx="${i}" role="option">
      <span class="search-row-left">
        <span class="status-dot" style="background:${r.color};"></span>
        <span class="search-row-txt">
          <strong>${escapeHtml(r.title)}</strong>
          <small>${escapeHtml(r.sub)}</small>
        </span>
      </span>
      <span class="search-cat">${escapeHtml(r.cat)}</span>
    </button>
  `).join('');
  box._hits = hits;
  box.querySelectorAll('.search-row').forEach(btn => {
    btn.addEventListener('click', () => activateSearchHit(hits[Number(btn.dataset.sIdx)]));
  });
}

function activateSearchHit(hit) {
  if (!hit) return;
  if (!confirmDiscardCivDraft()) return;
  closeSearchModal();
  if (hit.kind === 'civ') {
    if (currentMode !== 'tower') switchMode('tower', true);
    focusCivilization(hit.id);
  } else if (hit.kind === 'landmark') {
    if (currentMode !== 'tower') switchMode('tower', true);
    focusF01Landmark(hit.id);
  } else if (hit.kind === 'brain') {
    if (currentMode !== 'brain') switchMode('brain', true);
    focusBrainNode(hit.id, true);
  } else if (hit.kind === 'gm') {
    openGmHubInspector();
  }
}

/** 突触连线悬停浮泡 */
function showEdgeTooltip(meta, clientX, clientY) {
  const tip = $('edge-tooltip');
  if (!tip || !meta?.edge) return;
  const fromTitle = findNodeTitle(meta.edge.from);
  const toTitle = findNodeTitle(meta.edge.to);
  const col = safeHexColor(meta.edgeType?.color);
  tip.innerHTML = `
    <div class="et-head"><span class="status-dot" style="background:${col}"></span><span>${escapeHtml(meta.edgeType?.label || '关联')}</span></div>
    <div class="et-desc"><strong>${escapeHtml(fromTitle)} → ${escapeHtml(toTitle)}</strong><br>${escapeHtml(meta.edge.label)}</div>
  `;
  const x = Math.min(window.innerWidth - 316, clientX + 14);
  const y = Math.min(window.innerHeight - 96, clientY + 14);
  tip.style.left = `${Math.max(12, x)}px`;
  tip.style.top = `${Math.max(70, y)}px`;
  tip.classList.add('show');
  tip.setAttribute('aria-hidden', 'false');
}

function hideEdgeTooltip() {
  const tip = $('edge-tooltip');
  if (!tip) return;
  tip.classList.remove('show');
  tip.setAttribute('aria-hidden', 'true');
}

/** 3D → 2D 悬浮标牌投影 + 真实 DOM 面板安全区避让 + 1px SVG 牵引线 */
const pinPool = new Map();
const _proj = new THREE.Vector3();
const _anchorProj = new THREE.Vector3();
const _camSpace = new THREE.Vector3();

function measureSafeViewportBounds() {
  const w = window.innerWidth;
  const h = window.innerHeight;
  const present = document.body.classList.contains('present-mode');
  const dockHidden = present || document.body.classList.contains('dock-collapsed');
  const inspOpen = !$('inspector').classList.contains('collapsed');

  const topRect = $('topbar')?.getBoundingClientRect();
  const dockRect = !dockHidden ? $('left-dock')?.getBoundingClientRect() : null;
  const inspRect = inspOpen ? $('inspector')?.getBoundingClientRect() : null;
  const tourRect = $('tour-bar')?.getBoundingClientRect();

  const minX = dockRect && dockRect.width > 10 ? dockRect.right + 14 : 18;
  const maxX = inspRect && inspRect.width > 10 ? inspRect.left - 14 : w - 18;
  const minY = !present && topRect ? topRect.bottom + 14 : 20;
  const maxY = tourRect ? tourRect.top - 14 : h - 72;
  return { w, h, minX, maxX, minY, maxY };
}

function updateProjectedLabels() {
  const layer = $('label-layer');
  const svg = $('leader-layer');
  if (document.body.classList.contains('pins-hidden')) return;

  const raw = currentMode === 'tower' ? towerWorld.getLabels(camera) : brainWorld.getLabels();
  const bounds = measureSafeViewportBounds();
  const visibleIds = new Set();

  if (bounds.maxX - bounds.minX < 140) {
    for (const entry of pinPool.values()) entry.el.style.display = 'none';
    if (svg) svg.innerHTML = '';
    return;
  }

  const projected = [];
  for (const item of raw) {
    // 先在相机空间校验位于近平面前方，彻底杜绝背面穿帮与 NaN 奇点
    _camSpace.copy(item.worldPos).applyMatrix4(camera.matrixWorldInverse);
    if (!Number.isFinite(_camSpace.z) || _camSpace.z >= -camera.near) continue;

    _proj.copy(item.worldPos).project(camera);
    if (!Number.isFinite(_proj.x) || !Number.isFinite(_proj.y) || _proj.z > 1 || _proj.z < -1) continue;

    const sx = (_proj.x * 0.5 + 0.5) * bounds.w;
    const sy = (-_proj.y * 0.5 + 0.5) * bounds.h;

    let ax = sx, ay = sy, hasAnchor = false;
    if (item.anchorPos) {
      _camSpace.copy(item.anchorPos).applyMatrix4(camera.matrixWorldInverse);
      if (_camSpace.z < -camera.near) {
        _anchorProj.copy(item.anchorPos).project(camera);
        if (Number.isFinite(_anchorProj.x) && Number.isFinite(_anchorProj.y)) {
          ax = (_anchorProj.x * 0.5 + 0.5) * bounds.w;
          ay = (-_anchorProj.y * 0.5 + 0.5) * bounds.h;
          hasAnchor = true;
        }
      }
    }
    projected.push({ ...item, sx, sy, ax, ay, hasAnchor, depth: _proj.z });
  }
  projected.sort((a, b) => (b.priority - a.priority) || (a.depth - b.depth));

  const occupied = [];
  const leaderParts = [];

  for (const p of projected) {
    let rec = pinPool.get(p.id);
    if (!rec) {
      const el = document.createElement('button');
      el.type = 'button';
      el.className = 'pin3d';
      el.innerHTML = `<span class="dot"></span><span class="txt"><span class="title"></span><span class="sub"></span></span>`;
      el.addEventListener('click', ev => {
        ev.stopPropagation();
        const pt = el.dataset.pickType;
        const id = el.dataset.id;
        if (pt === 'civ') focusCivilization(id);
        else if (pt === 'landmark') focusF01Landmark(id);
        else if (pt === 'brain-module') {
          brainWorld.toggleFission(id);
          focusBrainNode(id, false);
        } else if (pt === 'brain-child') {
          focusBrainNode(id, false);
        }
      });
      layer.appendChild(el);
      rec = {
        el,
        dot: el.querySelector('.dot'),
        titleEl: el.querySelector('.title'),
        subEl: el.querySelector('.sub'),
        w: 170,
        h: 36,
        lastTitle: '',
        lastSub: '',
        lastDot: '',
      };
      pinPool.set(p.id, rec);
    }

    // 仅内容变化时才写 DOM 并测实宽，杜绝每帧全量 DOM 抖动
    const dotCol = p.status ? healthColor(p.status) : safeHexColor(p.color, '#166fa8');
    let needMeasure = false;
    if (rec.lastTitle !== p.title) {
      rec.titleEl.textContent = p.title;
      rec.lastTitle = p.title;
      needMeasure = true;
    }
    const subStr = p.sub || '';
    if (rec.lastSub !== subStr) {
      rec.subEl.textContent = subStr;
      rec.lastSub = subStr;
      needMeasure = true;
    }
    if (rec.lastDot !== dotCol) {
      rec.dot.style.background = dotCol;
      rec.lastDot = dotCol;
    }
    rec.el.dataset.pickType = p.pickType;
    rec.el.dataset.id = p.id;
    rec.el.classList.toggle('selected', !!p.selected);
    rec.el.classList.toggle('is-child', !!p.isChild);

    if (needMeasure) {
      rec.el.style.visibility = 'hidden';
      rec.el.style.display = 'inline-flex';
      rec.w = Math.max(88, rec.el.offsetWidth);
      rec.h = Math.max(26, rec.el.offsetHeight);
      rec.el.style.visibility = '';
    }

    // 右侧牵引标签向左对齐或居中对齐，并严格钳制在可用画布安全区内永不侵入抽屉/底栏
    const alignLeft = p.alignSide === 'right';
    if (rec.w > bounds.maxX - bounds.minX - 4) continue;
    let x0 = alignLeft ? p.sx : (p.sx - rec.w / 2);
    let y0 = p.sy - rec.h;
    if (x0 + rec.w > bounds.maxX) x0 = bounds.maxX - rec.w;
    if (x0 < bounds.minX) x0 = bounds.minX;
    if (y0 < bounds.minY || y0 + rec.h > bounds.maxY) continue;
    if (p.hasAnchor && (p.ax < bounds.minX - 60 || p.ax > bounds.maxX + 20)) continue;

    const pad = 6;
    const box = { x0: x0 - pad, x1: x0 + rec.w + pad, y0: y0 - pad, y1: y0 + rec.h + pad };
    const collides = !p.selected && occupied.some(o => !(box.x1 < o.x0 || box.x0 > o.x1 || box.y1 < o.y0 || box.y0 > o.y1));
    if (collides) continue;
    occupied.push(box);
    visibleIds.add(p.id);

    rec.el.style.display = 'inline-flex';
    rec.el.style.transform = `translate3d(${x0.toFixed(1)}px, ${y0.toFixed(1)}px, 0)`;

    if (p.hasAnchor) {
      const lx = alignLeft ? x0 : (x0 + rec.w / 2);
      const ly = alignLeft ? (y0 + rec.h / 2) : (y0 + rec.h);
      const dist2 = Math.hypot(lx - p.ax, ly - p.ay);
      if (dist2 > 14 && dist2 < 360) {
        // 抽屉挤压导致标牌贴近锚点时改为直线连线，杜绝折线反折打叉
        const ptsStr = alignLeft && lx > p.ax + 22
          ? `${p.ax.toFixed(1)},${p.ay.toFixed(1)} ${(lx - 14).toFixed(1)},${ly.toFixed(1)} ${lx.toFixed(1)},${ly.toFixed(1)}`
          : `${p.ax.toFixed(1)},${p.ay.toFixed(1)} ${lx.toFixed(1)},${ly.toFixed(1)}`;
        leaderParts.push(
          `<polyline points="${ptsStr}" fill="none" stroke="${dotCol}" stroke-opacity="${p.selected ? 0.85 : 0.48}" stroke-width="${p.selected ? 1.6 : 1.1}"/>` +
          `<circle cx="${p.ax.toFixed(1)}" cy="${p.ay.toFixed(1)}" r="${p.selected ? 3.2 : 2.3}" fill="${dotCol}" fill-opacity="0.9" stroke="#ffffff" stroke-width="1"/>`
        );
      }
    }
  }

  for (const [id, rec] of pinPool.entries()) {
    if (!visibleIds.has(id)) rec.el.style.display = 'none';
  }
  if (svg) svg.innerHTML = leaderParts.join('');
}

/** 动态按需更新阴影相机，避免静止每帧重绘 2048 阴影贴图 */
let shadowDirtyFrames = 6;
function markShadowDirty(frames = 4) {
  shadowDirtyFrames = Math.max(shadowDirtyFrames, frames);
}

function updateShadowRig() {
  if (!lights || !renderer) return;
  if (currentMode === 'tower') {
    const topY = towerWorld.isF01Open() ? 4 : Math.max(18, towerWorld.getCurrentTopY() + 4);
    const midY = topY * 0.46;
    lights.sunTarget.position.set(0, midY, 0);
    lights.sunTarget.updateMatrixWorld();
    const span = towerWorld.isF01Open() ? 14 : Math.max(22, topY * 0.62);
    lights.sun.shadow.camera.left = -span;
    lights.sun.shadow.camera.right = span;
    lights.sun.shadow.camera.top = span;
    lights.sun.shadow.camera.bottom = -span;
    lights.sun.shadow.camera.updateProjectionMatrix();
  } else {
    lights.sunTarget.position.set(0, -1, 0);
    lights.sunTarget.updateMatrixWorld();
    lights.sun.shadow.camera.left = -16;
    lights.sun.shadow.camera.right = 16;
    lights.sun.shadow.camera.top = 14;
    lights.sun.shadow.camera.bottom = -14;
    lights.sun.shadow.camera.updateProjectionMatrix();
  }
  renderer.shadowMap.needsUpdate = true;
}

function showFallbackCard(title, reason) {
  $('boot-overlay')?.classList.add('done');
  const wrap = document.createElement('div');
  wrap.className = 'fallback-wrap';
  wrap.innerHTML = `
    <div class="fallback-card glass">
      <h2>${escapeHtml(title)}</h2>
      <p>${escapeHtml(reason)}</p>
      <div class="action-bar">
        <button type="button" class="act-btn primary" id="btn-fallback-reload">重新尝试加载</button>
        <a class="act-btn" href="/docs/wiki/README.md">直接进入 2D 全文文档</a>
      </div>
    </div>
  `;
  document.body.appendChild(wrap);
  $('btn-fallback-reload')?.addEventListener('click', () => location.reload());
}

function isModalBlockingRender() {
  return (
    document.hidden ||
    webglLost ||
    $('doc-modal-backdrop')?.classList.contains('open') ||
    $('lightbox')?.classList.contains('open')
  );
}

/** 初始化 Three.js 晴空实体微缩舞台与全套交互 */
async function bootstrap() {
  // 支持本地服务与静态文件双重回退加载
  let res = await fetch('/api/spatial').catch(() => null);
  if (!res || !res.ok) res = await fetch('/docs/wiki/spatial_data.json');
  if (!res.ok) throw new Error(`无法读取空间数据 (${res.status})`);
  appData = await res.json();

  // 精简顶栏展示文案防止 1440/1280 截断，完整版本串挂在 title 悬停查看
  $('brand-title').textContent = '木鸟领域 · SAO 空间知识孪生';
  $('brand-title').title = appData.meta.title;
  $('brand-meta').textContent = appData.meta.baseline;
  $('brand-meta').title = `${appData.meta.baseline} · 更新 ${appData.meta.updatedAt}`;

  const container = $('viewport');
  try {
    renderer = new THREE.WebGLRenderer({ antialias: true, powerPreference: 'high-performance' });
  } catch (err) {
    showFallbackCard('当前浏览器不支持 WebGL 3D 渲染', `无法创建 WebGL 上下文：${err.message}。你可以直接切换至 2D 文档版继续浏览全部规范与实拍证据。`);
    return;
  }

  renderer.setPixelRatio(Math.min(window.devicePixelRatio || 1, 2));
  renderer.setSize(container.clientWidth || window.innerWidth, container.clientHeight || window.innerHeight);
  renderer.toneMapping = THREE.ACESFilmicToneMapping;
  renderer.toneMappingExposure = 1.06;
  renderer.shadowMap.enabled = true;
  renderer.shadowMap.type = THREE.PCFSoftShadowMap;
  renderer.shadowMap.autoUpdate = false; // 改为按需刷新，避免静止时每帧浪费 2048 阴影重画
  container.appendChild(renderer.domElement);

  renderer.domElement.addEventListener('webglcontextlost', e => {
    e.preventDefault();
    webglLost = true;
    showToast('WebGL 渲染上下文暂时挂起，正在等待自动恢复…');
  });
  renderer.domElement.addEventListener('webglcontextrestored', () => {
    webglLost = false;
    markShadowDirty(4);
    showToast('WebGL 上下文已恢复');
  });

  scene = new THREE.Scene();
  scene.fog = new THREE.FogExp2('#dfeef9', 0.0058);

  const pmrem = new THREE.PMREMGenerator(renderer);
  scene.environment = pmrem.fromScene(new RoomEnvironment(), 0.04).texture;
  scene.environmentIntensity = 0.56;
  pmrem.dispose();

  camera = new THREE.PerspectiveCamera(42, window.innerWidth / window.innerHeight, 0.2, 340);
  camera.position.set(29.5, 16.5, 32.5);

  controls = new OrbitControls(camera, renderer.domElement);
  controls.enableDamping = true;
  controls.dampingFactor = 0.068;
  controls.maxDistance = 95;
  controls.minDistance = 4.2;
  controls.maxPolarAngle = Math.PI * 0.58;
  controls.target.set(0, 9.6, 0);
  controls.addEventListener('start', () => {
    camTween.active = false;
    renderer.domElement.style.cursor = 'grabbing';
  });
  controls.addEventListener('end', () => {
    renderer.domElement.style.cursor = 'grab';
  });

  const hemi = new THREE.HemisphereLight('#d8efff', '#bfcfbe', 1.1);
  scene.add(hemi);

  const sunTarget = new THREE.Object3D();
  sunTarget.position.set(0, 9, 0);
  scene.add(sunTarget);

  const sun = new THREE.DirectionalLight('#fff7e8', 2.25);
  sun.position.set(26, 40, 22);
  sun.target = sunTarget;
  sun.castShadow = true;
  sun.shadow.mapSize.set(2048, 2048);
  sun.shadow.camera.near = 4;
  sun.shadow.camera.far = 135;
  sun.shadow.bias = -0.0004;
  sun.shadow.normalBias = 0.04;
  scene.add(sun);

  const rim = new THREE.DirectionalLight('#aed8f8', 0.65);
  rim.position.set(-24, 16, -20);
  scene.add(rim);
  lights = { hemi, sun, sunTarget, rim };

  skyRig = createSkyAndClouds(scene);
  towerWorld = createTowerWorld(appData);
  brainWorld = createBrainWorld(appData);
  brainWorld.root.visible = false;
  scene.add(towerWorld.root, brainWorld.root);

  // 初始化左侧清单、五维健康度图例、搜索索引与单行演说分镜条
  renderCivList(null);
  syncDynamicReadout();
  buildSearchIndex();

  $('health-legend').innerHTML = Object.values(appData.brain.healthLegend).map(h => `
    <span class="legend-chip"><i style="background:${safeHexColor(h.color)}"></i>${escapeHtml(h.label)}</span>
  `).join('');

  const totalChildren = appData.brain.modules.reduce((acc, m) => acc + m.children.length, 0);
  $('brain-count-readout').textContent = `${appData.brain.modules.length} 核 / ${totalChildren} 粒`;

  const tourEl = $('tour-steps');
  tourEl.innerHTML = appData.tourStops.map(s => `
    <button type="button" class="tour-btn" data-tour-id="${escapeHtml(s.id)}">${escapeHtml(s.title)}</button>
  `).join('');
  tourEl.querySelectorAll('.tour-btn').forEach(btn => {
    btn.addEventListener('click', () => {
      const stop = appData.tourStops.find(s => s.id === btn.getAttribute('data-tour-id'));
      if (stop) applyTourStop(stop);
    });
  });
  $('tour-progress').textContent = `1 / ${appData.tourStops.length}`;

  // 顶栏与侧栏交互绑定
  $('btn-mode-tower').addEventListener('click', () => switchMode('tower'));
  $('btn-mode-brain').addEventListener('click', () => switchMode('brain'));
  $('btn-gm-hub').addEventListener('click', () => openGmHubInspector());
  $('btn-search').addEventListener('click', openSearchModal);
  $('btn-close-insp').addEventListener('click', () => closeInspector());
  $('btn-dock-collapse').addEventListener('click', () => setDockCollapsed(true));
  $('btn-dock-expand').addEventListener('click', () => setDockCollapsed(false));
  $('btn-toggle-pins').addEventListener('click', () => {
    const hidden = document.body.classList.toggle('pins-hidden');
    showToast(hidden ? '已隐藏全部 3D 浮标（按 H 恢复）' : '已恢复显示 3D 浮标');
  });

  $('btn-present').addEventListener('click', () => setPresentMode(!document.body.classList.contains('present-mode')));
  $('btn-present-exit').addEventListener('click', () => setPresentMode(false));
  $('btn-tour-prev').addEventListener('click', () => stepTour(-1));
  $('btn-tour-next').addEventListener('click', () => stepTour(1));

  // 三时段大气与百层灯火切换
  $('mood-switch').querySelectorAll('[data-mood]').forEach(btn => {
    btn.addEventListener('click', () => {
      const mood = btn.getAttribute('data-mood');
      skyRig.setMood(mood);
      document.body.classList.toggle('mood-night', mood === 'night');
      $('mood-switch').querySelectorAll('[data-mood]').forEach(b => {
        const on = b === btn;
        b.classList.toggle('active', on);
        b.setAttribute('aria-pressed', String(on));
      });
      markShadowDirty(10);
    });
  });

  // 百层塔爆炸滑杆与快捷键
  const slider = $('explode-slider');
  slider.addEventListener('input', () => {
    clearTourHighlight();
    const v = Number(slider.value) / 100;
    $('explode-val').textContent = `${slider.value}%`;
    towerWorld.setExplode(v);
    $('btn-explode-toggle').classList.toggle('active', v > 0.5);
    $('btn-explode-toggle').setAttribute('aria-pressed', String(v > 0.5));
    syncDynamicReadout();
    markShadowDirty(8);
  });
  $('btn-explode-toggle').addEventListener('click', () => {
    clearTourHighlight();
    const target = towerWorld.getExplode() > 0.5 ? 0.12 : 0.88;
    towerWorld.setExplode(target);
    slider.value = String(Math.round(target * 100));
    $('explode-val').textContent = `${slider.value}%`;
    $('btn-explode-toggle').classList.toggle('active', target > 0.5);
    $('btn-explode-toggle').setAttribute('aria-pressed', String(target > 0.5));
    syncDynamicReadout();
    markShadowDirty(12);
    if (target > 0.5 && !towerWorld.isF01Open()) {
      flyCamera([47.5, 24.5, 49.5], [0, 15.6, 0], 0.9);
    }
  });
  $('btn-f01-anatomy').addEventListener('click', () => toggleF01Anatomy());
  $('btn-tower-reset').addEventListener('click', () => {
    if (!confirmDiscardCivDraft()) return;
    clearTourHighlight();
    towerWorld.setF01Open(false);
    towerWorld.selectCiv(null);
    towerWorld.setExplode(0.16);
    slider.value = '16';
    $('explode-val').textContent = '16%';
    $('btn-explode-toggle').classList.remove('active');
    $('btn-explode-toggle').setAttribute('aria-pressed', 'false');
    $('btn-f01-anatomy').classList.remove('active');
    $('btn-f01-anatomy').setAttribute('aria-pressed', 'false');
    renderCivList(null);
    closeInspector(true);
    syncDynamicReadout();
    markShadowDirty(12);
    flyCamera([29.5, 16.5, 32.5], [0, 9.6, 0], 0.85);
  });

  // 技术大脑控制按钮（同步消除过滤冲突）
  $('btn-fission-all').addEventListener('click', () => {
    clearTourHighlight();
    brainWorld.fissionAll(true);
    $('btn-fission-all').classList.add('active');
    markShadowDirty(10);
    flyCamera([18.5, 12.6, 21.5], [0, -0.5, 0], 0.9);
    showToast(`已全部裂变展开 ${totalChildren} 颗技术子粒`);
  });
  $('btn-collapse-all').addEventListener('click', () => {
    clearTourHighlight();
    brainWorld.fissionAll(false);
    brainWorld.selectNode(null);
    brainWorld.setOnlyRiskMode(false);
    brainWorld.setEdgeFilter('all');
    $('btn-fission-all').classList.remove('active');
    $('btn-risk-only').classList.remove('active');
    $('btn-risk-only').setAttribute('aria-pressed', 'false');
    $('edge-filters').querySelectorAll('[data-edge]').forEach(b => {
      const isAll = b.getAttribute('data-edge') === 'all';
      b.classList.toggle('active', isAll);
      b.setAttribute('aria-pressed', String(isAll));
    });
    closeInspector(true);
    markShadowDirty(10);
    flyCamera([15.8, 10.6, 18.8], [0, -0.4, 0], 0.85);
  });
  $('btn-risk-only').addEventListener('click', () => {
    clearTourHighlight();
    const on = $('btn-risk-only').classList.toggle('active');
    $('btn-risk-only').setAttribute('aria-pressed', String(on));
    const targetFilter = on ? 'risk_coupling' : 'all';
    brainWorld.setEdgeFilter(targetFilter);
    brainWorld.setOnlyRiskMode(on);
    $('edge-filters').querySelectorAll('[data-edge]').forEach(b => {
      const hit = b.getAttribute('data-edge') === targetFilter;
      b.classList.toggle('active', hit);
      b.setAttribute('aria-pressed', String(hit));
    });
    markShadowDirty(10);
    if (on) showToast('已自动裂变并高亮全部架构红灯与瓶颈关联节点');
  });
  $('edge-filters').querySelectorAll('[data-edge]').forEach(btn => {
    btn.addEventListener('click', () => {
      clearTourHighlight();
      const et = btn.getAttribute('data-edge');
      $('edge-filters').querySelectorAll('[data-edge]').forEach(b => {
        const on = b === btn;
        b.classList.toggle('active', on);
        b.setAttribute('aria-pressed', String(on));
      });
      if (et !== 'risk_coupling') {
        brainWorld.setOnlyRiskMode(false);
        $('btn-risk-only').classList.remove('active');
        $('btn-risk-only').setAttribute('aria-pressed', 'false');
      }
      brainWorld.setEdgeFilter(et);
    });
  });

  // 搜索面板事件
  const searchInput = $('search-input');
  searchInput.addEventListener('input', () => renderSearchResults(searchInput.value));
  searchInput.addEventListener('keydown', e => {
    const box = $('search-results');
    const hits = box._hits || [];
    if (!hits.length) return;
    if (e.key === 'ArrowDown') {
      e.preventDefault();
      searchCursor = (searchCursor + 1) % hits.length;
    } else if (e.key === 'ArrowUp') {
      e.preventDefault();
      searchCursor = (searchCursor - 1 + hits.length) % hits.length;
    } else if (e.key === 'Enter') {
      e.preventDefault();
      activateSearchHit(hits[searchCursor]);
      return;
    } else {
      return;
    }
    box.querySelectorAll('.search-row').forEach((el, idx) => {
      el.classList.toggle('active', idx === searchCursor);
      if (idx === searchCursor) el.scrollIntoView({ block: 'nearest' });
    });
  });
  $('search-modal-backdrop').addEventListener('click', e => {
    if (e.target === $('search-modal-backdrop')) closeSearchModal();
  });

  // 内嵌文档弹窗事件委托（拦截 .md 链接原地浏览、拦截灯箱图 preventDefault、支持复制代码块）
  $('btn-doc-back').addEventListener('click', () => {
    if (docHistory.length > 1) {
      docHistory.pop();
      openDocPreview(docHistory[docHistory.length - 1], false);
    }
  });
  $('btn-close-doc').addEventListener('click', closeDocModal);
  $('doc-modal-backdrop').addEventListener('click', e => {
    if (e.target === $('doc-modal-backdrop')) closeDocModal();
  });
  $('doc-modal-body').addEventListener('click', e => {
    const copyBtn = e.target.closest('[data-copy-code]');
    if (copyBtn) {
      const code = copyBtn.closest('.code-wrap')?.querySelector('pre code')?.textContent || '';
      copyText(code, '已复制代码块');
      return;
    }
    const lbEl = e.target.closest('[data-lightbox]');
    if (lbEl) {
      e.preventDefault();
      openLightbox(lbEl.getAttribute('data-lightbox'));
      return;
    }
    const link = e.target.closest('a[href]');
    if (!link) return;
    const href = link.getAttribute('href') || '';
    if (href === '#') {
      e.preventDefault();
      return;
    }
    if (href.startsWith('#')) {
      e.preventDefault();
      try {
        const dec = decodeURIComponent(href.slice(1));
        const target = dec ? $('doc-modal-body').querySelector(`#${CSS.escape(dec)}`) : null;
        if (target) target.scrollIntoView({ behavior: 'smooth' });
      } catch { /* 忽略非法编码锚点 */ }
      return;
    }
    if (href.startsWith('/#')) {
      e.preventDefault();
      closeDocModal();
      location.hash = href.slice(1);
      return;
    }
    if (href.startsWith('/') && /\.md(#.*)?$/i.test(href)) {
      e.preventDefault();
      openDocPreview(decodeURIComponent(href));
      return;
    }
    if (href.startsWith('/')) {
      // 源码等站内非 Markdown 链接新标签安全打开，不踢出 3D 沙盘
      link.target = '_blank';
      link.rel = 'noopener noreferrer';
    }
  });

  $('lightbox').addEventListener('click', closeLightbox);

  // 全局键盘快捷键与严格栈式单层 Esc 关闭
  window.addEventListener('keydown', e => {
    const inField = e.target && (e.target.tagName === 'INPUT' || e.target.tagName === 'TEXTAREA' || e.target.isContentEditable);
    const hasModifier = e.metaKey || e.ctrlKey || e.altKey;
    const modalOpen =
      $('doc-modal-backdrop').classList.contains('open') ||
      $('search-modal-backdrop').classList.contains('open') ||
      $('lightbox').classList.contains('open');

    if ((e.metaKey || e.ctrlKey) && !e.altKey && e.key.toLowerCase() === 'k') {
      e.preventDefault();
      if ($('search-modal-backdrop').classList.contains('open')) closeSearchModal();
      else openSearchModal();
      return;
    }
    if (e.key === '/' && !hasModifier && !inField && !modalOpen) {
      e.preventDefault();
      openSearchModal();
      return;
    }
    if (e.key === 'Escape') {
      if ($('lightbox').classList.contains('open')) { closeLightbox(); return; }
      if ($('search-modal-backdrop').classList.contains('open')) { closeSearchModal(); return; }
      if ($('doc-modal-backdrop').classList.contains('open')) { closeDocModal(); return; }
      if (!$('inspector').classList.contains('collapsed')) { closeInspector(); return; }
      if (document.body.classList.contains('present-mode')) { setPresentMode(false); return; }
      return;
    }
    // 严格放行系统组合键（如 Cmd+←/→ 浏览器后退、Cmd+R 刷新、Cmd+1/2 切标签）及所有弹窗开启态
    if (hasModifier || inField || modalOpen) return;

    if (e.key === 'ArrowRight') { e.preventDefault(); stepTour(1); }
    else if (e.key === 'ArrowLeft') { e.preventDefault(); stepTour(-1); }
    else if (e.key === '1') switchMode('tower');
    else if (e.key === '2') switchMode('brain');
    else if (e.key.toLowerCase() === 'p') setPresentMode(!document.body.classList.contains('present-mode'));
    else if (e.key.toLowerCase() === 'h') $('btn-toggle-pins').click();
    else if (e.key.toLowerCase() === 'r') {
      if (currentMode === 'tower') $('btn-tower-reset').click();
      else $('btn-collapse-all').click();
    }
  });

  window.addEventListener('beforeunload', e => {
    if (activeCivDraft?.dirty) {
      e.preventDefault();
      e.returnValue = '';
    }
  });

  // 三维场景精确拾取（仅响应主左键，过滤不可见祖先对象，点击空白同步关闭抽屉）
  const raycaster = new THREE.Raycaster();
  const pointer = new THREE.Vector2();
  let downX = 0, downY = 0;

  const isActuallyVisible = obj => {
    for (let o = obj; o; o = o.parent) if (!o.visible) return false;
    return true;
  };

  renderer.domElement.addEventListener('pointerdown', e => {
    if (e.button !== 0 || !e.isPrimary) return;
    downX = e.clientX;
    downY = e.clientY;
  });

  renderer.domElement.addEventListener('pointerup', e => {
    if (e.button !== 0 || !e.isPrimary) return;
    if (Math.hypot(e.clientX - downX, e.clientY - downY) > 6) return;
    const rect = renderer.domElement.getBoundingClientRect();
    pointer.x = ((e.clientX - rect.left) / rect.width) * 2 - 1;
    pointer.y = -((e.clientY - rect.top) / rect.height) * 2 + 1;
    raycaster.setFromCamera(pointer, camera);

    const targets = currentMode === 'tower' ? towerWorld.getPickables() : brainWorld.getPickables();
    const hits = raycaster.intersectObjects(targets, false).filter(h => isActuallyVisible(h.object));
    if (!hits.length) {
      if (!confirmDiscardCivDraft()) return;
      if (currentMode === 'brain') brainWorld.selectNode(null);
      else if (!towerWorld.isF01Open()) {
        towerWorld.selectCiv(null);
        renderCivList(null);
      }
      closeInspector(true);
      return;
    }

    const meta = hits[0].object.userData;
    if (meta.pickType === 'civ') {
      if (meta.floorNum === 1 && !towerWorld.isF01Open()) toggleF01Anatomy(true);
      else focusCivilization(meta.id);
    } else if (meta.pickType === 'landmark') {
      focusF01Landmark(meta.id);
    } else if (meta.pickType === 'brain-module') {
      brainWorld.toggleFission(meta.id);
      focusBrainNode(meta.id, false);
    } else if (meta.pickType === 'brain-child') {
      focusBrainNode(meta.id, false);
    }
  });

  // rAF 节流悬停高亮 + 突触连线悬停浮泡（按住拖拽或弹窗打开时短路跳过）
  let pendingHoverEvt = null;
  renderer.domElement.addEventListener('pointermove', e => {
    if (e.buttons !== 0 || isModalBlockingRender()) {
      hideEdgeTooltip();
      return;
    }
    pendingHoverEvt = e;
  });
  renderer.domElement.addEventListener('pointerleave', () => {
    pendingHoverEvt = null;
    towerWorld.setHovered(null);
    brainWorld.setHovered(null);
    hideEdgeTooltip();
  });

  function processPendingHover() {
    if (!pendingHoverEvt) return;
    const e = pendingHoverEvt;
    pendingHoverEvt = null;
    const rect = renderer.domElement.getBoundingClientRect();
    pointer.x = ((e.clientX - rect.left) / rect.width) * 2 - 1;
    pointer.y = -((e.clientY - rect.top) / rect.height) * 2 + 1;
    raycaster.setFromCamera(pointer, camera);

    if (currentMode === 'tower') {
      const hits = raycaster.intersectObjects(towerWorld.getPickables(), false).filter(h => isActuallyVisible(h.object));
      const meta = hits.length ? hits[0].object.userData : null;
      towerWorld.setHovered(meta);
      renderer.domElement.style.cursor = meta ? 'pointer' : 'grab';
      hideEdgeTooltip();
    } else {
      const nodeHits = raycaster.intersectObjects(brainWorld.getPickables(), false).filter(h => isActuallyVisible(h.object));
      if (nodeHits.length) {
        brainWorld.setHovered(nodeHits[0].object.userData);
        renderer.domElement.style.cursor = 'pointer';
        hideEdgeTooltip();
        return;
      }
      const edgeHits = raycaster.intersectObjects(brainWorld.getEdgePickables(), false).filter(h => isActuallyVisible(h.object));
      if (edgeHits.length) {
        const meta = edgeHits[0].object.userData;
        brainWorld.setHovered(meta);
        renderer.domElement.style.cursor = 'help';
        showEdgeTooltip(meta, e.clientX, e.clientY);
      } else {
        brainWorld.setHovered(null);
        renderer.domElement.style.cursor = 'grab';
        hideEdgeTooltip();
      }
    }
  }

  function handleResize() {
    const w = container.clientWidth || window.innerWidth;
    const h = container.clientHeight || window.innerHeight;
    camera.aspect = w / h;
    camera.updateProjectionMatrix();
    renderer.setPixelRatio(Math.min(window.devicePixelRatio || 1, 2));
    renderer.setSize(w, h);
    // 窗口改变后立刻同步渲染一帧并更新标牌，防止 resize 瞬间黑屏或标牌脱位
    renderer.render(scene, camera);
    updateProjectedLabels();
  }
  window.addEventListener('resize', handleResize);

  // 单步推进渲染帧（同时服务主循环与自动化验证钩子）
  function stepAndRender(dt) {
    processPendingHover();

    if (camTween.active) {
      camTween.progress = Math.min(1, camTween.progress + dt / camTween.duration);
      const t = 1 - Math.pow(1 - camTween.progress, 3);
      controls.target.lerpVectors(camTween.startTarget, camTween.endTarget, t);
      _curSph.radius = THREE.MathUtils.lerp(camTween.startSph.radius, camTween.endSph.radius, t);
      _curSph.phi = THREE.MathUtils.lerp(camTween.startSph.phi, camTween.endSph.phi, t);
      _curSph.theta = camTween.startSph.theta + camTween.deltaTheta * t;
      _offset.setFromSpherical(_curSph);
      camera.position.copy(controls.target).add(_offset);
      camera.lookAt(controls.target);
      if (camTween.progress >= 1) camTween.active = false;
    } else {
      controls.update(dt);
    }

    // 钳制平移目标边界，防止右键无限平移穿出天空球
    controls.target.x = THREE.MathUtils.clamp(controls.target.x, -18, 18);
    controls.target.y = THREE.MathUtils.clamp(controls.target.y, -6, 38);
    controls.target.z = THREE.MathUtils.clamp(controls.target.z, -18, 18);

    skyRig.update(dt, lights);
    if (currentMode === 'tower') {
      towerWorld.setAtmosphereLighting(skyRig.getEmissiveLevel(), skyRig.getNightDarken());
      towerWorld.update(dt);
      if (towerWorld.isAnimating()) markShadowDirty(2);
    } else {
      brainWorld.update(dt);
      if (brainWorld.isAnimating()) markShadowDirty(2);
    }

    if (shadowDirtyFrames > 0) {
      updateShadowRig();
      shadowDirtyFrames--;
    }

    renderer.render(scene, camera);
    updateProjectedLabels();
  }

  // 暴露轻量调试桥（供自动化回归与离线帧推进验证）
  window.__SAO_WIKI__ = {
    switchMode,
    toggleF01Anatomy,
    focusCivilization,
    focusF01Landmark,
    focusBrainNode,
    openGmHubInspector,
    openSearchModal,
    setMood: mood => {
      skyRig.setMood(mood);
      document.body.classList.toggle('mood-night', mood === 'night');
      $('mood-switch').querySelectorAll('[data-mood]').forEach(b => b.classList.toggle('active', b.getAttribute('data-mood') === mood));
      markShadowDirty(4);
    },
    applyTourStopById: id => {
      const s = appData.tourStops.find(x => x.id === id);
      if (s) applyTourStop(s);
    },
    setExplode: v => {
      towerWorld.setExplode(v);
      slider.value = String(Math.round(v * 100));
      $('explode-val').textContent = `${slider.value}%`;
      syncDynamicReadout();
      markShadowDirty(4);
    },
    fissionAll: open => {
      brainWorld.fissionAll(open);
      markShadowDirty(4);
    },
    forceSettleAndRender: (steps = 45) => {
      for (let i = 0; i < steps; i++) stepAndRender(0.04);
    },
  };

  // 完整 2D↔3D 双向深链路由（#tower / #brain / #gm / #tour-* / #civ-* / #f01-* / #node-*）
  function applyHashRoute() {
    let h = '';
    try { h = decodeURIComponent(location.hash.slice(1)); } catch { return; }
    if (!h) return;
    if (!confirmDiscardCivDraft()) return;
    if (h === 'brain') switchMode('brain');
    else if (h === 'tower') switchMode('tower');
    else if (h === 'gm') openGmHubInspector();
    else if (h.startsWith('civ-')) {
      if (currentMode !== 'tower') switchMode('tower', true);
      focusCivilization(h);
    } else if (h.startsWith('f01-')) {
      if (currentMode !== 'tower') switchMode('tower', true);
      focusF01Landmark(h);
    } else if (h.startsWith('node-')) {
      if (currentMode !== 'brain') switchMode('brain', true);
      focusBrainNode(h.slice(5), true);
    } else {
      const s = appData.tourStops.find(x => x.id === h);
      if (s) applyTourStop(s);
    }
  }
  applyHashRoute();
  window.addEventListener('hashchange', applyHashRoute);

  refreshGmStatus();

  // 首帧立即渲染并彻底移除 Loading 遮罩 DOM，永不残留遮挡画面或搜索框
  stepAndRender(0.016);
  $('boot-overlay')?.remove();

  const clock = new THREE.Clock();
  function animate() {
    rafId = requestAnimationFrame(animate);
    const dt = Math.min(clock.getDelta(), 0.05);
    if (isModalBlockingRender()) return;
    stepAndRender(dt);
  }
  animate();
}

bootstrap().catch(err => {
  console.error(err);
  showFallbackCard('3D 空间 Wiki 初始化失败', `${err.message}。请确认本地 Wiki 服务运行正常，或直接进入 2D 文档阅读。`);
});
